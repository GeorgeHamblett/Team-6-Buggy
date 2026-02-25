 /*
 * MAIN Generated Driver File
 * 
 * @file main.c
 * 
 * @defgroup main MAIN
 * 
 * @brief This is the generated driver implementation file for the MAIN driver.
 *
 * @version MAIN Driver Version 1.0.2
 *
 * @version Package Version: 3.1.2
*/

/*
© [2026] Microchip Technology Inc. and its subsidiaries.

    Subject to your compliance with these terms, you may use Microchip 
    software and any derivatives exclusively with Microchip products. 
    You are responsible for complying with 3rd party license terms  
    applicable to your use of 3rd party software (including open source  
    software) that may accompany Microchip software. SOFTWARE IS ?AS IS.? 
    NO WARRANTIES, WHETHER EXPRESS, IMPLIED OR STATUTORY, APPLY TO THIS 
    SOFTWARE, INCLUDING ANY IMPLIED WARRANTIES OF NON-INFRINGEMENT,  
    MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE. IN NO EVENT 
    WILL MICROCHIP BE LIABLE FOR ANY INDIRECT, SPECIAL, PUNITIVE, 
    INCIDENTAL OR CONSEQUENTIAL LOSS, DAMAGE, COST OR EXPENSE OF ANY 
    KIND WHATSOEVER RELATED TO THE SOFTWARE, HOWEVER CAUSED, EVEN IF 
    MICROCHIP HAS BEEN ADVISED OF THE POSSIBILITY OR THE DAMAGES ARE 
    FORESEEABLE. TO THE FULLEST EXTENT ALLOWED BY LAW, MICROCHIP?S 
    TOTAL LIABILITY ON ALL CLAIMS RELATED TO THE SOFTWARE WILL NOT 
    EXCEED AMOUNT OF FEES, IF ANY, YOU PAID DIRECTLY TO MICROCHIP FOR 
    THIS SOFTWARE.
*/
#include "mcc_generated_files/system/system.h"

uint16_t ADCresult;
uint16_t DutyCycle;

uint16_t ADCleft;
uint16_t ADCright;
int16_t  error;

#define MOTOR_MIN_DUTY   40
#define MOTOR_MAX_DUTY   180
#define MOTOR_SCALE_MAX  596
#define SERVO_CENTRE     469
#define SERVO_MIN        350
#define SERVO_MAX        590
#define KP_STEER         2
#define STEER_SCALE      64
#define ERROR_DEADBAND   5

static inline uint16_t clamp_u16(int32_t x, uint16_t lo, uint16_t hi)
{
    if (x < (int32_t)lo) return lo;
    if (x > (int32_t)hi) return hi;
    return (uint16_t)x;
}

static inline uint16_t clamp_motor(int32_t x)
{
    if (x < MOTOR_MIN_DUTY) return MOTOR_MIN_DUTY;
    if (x > MOTOR_MAX_DUTY) return MOTOR_MAX_DUTY;
    return (uint16_t)x;
}

void timer_Interrupt_Routine(void)
{
    IO_RC1_Toggle(); 
    ADCleft = (uint16_t)ADC_ChannelSelectAndConvert(ADC_CHANNEL_ANC2);

#ifdef ADC_CHANNEL_ANC3
    ADCright = (uint16_t)ADC_ChannelSelectAndConvert(ADC_CHANNEL_ANC3);
    error = (int16_t)ADCright - (int16_t)ADCleft;
#else
    ADCright = 0;
    error = 0;
#endif
    
    if (error > -ERROR_DEADBAND && error < ERROR_DEADBAND)
        error = 0;
    
    int32_t servoCmd = (int32_t)SERVO_CENTRE + ((int32_t)KP_STEER * (int32_t)error) / STEER_SCALE;
    uint16_t servoDuty = clamp_u16(servoCmd, SERVO_MIN, SERVO_MAX);

    CCP1_LoadDutyValue(servoDuty);
    ADCresult = ADCleft;

    DutyCycle = (uint16_t)(((int32_t)MOTOR_SCALE_MAX * (uint32_t)ADCresult) / 1024);

    DutyCycle = clamp_motor(DutyCycle);

    PWM5_LoadDutyValue(DutyCycle);
}


int main(void)
{
    SYSTEM_Initialize();

    INTERRUPT_GlobalInterruptEnable();
    INTERRUPT_PeripheralInterruptEnable();
    TMR0_OverflowCallbackRegister(timer_Interrupt_Routine);

    while(1)
    {
    }
}