/**
* @file fader.h
* @brief This header file provides an abstraction for the two motorized faders.
*
* Faders 1 and 2 as Mackie Control (MCU) faders 1 and 2: position as pitch bend
* on channels 1-2, touch as notes 0x68-0x69 (Hardware_Map section 5). Touch
* comes from the AT42QT1010 sensors (TOUCH1 at 0xF800 bit 7, TOUCH2 on P1.5).
*
* @author Travis Nagle
* @date December 7 2026
* @version 2.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite ECEN 5613 Lab 4 config.h (same author): the ADC_ constant names.
* @cite Hardware_Map section 3.5: touch debounce and power-up wait.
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

#ifndef FADER_H
#define FADER_H

#include "board.h"

#define FADER_COUNT         2
#define FADER_PERIOD_MS     10      /* call faders_task() this often */

/* Pot ends measured on the bench, 2026-11-22 (Hardware_Map Rev 13.9), with a
   2-count margin so the stops always clamp to 0 and 16383. Re-measure with
   LoopMIDI_Tests.md L12 if a fader is replaced. */
#define FADER1_ADC_MIN      33      /* measured 31 */
#define FADER1_ADC_MAX      997     /* measured 999 */
#define FADER2_ADC_MIN      31      /* measured 29 */
#define FADER2_ADC_MAX      992     /* measured 994 */
#define FADER_INVERT        0       /* 1 if the top of the travel reads low */

#define ADC_INITIAL_VALUE   0xFFFFU /* no reading sent yet */
#define ADC_FULL_SCALE_COUNTS 1024U
/* The deadband, in counts; the datasheet's slide noise is up to ~14 counts p-p */
#define ADC_CHANGE_THRESHOLD_COUNTS 4
#define FADER_SAMPLES       4       /* readings averaged per period */
#define FADER_TOUCH_HOLD_MS     250 /* a move keeps "touched" on this long */
#define FADER_TOUCH_MATCHES     3   /* sensor reads in a row before a change counts */
#define FADER_TOUCH_IGNORE_MS   300 /* AT42QT1010 calibrates for about 100 ms at power-up */

/* After a motor move ends, readings are absorbed this long unless the sensor
   is touched */
#define FADER_SETTLE_MS     100
#define FADER_PIN_INPUT     1       /* a port pin is an input when its latch is 1 */

/**
 * @brief Sets TOUCH2 as an input and resets the state of both faders.
 *
 * @return None.
 */
void faders_init(void);

/**
 * @brief Reads both faders and both touch sensors, and sends any MIDI that
 * changed.
 *
 * Call every FADER_PERIOD_MS.
 *
 * @param touch1_raw TOUCH1_BIT from the latest read of 0xF800 (non-zero =
 * touched).
 * @return None.
 */
void faders_task(uint8_t touch1_raw);

/**
 * @brief Converts a 14-bit MCU fader value to that fader's calibrated reading.
 *
 * @param n Fader index, 0 or 1.
 * @param value14 14-bit MCU fader value, 0-16383.
 * @return The matching ADC reading between that fader's measured ends.
 */
uint16_t fader_pb_to_adc(uint8_t n, uint16_t value14);

/**
 * @brief Reports the debounced state of a fader's touch sensor.
 *
 * @param n Fader index, 0 or 1.
 * @return 1 = touched, 0 = not touched or the index is out of range.
 */
uint8_t fader_touched(uint8_t n);

#endif
