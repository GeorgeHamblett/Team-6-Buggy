#include "mcc_generated_files/system/system.h"

#include "buggy_io.h"
#include "control.h"

/* Compile user modules without modifying MCC build lists. */
#include "buggy_io.c"
#include "control.c"

/*
 * EEE2008 buggy control overview (PIC16F18326 + MCC):
 *  - Left sensor  : ADC ANA0 (RA0)
 *  - Right sensor : ADC ANC2 (RC2)
 *  - Servo output : CCP1 on RA2, 20 ms period (TMR2), command clamped to 1.0..2.0 ms
 *  - Motor output : PWM5 on RA4, ~5 kHz (TMR6)
 *  - Control tick : TMR0 overflow callback, 50 ms (dt = 0.05 s)
 *
 * Controller mode is selected in control.c via CONTROL_MODE_SELECTION:
 *  - CONTROL_MODE_P / CONTROL_MODE_PI / CONTROL_MODE_PID
 */

static void timer_Interrupt_Routine(void)
{
    BuggyIO_TickDebugPinToggle();
    Control_Tick();
    BuggyIO_TickDebugPinToggle();
}

int main(void)
{
    SYSTEM_Initialize();
    Control_Initialize();

    TMR0_OverflowCallbackRegister(timer_Interrupt_Routine);

    INTERRUPT_GlobalInterruptEnable();
    INTERRUPT_PeripheralInterruptEnable();

    while (1)
    {
        /* Control runs from timer ISR callback. */
    }
}
