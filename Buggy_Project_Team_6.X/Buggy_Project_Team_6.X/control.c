#include "control.h"

#include "buggy_io.h"

/* ===================== User-tunable configuration ===================== */
#define CONTROL_MODE_SELECTION        CONTROL_MODE_PI

#define SENSOR_LEFT_OFFSET            (0.0f)
#define SENSOR_RIGHT_OFFSET           (0.0f)
#define SENSOR_LEFT_GAIN              (1.0f)
#define SENSOR_RIGHT_GAIN             (1.0f)

#define SENSOR_FILTER_ENABLE          (1U)
#define SENSOR_FILTER_ALPHA           (0.30f) /* 0..1, larger is less smoothing */

#define PID_KP_DEFAULT                (1.30f)
#define PID_KI_DEFAULT                (0.20f)
#define PID_KD_DEFAULT                (0.02f)

#define CONTROL_OUTPUT_MIN            (-1.0f)
#define CONTROL_OUTPUT_MAX            (1.0f)

#define FAILSAFE_SENSOR_LOW_NORM      (0.04f)
#define FAILSAFE_CONSECUTIVE_TICKS    (8U)
#define FAILSAFE_MOTOR_DUTY           (0U)

#define MOTOR_BASE_DUTY               (220U)
#define MOTOR_DIFF_GAIN               (140.0f)
#define MOTOR_MIN_DUTY_WHEN_ENABLED   (140U)

#define SENSOR_INVALID_ADC_MAX        (1023U)

#define BUGGY_ENABLE_UART_DEBUG       (0U)
/* If UART debug is desired, enable EUSART in MCC and add print API calls here. */
/* ===================================================================== */

static pid_controller_t g_pid;
static control_telemetry_t g_telem;
static uint16_t g_lowSignalCounter;

static inline float clamp_f(float x, float lo, float hi)
{
    if (x < lo)
    {
        return lo;
    }
    if (x > hi)
    {
        return hi;
    }
    return x;
}

static inline uint16_t clamp_u16(uint16_t x, uint16_t lo, uint16_t hi)
{
    if (x < lo)
    {
        return lo;
    }
    if (x > hi)
    {
        return hi;
    }
    return x;
}

float Control_ADCToVolts(uint16_t adc)
{
    return ((float)adc * BUGGY_ADC_VREF_VOLTS) / (float)BUGGY_ADC_MAX_COUNT;
}

float Control_ADCToNormalized(uint16_t adc)
{
    return ((float)adc) / (float)BUGGY_ADC_MAX_COUNT;
}

static float low_pass_iir(float input, float previous)
{
#if SENSOR_FILTER_ENABLE
    return (SENSOR_FILTER_ALPHA * input) + ((1.0f - SENSOR_FILTER_ALPHA) * previous);
#else
    (void)previous;
    return input;
#endif
}

static float controller_update(pid_controller_t *pid, float error)
{
    float p_term = pid->kp * error;
    float d_term = pid->kd * (error - pid->prev_error) / pid->dt_s;

    float i_candidate = pid->integrator + (pid->ki * error * pid->dt_s);
    i_candidate = clamp_f(i_candidate, pid->integrator_min, pid->integrator_max);

    float u_unsat;
#if (CONTROL_MODE_SELECTION == CONTROL_MODE_P)
    u_unsat = p_term;
#elif (CONTROL_MODE_SELECTION == CONTROL_MODE_PI)
    u_unsat = p_term + i_candidate;
#else
    u_unsat = p_term + i_candidate + d_term;
#endif

    float u_sat = clamp_f(u_unsat, pid->output_min, pid->output_max);

    /* Anti-windup: commit integrator only when saturation is not pushing further out. */
    if (((u_unsat > pid->output_max) && (error < 0.0f)) ||
        ((u_unsat < pid->output_min) && (error > 0.0f)) ||
        ((u_unsat >= pid->output_min) && (u_unsat <= pid->output_max)))
    {
        pid->integrator = i_candidate;
    }

    pid->prev_error = error;
    return u_sat;
}

static bool sensor_values_invalid(uint16_t left, uint16_t right)
{
    if ((left > SENSOR_INVALID_ADC_MAX) || (right > SENSOR_INVALID_ADC_MAX))
    {
        return true;
    }
    return false;
}

void Control_Initialize(void)
{
    g_pid.kp = PID_KP_DEFAULT;
    g_pid.ki = PID_KI_DEFAULT;
    g_pid.kd = PID_KD_DEFAULT;
    g_pid.dt_s = BUGGY_CONTROL_DT_S;
    g_pid.integrator = 0.0f;
    g_pid.prev_error = 0.0f;
    g_pid.integrator_min = -0.6f;
    g_pid.integrator_max = 0.6f;
    g_pid.output_min = CONTROL_OUTPUT_MIN;
    g_pid.output_max = CONTROL_OUTPUT_MAX;

    g_lowSignalCounter = 0U;

    g_telem.raw_left = 0U;
    g_telem.raw_right = 0U;
    g_telem.left_norm = 0.0f;
    g_telem.right_norm = 0.0f;
    g_telem.left_v = 0.0f;
    g_telem.right_v = 0.0f;
    g_telem.error = 0.0f;
    g_telem.control_u = 0.0f;
    g_telem.servo_duty = BUGGY_SERVO_DUTY_CENTER;
    g_telem.motor_duty = 0U;
    g_telem.failsafe_active = false;

    BuggyIO_InitializeOutputsSafe();
}

void Control_Tick(void)
{
    uint16_t left_raw = BuggyIO_ReadLeftSensorRaw();
    uint16_t right_raw = BuggyIO_ReadRightSensorRaw();

    if (sensor_values_invalid(left_raw, right_raw))
    {
        g_telem.failsafe_active = true;
        g_telem.servo_duty = BUGGY_SERVO_DUTY_CENTER;
        g_telem.motor_duty = 0U;
        BuggyIO_SetServoDuty(g_telem.servo_duty);
        BuggyIO_SetMotorDuty(g_telem.motor_duty);
        return;
    }

    g_telem.raw_left = left_raw;
    g_telem.raw_right = right_raw;

    float left_norm = (Control_ADCToNormalized(left_raw) + SENSOR_LEFT_OFFSET) * SENSOR_LEFT_GAIN;
    float right_norm = (Control_ADCToNormalized(right_raw) + SENSOR_RIGHT_OFFSET) * SENSOR_RIGHT_GAIN;

    left_norm = clamp_f(left_norm, 0.0f, 1.0f);
    right_norm = clamp_f(right_norm, 0.0f, 1.0f);

    g_telem.left_norm = low_pass_iir(left_norm, g_telem.left_norm);
    g_telem.right_norm = low_pass_iir(right_norm, g_telem.right_norm);

    g_telem.left_v = g_telem.left_norm * BUGGY_ADC_VREF_VOLTS;
    g_telem.right_v = g_telem.right_norm * BUGGY_ADC_VREF_VOLTS;

    /* Error sign convention: error = Left - Right, positive steers to left sensor side. */
    g_telem.error = g_telem.left_norm - g_telem.right_norm;

    if ((g_telem.left_norm < FAILSAFE_SENSOR_LOW_NORM) &&
        (g_telem.right_norm < FAILSAFE_SENSOR_LOW_NORM))
    {
        if (g_lowSignalCounter < 0xFFFFU)
        {
            g_lowSignalCounter++;
        }
    }
    else
    {
        g_lowSignalCounter = 0U;
    }

    if (g_lowSignalCounter >= FAILSAFE_CONSECUTIVE_TICKS)
    {
        g_telem.failsafe_active = true;
        g_telem.control_u = 0.0f;
        g_telem.servo_duty = BUGGY_SERVO_DUTY_CENTER;
        g_telem.motor_duty = FAILSAFE_MOTOR_DUTY;
        BuggyIO_SetServoDuty(g_telem.servo_duty);
        BuggyIO_SetMotorDuty(g_telem.motor_duty);
        return;
    }

    g_telem.failsafe_active = false;
    g_telem.control_u = controller_update(&g_pid, g_telem.error);

    {
        float servo_span = (float)(BUGGY_SERVO_DUTY_MAX - BUGGY_SERVO_DUTY_CENTER);
        int32_t servo_cmd = (int32_t)((float)BUGGY_SERVO_DUTY_CENTER + (g_telem.control_u * servo_span));
        if (servo_cmd < 0)
        {
            servo_cmd = 0;
        }
        g_telem.servo_duty = clamp_u16((uint16_t)servo_cmd, BUGGY_SERVO_DUTY_MIN, BUGGY_SERVO_DUTY_MAX);
    }

    {
        float reduce = (g_telem.error >= 0.0f) ? g_telem.error : -g_telem.error;
        int32_t motor_cmd = (int32_t)MOTOR_BASE_DUTY - (int32_t)(MOTOR_DIFF_GAIN * reduce);

        if (motor_cmd <= 0)
        {
            g_telem.motor_duty = 0U;
        }
        else
        {
            uint16_t duty = (uint16_t)motor_cmd;
            duty = clamp_u16(duty, 0U, BUGGY_MOTOR_DUTY_SAFE_MAX);
            if (duty > 0U)
            {
                duty = clamp_u16(duty, MOTOR_MIN_DUTY_WHEN_ENABLED, BUGGY_MOTOR_DUTY_SAFE_MAX);
            }
            g_telem.motor_duty = duty;
        }
    }

    BuggyIO_SetServoDuty(g_telem.servo_duty);
    BuggyIO_SetMotorDuty(g_telem.motor_duty);

#if BUGGY_ENABLE_UART_DEBUG
    /* Optional: print left/right/error/u/servo/motor every N ticks once EUSART is configured. */
#endif
}

const control_telemetry_t* Control_GetTelemetry(void)
{
    return &g_telem;
}
