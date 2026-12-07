/**
* @file motors.c
* @brief This file implements the driver for the two fader motors.
*
* This file drives the fader motors through the TB6612 H-bridge: direction bits
* through the U14 latch and speed by PCA PWM on CEX0 and CEX1. A move to a
* target position runs as a state machine (idle, moving, stopping) that
* motors_task() updates every millisecond.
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

#include "motors.h"

static __code const uint16_t motor_position_min[MOTOR_COUNT] = { 33U, 31U };
static __code const uint16_t motor_position_max[MOTOR_COUNT] = { 997U, 992U };

static volatile __xdata __at(ADDR_MOTOR_LATCH) uint8_t u14_latch;


static uint8_t motor_last_val;
static uint8_t move_state[MOTOR_COUNT];
static uint8_t move_timer[MOTOR_COUNT];
static uint16_t move_target[MOTOR_COUNT];
static uint8_t move_direction[MOTOR_COUNT];
static uint16_t move_elapsed[MOTOR_COUNT];

void motors_init(void)
{
    uint8_t i;

    PWM0 = MOTOR_PWM_PIN_LOW;
    PWM1 = MOTOR_PWM_PIN_LOW;
    u14_latch = 0;
    motor_last_val = 0;
    CMOD = MOTOR_CMOD_FOSC_DIV4;
    CCON = MOTOR_CCON_CR;  /* PCA counter runs; the pins stay low until enabled */
    CCAPM0 = MOTOR_CCAPM_OFF;
    CCAPM1 = MOTOR_CCAPM_OFF;
    for (i = 0; i < MOTOR_COUNT; i++) {
        move_state[i] = MOTOR_MOVE_IDLE;
        move_timer[i] = 0;
        move_target[i] = 0;
        move_direction[i] = MOTOR_COAST;
        move_elapsed[i] = 0;
    }
}

void motors_set(uint8_t motor_index, uint8_t direction)
{
    uint8_t motor_mask = (MOTOR_DIRECTION_MASK << (motor_index * MOTOR_DIRECTION_BITS));
    uint8_t new_val = motor_last_val & (uint8_t)~motor_mask;

    new_val |= (direction << (motor_index * MOTOR_DIRECTION_BITS));

    if (new_val & (MOTOR1_MASK | MOTOR2_MASK)) {
        new_val |= MOTOR_STBY_BIT;
    } else {
        new_val &= (uint8_t)~MOTOR_STBY_BIT;
    }

    motor_last_val = new_val;
    u14_latch = motor_last_val;
}

void motors_speed(uint8_t motor_index, uint8_t duty)
{
    if (motor_index == 0) {
        if (duty == MOTOR_DUTY_OFF) {
            CCAPM0 = MOTOR_CCAPM_OFF;
            PWM0 = MOTOR_PWM_PIN_LOW;
        } else {
            CCAP0H = (uint8_t)(MOTOR_PWM_PERIOD_COUNTS - duty);
            CCAPM0 = MOTOR_CCAPM_PWM8;
            PWM0 = MOTOR_PWM_PIN_HIGH;  /* latch high so the PCA output can drive the pin */
        }
    } else if (motor_index == 1) {
        if (duty == MOTOR_DUTY_OFF) {
            CCAPM1 = MOTOR_CCAPM_OFF;
            PWM1 = MOTOR_PWM_PIN_LOW;
        } else {
            CCAP1H = (uint8_t)(MOTOR_PWM_PERIOD_COUNTS - duty);
            CCAPM1 = MOTOR_CCAPM_PWM8;
            PWM1 = MOTOR_PWM_PIN_HIGH;  /* latch high so the PCA output can drive the pin */
        }
    }
}

static uint16_t read_motor_position(uint8_t motor_index)
{
    uint16_t sum = 0;
    uint8_t sample;
    uint8_t channel = (motor_index == 0) ? ADC_CH_FADER1 : ADC_CH_FADER2;

    for (sample = 0; sample < MOTOR_GOTO_SAMPLES; sample++) {
        sum += mcp_read(channel);
    }
    return sum / MOTOR_GOTO_SAMPLES;
}

uint8_t motors_goto(uint8_t motor_index, uint16_t target)
{
    uint8_t current_state;

    /* Validation */
    if (motor_index >= MOTOR_COUNT
        || target < motor_position_min[motor_index]
        || target > motor_position_max[motor_index]) {
        return 0;
    }

    current_state = move_state[motor_index];
    move_target[motor_index] = target;
    move_elapsed[motor_index] = 0;

    if (current_state == MOTOR_MOVE_STOPPING) {
        return 1;
    } else if (current_state == MOTOR_MOVE_IDLE){
        move_state[motor_index] = MOTOR_MOVE_MOVING;
    }

    return 1;
}

void motors_task(void)
{
    uint8_t motor_index;

    for (motor_index = 0; motor_index < MOTOR_COUNT; motor_index++) {
        if (move_state[motor_index] != MOTOR_MOVE_IDLE) {
            move_elapsed[motor_index]++;

            if (move_elapsed[motor_index] >= MOTOR_MOVE_TIMEOUT) {
                motors_speed(motor_index, MOTOR_DUTY_OFF);
                motors_set(motor_index, MOTOR_COAST);
                move_state[motor_index] = MOTOR_MOVE_IDLE;
                move_direction[motor_index] = MOTOR_COAST;
                continue;
            }
        }

        switch (move_state[motor_index]) {
        case MOTOR_MOVE_MOVING: {
            uint16_t current_position = read_motor_position(motor_index);
            int16_t position_error = (int16_t)move_target[motor_index] - (int16_t)current_position;
            uint16_t abs_error = (position_error < 0) ? -position_error : position_error;
            uint8_t want = position_error > 0 ? MOTOR_FORWARD : MOTOR_REVERSE;

            if (abs_error <= MOTOR_GOTO_TOLERANCE && move_direction[motor_index] == MOTOR_COAST) {
                move_state[motor_index] = MOTOR_MOVE_IDLE;
            } else if (move_direction[motor_index] != MOTOR_COAST
                       && (abs_error <= MOTOR_STOP_DISTANCE || move_direction[motor_index] != want)) {
                motors_speed(motor_index, MOTOR_DUTY_OFF);
                motors_set(motor_index, MOTOR_BRAKE);
                move_direction[motor_index] = MOTOR_COAST;
                move_timer[motor_index] = MOTOR_BRAKE_UPDATES;
                move_state[motor_index] = MOTOR_MOVE_STOPPING;
            } else {
                motors_set(motor_index, want);
                motors_speed(motor_index, MOTOR_GOTO_DUTY);
                move_direction[motor_index] = want;
            }
            break;
        }
        case MOTOR_MOVE_STOPPING: {
            if (--move_timer[motor_index] == 0) {
                motors_set(motor_index, MOTOR_COAST);
                uint16_t position = read_motor_position(motor_index);
                int16_t position_error = (int16_t)move_target[motor_index] - (int16_t)position;
                uint16_t abs_error = (position_error < 0) ? -position_error : position_error;

                if (abs_error <= MOTOR_GOTO_TOLERANCE) {
                    move_state[motor_index] = MOTOR_MOVE_IDLE;
                } else {
                    move_state[motor_index] = MOTOR_MOVE_MOVING;
                }
            }
            break;
        }
        default: {
            break;
        }
        }
    }
}

uint8_t motors_busy(uint8_t motor_index)
{
    if (motor_index >= MOTOR_COUNT) {
        return 0;
    }
    return move_state[motor_index] != MOTOR_MOVE_IDLE;
}

void motors_stop(uint8_t motor_index)
{
    if (motor_index >= MOTOR_COUNT) {
        return;
    }
    motors_speed(motor_index, MOTOR_DUTY_OFF);
    motors_set(motor_index, MOTOR_COAST);
    move_state[motor_index] = MOTOR_MOVE_IDLE;
    move_direction[motor_index] = MOTOR_COAST;
}
