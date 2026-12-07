/**
* @file motors.h
* @brief This header file provides an abstraction for the two fader motors.
*
* This file defines the interface for driving the fader motors through the
* TB6612 H-bridge: direction through the U14 latch, speed by PCA PWM, and moves
* to a target fader position. It also includes constants related to the latch
* bits, the PCA registers and the move settings.
*
* @author Travis Nagle
* @date December 7 2026
* @version 1.0
* @tools SDCC 4.6.0, BatchISP/FLIP.
*
* @cite Toshiba TB6612FNG datasheet: H-SW control function table (IN1, IN2, PWM,
* STBY). Toshiba link, then the Adafruit-hosted copy:
* https://toshiba.semicon-storage.com/info/docget.jsp?did=10660&prodName=TB6612FNG
* https://cdn-shop.adafruit.com/datasheets/TB6612FNG_datasheet_en_20121101.pdf
* @cite SparkFun, "TB6612FNG Hookup Guide":
* https://learn.sparkfun.com/tutorials/tb6612fng-hookup-guide
* @cite Adafruit, TB6612 motor driver breakout guide:
* https://learn.adafruit.com/adafruit-tb6612-h-bridge-dc-stepper-motor-driver-breakout
* @cite Atmel AT89C51RB2/RC2 datasheet (doc4180), PCA section: CMOD, CCON,
* CCAPMn and 8-bit PWM with CCAPnL/CCAPnH:
* https://ww1.microchip.com/downloads/en/DeviceDoc/doc4180.pdf
* @cite SparkFun, "Pulse Width Modulation" tutorial:
* https://learn.sparkfun.com/tutorials/pulse-width-modulation
* @cite TI CD74HCT273 datasheet (U14, the write-only direction latch):
* https://www.ti.com/lit/ds/symlink/cd74hct273.pdf
* @cite SDCC 4.6.0 manual: __xdata __at absolute addressing:
* https://sdcc.sourceforge.net/doc/sdccman.pdf
* @cite Wikipedia, "H-bridge" and "Brushed DC electric motor":
* https://en.wikipedia.org/wiki/H-bridge
* https://en.wikipedia.org/wiki/Brushed_DC_electric_motor
* @cite tttapa, "Motorized Faders" and "PID Tuning":
* https://tttapa.github.io/Pages/Arduino/Control-Theory/Motor-Fader/index.html
* https://tttapa.github.io/Pages/Arduino/Control-Theory/Motor-Fader/PID-Tuning.html
* @cite Tim Wescott, "PID Without a PhD" (PJRC-hosted copy):
* https://www.pjrc.com/docs/pid
*
* Identifier names, headers and comments formatted with AI assistance, all code
* is written by hand.
*/

#ifndef MOTORS_H
#define MOTORS_H

#include "board.h"
#include "spi.h"

/* U14 latch bits (TB6612 inputs) */
#define MOTOR_AIN1_BIT    0x01U
#define MOTOR_AIN2_BIT    0x02U
#define MOTOR_BIN1_BIT    0x04U
#define MOTOR_BIN2_BIT    0x08U
#define MOTOR_STBY_BIT    0x40U

/* Direction values for motors_set() */
#define MOTOR_COAST       0x00U
#define MOTOR_FORWARD     0x01U
#define MOTOR_REVERSE     0x02U
#define MOTOR_BRAKE       0x03U

#define MOTOR1_MASK     (MOTOR_AIN1_BIT | MOTOR_AIN2_BIT)
#define MOTOR2_MASK     (MOTOR_BIN1_BIT | MOTOR_BIN2_BIT)

/* Each motor has two direction bits in the latch */
#define MOTOR_DIRECTION_MASK    0x03U
#define MOTOR_DIRECTION_BITS    2

/* PCA registers */
#define MOTOR_CCAPM_ECOM      0x40U
#define MOTOR_CCAPM_PWM       0x02U
#define MOTOR_CCAPM_PWM8      (MOTOR_CCAPM_ECOM | MOTOR_CCAPM_PWM)
#define MOTOR_CCAPM_OFF       0x00U
#define MOTOR_CMOD_FOSC_DIV4  0x02U
#define MOTOR_CCON_CR         0x40U

/* 8-bit PWM: the compare value is the period minus the duty */
#define MOTOR_PWM_PERIOD_COUNTS     256U
#define MOTOR_DUTY_OFF              0
#define MOTOR_PWM_PIN_HIGH          1
#define MOTOR_PWM_PIN_LOW           0

#define MOTOR_COUNT                 2U
#define MOTOR_GOTO_TOLERANCE        15U     /* counts either side of the target that count as arrived */
#define MOTOR_GOTO_DUTY             128U    /* PWM duty while driving, 0-255 */
#define MOTOR_GOTO_SAMPLES          1U      /* ADC readings averaged per position read */

#define MOTOR_MOVE_IDLE             0U
#define MOTOR_MOVE_MOVING           1U
#define MOTOR_MOVE_STOPPING         2U

#define MOTOR_STOP_DISTANCE         90U     /* counts before the target where the brake goes on */
#define MOTOR_BRAKE_UPDATES         20U     /* updates (ms) the brake is held */

#define MOTOR_MOVE_TIMEOUT          1000U   /* updates (ms) before a move is cancelled */

/**
 * @brief Sets the PWM pins low, clears the latch, starts the PCA counter and
 * resets the move state of both motors.
 *
 * @return None.
 */
void motors_init(void);

/**
 * @brief Writes one motor's direction bits to the U14 latch.
 *
 * STBY is raised while either motor has a direction other than coast.
 *
 * @param motor_index Motor to change, 0 or 1.
 * @param direction MOTOR_COAST, MOTOR_FORWARD, MOTOR_REVERSE or MOTOR_BRAKE.
 * @return None.
 */
void motors_set(uint8_t motor_index, uint8_t direction);

/**
 * @brief Sets one motor's PWM duty.
 *
 * A duty of MOTOR_DUTY_OFF turns the PWM module off and holds the pin low.
 *
 * @param motor_index Motor to change, 0 or 1.
 * @param duty PWM duty, 0-255.
 * @return None.
 */
void motors_speed(uint8_t motor_index, uint8_t duty);

/**
 * @brief Starts a move to a fader position, or changes the target of a move
 * that is already running.
 *
 * @param motor_index Motor to move, 0 or 1.
 * @param target Fader position to reach, in ADC counts.
 * @return 1 if the move was accepted, or 0 if the motor index or the target is
 * out of range.
 */
uint8_t motors_goto(uint8_t motor_index, uint16_t target);

/**
 * @brief Runs the move state machine for both motors.
 *
 * Call once per millisecond.
 *
 * @return None.
 */
void motors_task(void);

/**
 * @brief Reports whether a motor is in the middle of a move.
 *
 * @param motor_index Motor to check, 0 or 1.
 * @return Nonzero while a move is running, or zero when the motor is idle or
 * the index is out of range.
 */
uint8_t motors_busy(uint8_t motor_index);

/**
 * @brief Cancels a motor's move: PWM off, coast, idle.
 *
 * @param motor_index Motor to stop, 0 or 1.
 * @return None.
 */
void motors_stop(uint8_t motor_index);

#endif
