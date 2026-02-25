#include "buggy_io.h"

#include "mcc_generated_files/system/system.h"

uint16_t BuggyIO_ReadLeftSensorRaw(void)
{
    return (uint16_t)ADC_ChannelSelectAndConvert(ADC_CHANNEL_ANA0);
}

uint16_t BuggyIO_ReadRightSensorRaw(void)
{
    return (uint16_t)ADC_ChannelSelectAndConvert(ADC_CHANNEL_ANC2);
}

void BuggyIO_SetServoDuty(uint16_t duty)
{
    CCP1_LoadDutyValue(duty);
}

void BuggyIO_SetMotorDuty(uint16_t duty)
{
    PWM5_LoadDutyValue(duty);
}

void BuggyIO_InitializeOutputsSafe(void)
{
    BuggyIO_SetServoDuty(BUGGY_SERVO_DUTY_CENTER);
    BuggyIO_SetMotorDuty(0U);
}

void BuggyIO_TickDebugPinToggle(void)
{
    IO_RC1_Toggle();
}
