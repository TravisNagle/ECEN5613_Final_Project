/*
 * File        : surface.c
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 3, 2026-11-23: panel F1/F2 mute tracks 1/2 (were rec-arm);
 *               PAUSE_NOTE stays Play (a second Play paused, 2026-11-23 capture).
 *               2, 2026-11-23: start as "stopped" (LED4 on), since Reaper does
 *               not resend the transport state after the MCU hello.
 *               1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : Buttons -> MCU notes, and Reaper's MCU LED messages -> state.
 *               A press sends velocity 127 and a release velocity 0; Reaper acts
 *               on the press.
 *
 *               Footswitch board (team decision 2026-11-23):
 *                 SW1  arm/disarm track 1   note 0x00   LED1 = track 1 armed
 *                 SW2  Record               note 0x5F   LED2 = recording
 *                 SW3  Play/Pause           see below   LED3 = on playing, blinks paused
 *                 SW4  Stop                 note 0x5D   LED4 = stopped
 *               Panel: F1/F2 (under faders 1/2) mute/unmute tracks 1/2, note
 *               0x10/0x11 (team decision 2026-11-23). D-pad UP Record, CENTER
 *               Play, DOWN Stop until the D-pad is remapped; LEFT, RIGHT unused.
 *
 *               Transport state comes from Reaper's Play and Stop LED notes
 *               (csurf_mcu.cpp SetPlayState): Play LED = playing or paused,
 *               Stop LED = not playing. So both on = paused.
 *               SW3 sends Play when stopped or paused and PAUSE_NOTE when
 *               playing. Reaper's MCU code has no Pause button, but Play while
 *               recording paused in the 2026-11-23 capture (see PAUSE_NOTE).
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : MCU note numbers and LED behaviour from Reaper's csurf_mcu.cpp
 *               (reaper-sdk): lines 16, 23-26, 412-423, 676-694, 1309-1327
 */
#include "board.h"
#include "midi.h"
#include "buttons.h"
#include "footswitch.h"
#include "surface.h"
#include "motor_test.h"
#include "fader.h"
#include "motors.h"

/*
 * What SW3 sends while Reaper is playing. 2026-11-23 capture (LoopMIDI_Tests.md
 * L7): Play while recording paused (Reaper replied Record, Play and Stop LEDs
 * on, timecode stopped), so this stays MCU_PLAY. If pausing plain playback ever
 * fails, set it to a note Reaper's MCU code ignores (0x66) and map that note to
 * the action "Transport: Pause" in Reaper.
 */
#define PAUSE_NOTE          MCU_PLAY

#define BLINK_HALF_MS       250

typedef struct {
    uint8_t bit;
    uint8_t note;
} button_note_t;

static __code const button_note_t panel_map[] = {
    { BTN_F1,     MCU_MUTE(0) },    /* mute/unmute strip 1 (track 1) */
    { BTN_F2,     MCU_MUTE(1) },    /* mute/unmute strip 2 (track 2) */
    { BTN_UP,     MCU_RECORD },
    { BTN_CENTER, MCU_PLAY },
    { BTN_DOWN,   MCU_STOP },
};

/* SW3 is handled separately (Play/Pause) */
static __code const button_note_t footswitch_map[] = {
    { FS_SW1, MCU_REC(0) },
    { FS_SW2, MCU_RECORD },
    { FS_SW4, MCU_STOP },
};

#define MAP_SIZE(m)         (sizeof(m) / sizeof(m[0]))

/* The message a real MCU sends when it starts. Reaper
   answers it by resetting the surface and resending all of its state. */
   // Cite here reaper_csurff repo
static __code const uint8_t mcu_hello[] = {
    0xF0, 0x00, 0x00, 0x66, 0x14, 0x01, 0x58, 0x59, 0x5A,
    0x57, 0x18, 0x61, 0x05, 0x57, 0x18, 0x61, 0x05, 0xF7
};

/* Reaper's LED state for the notes we show */
static uint8_t armed1;      /* note 0x00 */
static uint8_t rec_led;     /* note 0x5F */
static uint8_t play_led;    /* note 0x5E: playing or paused */
static uint8_t stop_led;    /* note 0x5D: stopped or paused */

static uint8_t sw3_note;    /* what SW3's last press sent, for its release */
static uint16_t blink_ms;
static uint8_t blink_on;

void surface_init(void)
{
    armed1 = 0;
    rec_led = 0;
    play_led = 0;
    /* Reaper's reply to the MCU hello has no Play/Stop/Record LED notes (2026-11-23
       capture), so assume stopped until the first transport change. If the board
       is reset while Reaper plays, LED4 is wrong until the next Play or Stop. */
    stop_led = 1;
    sw3_note = MCU_PLAY;
    blink_ms = 0;
    blink_on = 0;
}

void surface_announce(void)
{
    midi_send_raw(mcu_hello, sizeof(mcu_hello));
}

void surface_midi_in(uint8_t status, uint8_t data1, uint8_t data2)
{
    uint8_t on;
    uint8_t ch;
    uint16_t value14;

    if (status == MIDI_NOTE_ON) {
        on = (data2 != 0);          /* 0x7F on, 0x01 blink, 0x00 off */
    } else if (status == MIDI_NOTE_OFF) {
        on = 0;
    }  else if ((status & 0xF0) == MIDI_PITCH_BEND) {
        ch = status & 0x0F;
        value14 = ((uint16_t)data2 << 7) | data1;

        if (ch < FADER_COUNT && !fader_touched(ch)) {
            (void)motors_goto(ch, fader_pb_to_adc(ch, value14));
        }
        return;
    } else {
        return;                     /* only here to catch Reaper sending back other status bytes outside of note on/off */
    }
    switch (data1) {
    case MCU_REC(0):
        armed1 = on;
        break;
    case MCU_RECORD:
        rec_led = on;
        break;
    case MCU_PLAY:
        play_led = on;
        break;
    case MCU_STOP:
        stop_led = on;
        break;
    default:
        break;
    }
}

static void send_map(__code const button_note_t *map, uint8_t size,
                     uint8_t pressed, uint8_t released)
{
    uint8_t i;

    for (i = 0; i < size; i++) {
        if (pressed & map[i].bit) {
            midi_note_on(0, map[i].note, MCU_PRESS);
        }
        if (released & map[i].bit) {
            midi_note_on(0, map[i].note, MCU_RELEASE);
        }
    }
}

void surface_every_ms(void)
{
    uint8_t pressed, released;
    uint8_t playing = play_led && !stop_led;
    uint8_t paused = play_led && stop_led;
    uint8_t stopped = stop_led && !play_led;
    uint8_t leds = 0;

    pressed = buttons_pressed();
    released = buttons_released();
    if (pressed | released) {
        send_map(panel_map, MAP_SIZE(panel_map), pressed, released);
    }

    pressed = footswitch_pressed();
    released = footswitch_released();
    if (pressed | released) {
        send_map(footswitch_map, MAP_SIZE(footswitch_map), pressed, released);
        /* TODO: fix this, FS_SW3 triggers PLAY (0x5E) regardless, 
         * Reaper handles pausing if we're playing so it's pointless to have this separate
         */
        if (pressed & FS_SW3) {
            sw3_note = playing ? PAUSE_NOTE : MCU_PLAY;
            midi_note_on(0, sw3_note, MCU_PRESS);
        }
        if (released & FS_SW3) {
            midi_note_on(0, sw3_note, MCU_RELEASE);
        }
    }

    if (++blink_ms >= BLINK_HALF_MS) {
        blink_ms = 0;
        blink_on = !blink_on;
    }
    if (armed1) {
        leds |= FS_SW1;
    }
    if (rec_led) {
        leds |= FS_SW2;
    }
    if (playing || (paused && blink_on)) {
        leds |= FS_SW3;
    }
    if (stopped) {
        leds |= FS_SW4;
    }
    footswitch_set_leds(leds);      /* LED n sits next to switch n */
}
