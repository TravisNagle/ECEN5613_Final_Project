/**
* @file surface.h
* @brief This header file provides an abstraction for the Mackie Control (MCU)
* surface.
*
* The Mackie Control (MCU) side of the controller: maps the panel buttons and
* the footswitches to MCU notes, keeps Reaper's reported state (arm, record,
* play, stop) and shows it on the footswitch LEDs. It also keeps the track the
* D-pad selects, shows it on the LCD, and passes Reaper's fader positions to
* the motors.
*
* @author Travis Nagle
* @date December 7 2026
* @version 4.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite Reaper csurf_mcu.cpp (reaper-sdk; main branch, line numbers may drift):
* MCU note numbers, LED behaviour, and the fader positions Reaper sends to the
* surface (SetSurfaceVolume, lines 1161-1183):
* https://github.com/justinfrankel/reaper-sdk/blob/main/reaper-plugins/reaper_csurf/csurf_mcu.cpp
* @cite "Mackie Control MIDI Map" (third-party table, used as a cross-check):
* https://www.rncbc.org/drupal/files/Mackie%20Control%20MIDI%20Map.pdf
*
* Drafted with AI assistance (Anthropic Claude). Identifier names, headers and
* comments formatted with AI assistance.
*/

#ifndef SURFACE_H
#define SURFACE_H

#include <stdint.h>
#include "midi.h"

/* Start-up menu on the 16 x 4 LCD: the row of each line, and where the track
   number sits in "Now on Track 1". */
#define SURFACE_MENU_TITLE_ROW 0U
#define SURFACE_MENU_NAME_ROW 1U
#define SURFACE_MENU_TRACK_ROW 3U
#define SURFACE_MENU_FIRST_COLUMN 0U
#define SURFACE_MENU_TRACK_NUMBER_COLUMN 13U
#define SURFACE_MENU_FIRST_TRACK_CHARACTER '1'

/*
 * What SW3 sends while Reaper is playing. 2026-11-23 capture (LoopMIDI_Tests.md
 * L7): Play while recording paused (Reaper replied Record, Play and Stop LEDs
 * on, timecode stopped), so this stays MCU_PLAY. If pausing plain playback ever
 * fails, set it to a note Reaper's MCU code ignores (0x66) and map that note to
 * the action "Transport: Pause" in Reaper.
 */
#define SURFACE_PAUSE_NOTE MCU_PLAY

/* Half of the LED3 blink period while paused, in milliseconds */
#define SURFACE_BLINK_HALF_MS 250

/* Number of entries in a button map */
#define SURFACE_MAP_SIZE(m) (sizeof(m) / sizeof(m[0]))

/**
 * @brief Clears the stored Reaper state and selects track 1.
 *
 * @return None.
 */
void surface_init(void);

/**
 * @brief Sends the MCU start-up message.
 *
 * Tells Reaper a surface has just started, so it resends its state (LEDs, fader
 * positions). Call once after the UART is running.
 *
 * @return None.
 */
void surface_announce(void);

/**
 * @brief Turns button and footswitch changes into MCU notes and updates the
 * footswitch LEDs.
 *
 * Call once per millisecond, after buttons_poll() and footswitch_poll().
 *
 * @return None.
 */
void surface_every_ms(void);

/**
 * @brief Handles one complete channel message from Reaper (from midi_in.c).
 *
 * @param status Status byte, with the channel in the low four bits.
 * @param data1 First data byte.
 * @param data2 Second data byte.
 * @return None.
 */
void surface_midi_in(uint8_t status, uint8_t data1, uint8_t data2);

#endif /* SURFACE_H */
