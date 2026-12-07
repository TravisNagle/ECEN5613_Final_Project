/**
* @file fader.c
* @brief This file implements faders 1 and 2 as Mackie Control (MCU) faders.
*
* Every 10 ms, for each fader:
*   - read the pot (average of 4 MCP3008 readings) and clamp it to the measured
*     ends;
*   - debounce its touch sensor (3 matching reads, ignored for the first 300 ms
*     while the AT42QT1010 calibrates);
*   - send MCU touch on/off when "touched" changes. Touched means the sensor
*     says so, or the fader moved in the last 250 ms, so a touch note always
*     comes before the first pitch bend even if the sensor is slower than the
*     hand;
*   - send a pitch bend when the reading moved by the deadband, or reached an
*     end.
* While a motor is moving a fader, and for FADER_SETTLE_MS afterwards, the
* readings are absorbed instead of sent, so a motor-driven move is not reported
* as a touch. Touching the knob stops the motor.
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite Microchip AT42QT1010 datasheet (DS40001946A): OUT pin, HeartBeat pulses,
* maximum on-time and power-up calibration:
* https://ww1.microchip.com/downloads/en/DeviceDoc/40001946A.pdf
* @cite Reaper csurf_mcu.cpp (reaper-sdk; main branch, line numbers may drift):
* fader moves (OnFaderMove, lines 425-454), touch (OnTouch, 786-791;
* GetTouchState, 1356-1384) and the 14-bit volume conversion (117-137):
* https://github.com/justinfrankel/reaper-sdk/blob/main/reaper-plugins/reaper_csurf/csurf_mcu.cpp
* @cite Atmel 8051 Microcontrollers Hardware Manual (doc4316), section 2.5: a
* port pin used as an input needs a 1 in its latch:
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4316.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "fader.h"
#include "spi.h"
#include "midi.h"
#include "motors.h"

static __code const uint8_t adc_channel[FADER_COUNT] = { ADC_CH_FADER1, ADC_CH_FADER2 };
static __code const uint16_t adc_min[FADER_COUNT] = { FADER1_ADC_MIN, FADER2_ADC_MIN };
static __code const uint16_t adc_max[FADER_COUNT] = { FADER1_ADC_MAX, FADER2_ADC_MAX };

static uint16_t sent[FADER_COUNT];          /* last reading sent as pitch bend; ADC_INITIAL_VALUE = none yet */
static uint16_t idle_ms[FADER_COUNT];       /* ms since the last move, capped at FADER_TOUCH_HOLD_MS */
static uint8_t sensor_cand[FADER_COUNT];    /* sensor level being debounced */
static uint8_t sensor_count[FADER_COUNT];
static uint8_t sensor_touched[FADER_COUNT]; /* debounced sensor state */
static uint8_t touch_sent[FADER_COUNT];     /* touch state last sent to Reaper */
static uint16_t uptime_ms;                  /* counts up to FADER_TOUCH_IGNORE_MS, then stops */
static uint8_t settle_ms[FADER_COUNT];      /* counts down from FADER_SETTLE_MS to 0 after a motor move */

void faders_init(void)
{
    uint8_t n;

    TOUCH2 = FADER_PIN_INPUT;               /* input: latch must be 1 */
    for (n = 0; n < FADER_COUNT; n++) {
        sent[n] = ADC_INITIAL_VALUE;        /* forces a send at start-up */
        idle_ms[n] = FADER_TOUCH_HOLD_MS;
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
        adc += mcp_read(adc_channel[n]);
    }
    adc /= FADER_SAMPLES;
#if FADER_INVERT
    adc = (ADC_FULL_SCALE_COUNTS - 1U) - adc;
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
    if (uptime_ms < FADER_TOUCH_IGNORE_MS) {
        return;                             /* still calibrating: keep "not touched" */
    }
    if (level != sensor_cand[n]) {
        sensor_cand[n] = level;
        sensor_count[n] = 1;
        return;
    }
    if (sensor_count[n] < FADER_TOUCH_MATCHES) {
        sensor_count[n]++;
    }
    if (sensor_count[n] >= FADER_TOUCH_MATCHES) {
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
        idle_ms[n] = FADER_TOUCH_HOLD_MS;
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
        idle_ms[n] = FADER_TOUCH_HOLD_MS;
        return;
    }

    /* A move is a change of at least the deadband, or reaching an end the
       deadband would otherwise stop just short of. */
    moved = (adc >= sent[n] + ADC_CHANGE_THRESHOLD_COUNTS)
         || (sent[n] >= adc + ADC_CHANGE_THRESHOLD_COUNTS)
         || ((adc == adc_min[n] || adc == adc_max[n]) && adc != sent[n]);

    if (moved) {
        idle_ms[n] = 0;
    } else if (idle_ms[n] < FADER_TOUCH_HOLD_MS) {
        idle_ms[n] += FADER_PERIOD_MS;
    }

    touched = sensor_touched[n] || (idle_ms[n] < FADER_TOUCH_HOLD_MS);
    if (touched != touch_sent[n]) {
        touch_sent[n] = touched;
        midi_note_on(MCU_NOTE_CHANNEL, MCU_FADER_TOUCH(n),
                     touched ? MCU_PRESS : MCU_RELEASE);
    }

    if (moved) {
        midi_pitch_bend(n, to_pitch_bend(n, adc));      /* MCU fader n = channel n */
        sent[n] = adc;
    }
}

void faders_task(uint8_t touch1_raw)
{
    if (uptime_ms < FADER_TOUCH_IGNORE_MS) {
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
