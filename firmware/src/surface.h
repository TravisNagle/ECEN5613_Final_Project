/*
 * File        : surface.h
 * Author      : Travis Nagle (drafted with AI assistance, Anthropic Claude)
 * Revision    : 1, 2026-11-23
 * Project     : ECEN 5613 final project, 8051 firmware
 * Description : The Mackie Control (MCU) side of the controller: maps the panel
 *               buttons and the footswitches to MCU notes, keeps Reaper's
 *               reported state (arm, record, play, stop) and shows it on the
 *               footswitch LEDs.
 * Status      : DRAFTED, not yet run on hardware
 * Leveraged   : none
 */
#ifndef SURFACE_H
#define SURFACE_H

#include <stdint.h>

void surface_init(void);

/* Tells Reaper a surface has just started, so it resends its state (LEDs, fader
   positions). Call once after the UART is running. */
void surface_announce(void);

/* Call once per millisecond, after buttons_poll() and footswitch_poll(). */
void surface_every_ms(void);

/* One complete channel message from Reaper (from midi_in.c). */
void surface_midi_in(uint8_t status, uint8_t data1, uint8_t data2);

#endif /* SURFACE_H */
