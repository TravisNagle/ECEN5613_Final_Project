#include "motors.h"

#define MOTOR_COUNT                 2U
#define MOTOR_GOTO_TOLERANCE        15U
#define MOTOR_GOTO_DUTY             128U
#define MOTOR_GOTO_SAMPLES          1U

#define MOTOR_MOVE_IDLE             0U
#define MOTOR_MOVE_MOVING           1U
#define MOTOR_MOVE_STOPPING         2U

#define STOP_DISTANCE               90U
#define BRAKE_UPDATES               20U

#define MOTOR_MOVE_TIMEOUT           1000U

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

    PWM0 = 0;
    PWM1 = 0;
    u14_latch = 0;
    motor_last_val = 0;
    CMOD = CMOD_FOSC_DIV4;
    CCON = CCON_CR;                               /* PCA counter runs; the pins stay low until enabled */
    CCAPM0 = CCAPM_OFF;
    CCAPM1 = CCAPM_OFF;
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
    uint8_t motor_mask = (0x03U << (motor_index * 2));
    uint8_t new_val = motor_last_val & (uint8_t)~motor_mask;

    new_val |= (direction << (motor_index * 2));

    if (new_val & (MOTOR1_MASK | MOTOR2_MASK)) {
        new_val |= STBY_BIT;
    } else {
        new_val &= (uint8_t)~STBY_BIT;
    }

    motor_last_val = new_val;
    u14_latch = motor_last_val;
}

void motors_speed(uint8_t motor_index, uint8_t duty)
{
    if (motor_index == 0) {
        if (duty == 0) {
            CCAPM0 = CCAPM_OFF;
            PWM0 = 0;
        } else {
            CCAP0H = (uint8_t)(256U - duty);
            CCAPM0 = CCAPM_PWM8;
            PWM0 = 1;                               /* latch high so the PCA output can drive the pin */
        }
    } else if (motor_index == 1) {
        if (duty == 0) {
            CCAPM1 = CCAPM_OFF;
            PWM1 = 0;
        } else {
            CCAP1H = (uint8_t)(256U - duty);
            CCAPM1 = CCAPM_PWM8;
            PWM1 = 1;                               /* latch high so the PCA output can drive the pin */
        }
    }
}

static uint16_t read_motor_position(uint8_t motor_index)
{
    uint16_t sum = 0;
    uint8_t sample;
    uint8_t channel = (motor_index == 0) ? ADC_CH_FADER1 : ADC_CH_FADER2;

    for (sample = 0; sample < MOTOR_GOTO_SAMPLES; sample++) {
        sum += adc_read(channel);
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
                motors_speed(motor_index, 0);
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
                       && (abs_error <= STOP_DISTANCE || move_direction[motor_index] != want)) {
                motors_speed(motor_index, 0);
                motors_set(motor_index, MOTOR_BRAKE);
                move_direction[motor_index] = MOTOR_COAST;
                move_timer[motor_index] = BRAKE_UPDATES;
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
    motors_speed(motor_index, 0);
    motors_set(motor_index, MOTOR_COAST);
    move_state[motor_index] = MOTOR_MOVE_IDLE;
    move_direction[motor_index] = MOTOR_COAST;
}
