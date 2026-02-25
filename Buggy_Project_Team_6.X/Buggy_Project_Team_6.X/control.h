#ifndef CONTROL_H
#define CONTROL_H

#include <stdint.h>
#include <stdbool.h>

typedef enum
{
    CONTROL_MODE_P = 0,
    CONTROL_MODE_PI,
    CONTROL_MODE_PID
} control_mode_t;

typedef struct
{
    float kp;
    float ki;
    float kd;
    float dt_s;
    float integrator;
    float prev_error;
    float integrator_min;
    float integrator_max;
    float output_min;
    float output_max;
} pid_controller_t;

typedef struct
{
    uint16_t raw_left;
    uint16_t raw_right;
    float left_norm;
    float right_norm;
    float left_v;
    float right_v;
    float error;
    float control_u;
    uint16_t servo_duty;
    uint16_t motor_duty;
    bool failsafe_active;
} control_telemetry_t;

void Control_Initialize(void);
void Control_Tick(void);
const control_telemetry_t* Control_GetTelemetry(void);

float Control_ADCToVolts(uint16_t adc);
float Control_ADCToNormalized(uint16_t adc);

#endif
