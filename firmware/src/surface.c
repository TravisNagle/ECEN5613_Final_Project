/**
* @file surface.c
* @brief This file implements the Mackie Control (MCU) surface.
*
* Buttons -> MCU notes, and Reaper's MCU messages -> state. A press sends
* velocity 127 and a release velocity 0; Reaper acts on the press.
*
* Footswitch board:
*   SW1  arm/disarm selected track  note 0x00 + track  LED1 = selected track armed
*   SW2  Record                     note 0x5F          LED2 = recording
*   SW3  Play/Pause                 see below          LED3 = on playing, blinks paused
*   SW4  Stop                       note 0x5D          LED4 = stopped
* Panel: F1/F2 (under faders 1/2) mute/unmute tracks 1/2, note 0x10/0x11. The
* D-pad selects the track SW1 arms: LEFT 1, RIGHT 2, UP 3, DOWN 4, CENTER 5.
* The LCD shows the selected track.
*
* Faders: a pitch bend message from Reaper on channel n moves motor fader n,
* unless that fader is being touched.
*
* Transport state comes from Reaper's Play and Stop LED notes (csurf_mcu.cpp
* SetPlayState): Play LED = playing or paused, Stop LED = not playing. So both
* on = paused. SW3 sends Play when stopped or paused and SURFACE_PAUSE_NOTE
* when playing. Reaper's MCU code has no Pause button, but Play while recording
* paused in the 2026-11-23 capture (see SURFACE_PAUSE_NOTE).
*
* @author Travis Nagle
* @date December 7 2026
* @version 4.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite Reaper csurf_mcu.cpp (reaper-sdk), lines 16, 23-26, 412-423, 676-694,
* 1309-1327: MCU note numbers and LED behaviour.
* Also lines 609-633 (rec-arm and mute) and 1161-1183 (SetSurfaceVolume: the
* fader positions Reaper sends to the surface). Main branch, line numbers may
* drift:
* https://github.com/justinfrankel/reaper-sdk/blob/main/reaper-plugins/reaper_csurf/csurf_mcu.cpp
* @cite "Mackie Control MIDI Map" (third-party table, used as a cross-check):
* https://www.rncbc.org/drupal/files/Mackie%20Control%20MIDI%20Map.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#include "board.h"
#include "midi.h"
#include "buttons.h"
#include "footswitch.h"
#include "surface.h"
#include "fader.h"
#include "motors.h"
#include "lcd.h"

typedef struct {
    uint8_t bit;
    uint8_t note;
} button_note_t;

typedef struct {
    uint8_t bit;
    uint8_t track;
} dpad_track_t;

static __code const button_note_t panel_map[] = {
    { BTN_F1,     MCU_MUTE(0) },    /* mute/unmute strip 1 (track 1) */
    { BTN_F2,     MCU_MUTE(1) },    /* mute/unmute strip 2 (track 2) */
};

/* SW3/SW1 is handled separately (Play/Pause/Armed) */
static __code const button_note_t footswitch_map[] = {
    { FS_SW2, MCU_RECORD },
    { FS_SW4, MCU_STOP },
};

static __code const dpad_track_t dpad_map[] = {
    { BTN_LEFT,    0 },
    { BTN_RIGHT,   1 },
    { BTN_UP,      2 },
    { BTN_DOWN,    3 },
    { BTN_CENTER,  4 },
};

static uint8_t selected_track;  /* zero-based track index */

/* The message a real MCU sends when it starts. Reaper
   answers it by resetting the surface and resending all of its state. */
static __code const uint8_t mcu_hello[] = {
    0xF0, 0x00, 0x00, 0x66, 0x14, 0x01, 0x58, 0x59, 0x5A,
    0x57, 0x18, 0x61, 0x05, 0x57, 0x18, 0x61, 0x05, 0xF7
};

/* Reaper's LED state for the notes we show */
static uint8_t armed_tracks; /* rec-arm notes 0x00-0x07, bit 0 = strip 1 */
static uint8_t rec_led;     /* note 0x5F */
static uint8_t play_led;    /* note 0x5E: playing or paused */
static uint8_t stop_led;    /* note 0x5D: stopped or paused */

static uint8_t sw3_note;    /* what SW3's last press sent, for its release */
static uint8_t sw1_note;    /* what SW1's last press sent, for its release */
static uint16_t blink_ms;
static uint8_t blink_on;

void surface_init(void)
{
    armed_tracks = 0;
    rec_led = 0;
    play_led = 0;
    /* Reaper's reply to the MCU hello has no Play/Stop/Record LED notes (2026-11-23
       capture), so assume stopped until the first transport change. If the board
       is reset while Reaper plays, LED4 is wrong until the next Play or Stop. */
    stop_led = 1;
    sw3_note = MCU_PLAY;
    sw1_note = MCU_REC(0);
    blink_ms = 0;
    blink_on = 0;
    selected_track = 0;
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
    }  else if ((status & MIDI_STATUS_MASK) == MIDI_PITCH_BEND) {
        ch = status & MIDI_CHANNEL_MASK;
        value14 = ((uint16_t)data2 << MIDI_PB_MSB_SHIFT) | data1;

        if (ch < FADER_COUNT && !fader_touched(ch)) {
            (void)motors_goto(ch, fader_pb_to_adc(ch, value14));
        }
        return;
    } else {
        return;                     /* only here to catch Reaper sending back other status bytes outside of note on/off */
    }
    if (data1 <= MCU_REC(MCU_LAST_STRIP)) {
        uint8_t track_mask = (uint8_t)(1U << data1);

        if (on) {
            armed_tracks |= track_mask;
        } else {
            armed_tracks &= (uint8_t)~track_mask;
        }
        return;
    }
    switch (data1) {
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
            midi_note_on(MCU_NOTE_CHANNEL, map[i].note, MCU_PRESS);
        }
        if (released & map[i].bit) {
            midi_note_on(MCU_NOTE_CHANNEL, map[i].note, MCU_RELEASE);
        }
    }
}

void surface_every_ms(void)
{
    uint8_t pressed, released;
    uint8_t new_track = selected_track;
    uint8_t i;
    uint8_t playing = play_led && !stop_led;
    uint8_t paused = play_led && stop_led;
    uint8_t stopped = stop_led && !play_led;
    uint8_t leds = 0;

    pressed = buttons_pressed();
    for (i = 0; i < SURFACE_MAP_SIZE(dpad_map); i++) {
        if (pressed & dpad_map[i].bit) {
            new_track = dpad_map[i].track;
        }
    }
    if (new_track != selected_track) {
        selected_track = new_track;
        lcdgotoxy(SURFACE_MENU_TRACK_ROW, SURFACE_MENU_TRACK_NUMBER_COLUMN);
        lcdputch(SURFACE_MENU_FIRST_TRACK_CHARACTER + selected_track);
    }

    released = buttons_released();
    if (pressed | released) {
        send_map(panel_map, SURFACE_MAP_SIZE(panel_map), pressed, released);
    }

    pressed = footswitch_pressed();
    released = footswitch_released();
    if (pressed | released) {
        send_map(footswitch_map, SURFACE_MAP_SIZE(footswitch_map), pressed, released);
        /* TODO: fix this, FS_SW3 triggers PLAY (0x5E) regardless, 
         * Reaper handles pausing if we're playing so it's pointless to have this separate
         */
        if (pressed & FS_SW3) {
            sw3_note = playing ? SURFACE_PAUSE_NOTE : MCU_PLAY;
            midi_note_on(MCU_NOTE_CHANNEL, sw3_note, MCU_PRESS);
        }
        if (released & FS_SW3) {
            midi_note_on(MCU_NOTE_CHANNEL, sw3_note, MCU_RELEASE);
        }
        if (pressed & FS_SW1) {
            sw1_note = MCU_REC(selected_track);
            midi_note_on(MCU_NOTE_CHANNEL, sw1_note, MCU_PRESS);
        }
        if (released & FS_SW1) {
            midi_note_on(MCU_NOTE_CHANNEL, sw1_note, MCU_RELEASE);
        }
    }

    if (++blink_ms >= SURFACE_BLINK_HALF_MS) {
        blink_ms = 0;
        blink_on = !blink_on;
    }
    if (armed_tracks & (uint8_t)(1U << selected_track)) {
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
