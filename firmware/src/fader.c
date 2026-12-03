/*
 * File        : fader.c
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : Every 10 ms, for each fader:
 *                 - read the pot (average of 4 MCP3008 readings) and clamp it to
 *                   the measured ends;
 *                 - debounce its touch sensor (3 matching reads, ignored for the
 *                   first 300 ms while the AT42QT1010 calibrates);
 *                 - send MCU touch on/off when "touched" changes. Touched means
 *                   the sensor says so, or the fader moved in the last 250 ms, so
 *                   a touch note always comes before the first pitch bend even if
 *                   the sensor is slower than the hand;
 *                 - send a pitch bend when the reading moved by the deadband, or
 *                   reached an end.
 *               When the motors start moving faders (M6), a motor-driven move
 *               must not count as a touch: the "moved recently" rule needs
 *               changing then.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : fader logic carried over from main.c revision 1 (same author);
 *               touch debounce and power-up wait from Hardware_Map 3.5
 */
#include "fader.h"
#include "adc.h"
#include "midi.h"
#include "motors.h"

/* Pot ends measured on the bench, 2026-11-22 (Hardware_Map Rev 13.9), with a
   2-count margin so the stops always clamp to 0 and 16383. Re-measure with
   LoopMIDI_Tests.md L12 if a fader is replaced. */
#define FADER1_ADC_MIN      33      /* measured 31 */
#define FADER1_ADC_MAX      997     /* measured 999 */
#define FADER2_ADC_MIN      31      /* measured 29 */
#define FADER2_ADC_MAX      992     /* measured 994 */
#define FADER_INVERT        0       /* 1 if the top of the travel reads low */

#define FADER_DEADBAND      4       /* counts; the datasheet's slide noise is up to ~14 counts p-p */
#define FADER_SAMPLES       4       /* readings averaged per period */
#define TOUCH_HOLD_MS       250     /* a move keeps "touched" on this long */
#define TOUCH_MATCHES       3       /* sensor reads in a row before a change counts */
#define TOUCH_IGNORE_MS     300     /* AT42QT1010 calibrates for about 100 ms at power-up */

#define FADER_SETTLE_MS     100

static __code const uint8_t adc_channel[FADER_COUNT] = { ADC_CH_FADER1, ADC_CH_FADER2 };
static __code const uint16_t adc_min[FADER_COUNT] = { FADER1_ADC_MIN, FADER2_ADC_MIN };
static __code const uint16_t adc_max[FADER_COUNT] = { FADER1_ADC_MAX, FADER2_ADC_MAX };

static uint16_t sent[FADER_COUNT];          /* last reading sent as pitch bend; 0xFFFF = none yet */
static uint16_t idle_ms[FADER_COUNT];       /* ms since the last move, capped at TOUCH_HOLD_MS */
static uint8_t sensor_cand[FADER_COUNT];    /* sensor level being debounced */
static uint8_t sensor_count[FADER_COUNT];
static uint8_t sensor_touched[FADER_COUNT]; /* debounced sensor state */
static uint8_t touch_sent[FADER_COUNT];     /* touch state last sent to Reaper */
static uint16_t uptime_ms;                  /* counts up to TOUCH_IGNORE_MS, then stops */
static uint8_t settle_ms[FADER_COUNT];      /* counts up to FADER_SETTLE_MS, then stops */

void faders_init(void)
{
    uint8_t n;

    TOUCH2 = 1;                             /* input: latch must be 1 */
    for (n = 0; n < FADER_COUNT; n++) {
        sent[n] = 0xFFFF;                   /* forces a send at start-up */
        idle_ms[n] = TOUCH_HOLD_MS;
        sensor_cand[n] = 0;
        sensor_count[n] = 0;
        sensor_touched[n] = 0;
        touch_sent[n] = 0;
        settle_ms[n] = 0;
    }
    uptime_ms = 0;
}

static uint16_t read_position(uint8_t n)
{
    uint16_t adc = 0;
    uint8_t i;

    for (i = 0; i < FADER_SAMPLES; i++) {
        adc += adc_read(adc_channel[n]);
    }
    adc /= FADER_SAMPLES;
#if FADER_INVERT
    adc = 1023 - adc;
#endif
    if (adc < adc_min[n]) {
        adc = adc_min[n];
    }
    if (adc > adc_max[n]) {
        adc = adc_max[n];
    }
    return adc;
}

/* Calibrated reading -> 14-bit MCU fader value */
static uint16_t to_pitch_bend(uint8_t n, uint16_t adc)
{
    return (uint16_t)(((uint32_t)(adc - adc_min[n]) * MIDI_PB_MAX) / (adc_max[n] - adc_min[n]));
}

uint16_t fader_pb_to_adc(uint8_t n, uint16_t value14)
{
    return (uint16_t)(adc_min[n] + ((uint32_t)value14 * (adc_max[n] - adc_min[n])) / MIDI_PB_MAX);
}

static void debounce_sensor(uint8_t n, uint8_t level)
{
    if (uptime_ms < TOUCH_IGNORE_MS) {
        return;                             /* still calibrating: keep "not touched" */
    }
    if (level != sensor_cand[n]) {
        sensor_cand[n] = level;
        sensor_count[n] = 1;
        return;
    }
    if (sensor_count[n] < TOUCH_MATCHES) {
        sensor_count[n]++;
    }
    if (sensor_count[n] >= TOUCH_MATCHES) {
        sensor_touched[n] = level;
    }
}

static void update_fader(uint8_t n, uint8_t sensor_level)
{
    uint16_t adc = read_position(n);
    uint8_t moved;
    uint8_t touched;

    debounce_sensor(n, sensor_level);

    if (motors_busy(n)) {
        sent[n] = adc;        /* update the sent value so a motor move doesn't trigger a pitch bend */
        idle_ms[n] = TOUCH_HOLD_MS;
        settle_ms[n] = FADER_SETTLE_MS;

        if (sensor_touched[n]) {
            motors_stop(n);       /* if the user touches a moving fader, stop it */
        }
        return;
    }

    if (sensor_touched[n]) {
        settle_ms[n] = 0;
    } else if (settle_ms[n] > 0) {
        if (settle_ms[n] >= FADER_PERIOD_MS) {
            settle_ms[n] -= FADER_PERIOD_MS;
        } else {
            settle_ms[n] = 0;
        }
        sent[n] = adc;        /* update the sent value so a motor move doesn't trigger a pitch bend */
        idle_ms[n] = TOUCH_HOLD_MS;
        return;
    }

    /* A move is a change of at least the deadband, or reaching an end the
       deadband would otherwise stop just short of. */
    moved = (adc >= sent[n] + FADER_DEADBAND)
         || (sent[n] >= adc + FADER_DEADBAND)
         || ((adc == adc_min[n] || adc == adc_max[n]) && adc != sent[n]);

    if (moved) {
        idle_ms[n] = 0;
    } else if (idle_ms[n] < TOUCH_HOLD_MS) {
        idle_ms[n] += FADER_PERIOD_MS;
    }

    touched = sensor_touched[n] || (idle_ms[n] < TOUCH_HOLD_MS);
    if (touched != touch_sent[n]) {
        touch_sent[n] = touched;
        midi_note_on(0, MCU_FADER_TOUCH(n), touched ? MCU_PRESS : MCU_RELEASE);
    }

    if (moved) {
        midi_pitch_bend(n, to_pitch_bend(n, adc));      /* MCU fader n = channel n */
        sent[n] = adc;
    }
}

void faders_task(uint8_t touch1_raw)
{
    if (uptime_ms < TOUCH_IGNORE_MS) {
        uptime_ms += FADER_PERIOD_MS;
    }
    update_fader(0, touch1_raw ? 1 : 0);
    update_fader(1, TOUCH2 ? 1 : 0);
}

uint8_t fader_touched(uint8_t n)
{
    if (n >= FADER_COUNT) {
        return 0;
    }
    return sensor_touched[n];
}
