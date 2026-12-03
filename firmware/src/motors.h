#ifndef MOTORS_H
#define MOTORS_H

#include "board.h"
#include "adc.h"

#define AIN1_BIT    0x01U
#define AIN2_BIT    0x02U
#define BIN1_BIT    0x04U
#define BIN2_BIT    0x08U
#define STBY_BIT    0x40U

#define MOTOR_COAST       0x00U
#define MOTOR_FORWARD     0x01U
#define MOTOR_REVERSE     0x02U
#define MOTOR_BRAKE       0x03U

#define MOTOR1_MASK     (AIN1_BIT | AIN2_BIT)
#define MOTOR2_MASK     (BIN1_BIT | BIN2_BIT)

#define CCAPM_ECOM      0x40U
#define CCAPM_PWM       0x02U
#define CCAPM_PWM8      (CCAPM_ECOM | CCAPM_PWM)
#define CCAPM_OFF       0x00U
#define CMOD_FOSC_DIV4  0x02U

#define CCON_CR         0x40U


void motors_init(void);
void motors_set(uint8_t motor_index, uint8_t direction);
void motors_speed(uint8_t motor_index, uint8_t duty);
uint8_t motors_goto(uint8_t motor_index, uint16_t target);
void motors_task(void);
uint8_t motors_busy(uint8_t motor_index);
void motors_stop(uint8_t motor_index);

#endif /* MOTORS_H */