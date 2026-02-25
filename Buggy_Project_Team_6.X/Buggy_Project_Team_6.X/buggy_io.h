#ifndef BUGGY_IO_H
#define BUGGY_IO_H

#include <stdint.h>

/*
 * Hardware mapping through MCC-generated APIs:
 *  - Left sensor ADC channel:  IO_RA0 / ADC_CHANNEL_ANA0
 *  - Right sensor ADC channel: IO_RC2 / ADC_CHANNEL_ANC2
 *  - Servo output: CCP1 on RA2 (TMR2-based, 20 ms period)
 *  - Motor output: PWM5 on RA4 (TMR6-based, ~5 kHz)
 */

#define BUGGY_ADC_MAX_COUNT            (1023U)
#define BUGGY_ADC_VREF_VOLTS           (5.0f)

#define BUGGY_SERVO_DUTY_MIN           (313U)  /* ~1.0 ms @ 20 ms period */
#define BUGGY_SERVO_DUTY_CENTER        (469U)  /* ~1.5 ms @ 20 ms period */
#define BUGGY_SERVO_DUTY_MAX           (625U)  /* ~2.0 ms @ 20 ms period */

#define BUGGY_MOTOR_DUTY_MAX           (596U)  /* 4*(PR6+1)-4 for PR6=149 */
#define BUGGY_MOTOR_DUTY_SAFE_MAX      (420U)

#define BUGGY_CONTROL_DT_S             (0.05f) /* TMR0 period is 50 ms */

void BuggyIO_InitializeOutputsSafe(void);
uint16_t BuggyIO_ReadLeftSensorRaw(void);
uint16_t BuggyIO_ReadRightSensorRaw(void);
void BuggyIO_SetServoDuty(uint16_t duty);
void BuggyIO_SetMotorDuty(uint16_t duty);
void BuggyIO_TickDebugPinToggle(void);

#endif
