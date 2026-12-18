// $PUMP=<signed rpm> controls E0 independently of XYZ motion and jogging.
#include <math.h>
#include "grbl/hal.h"
#include "grbl/state_machine.h"

#define PUMP_MAX_RPM 500.0f

static on_execute_realtime_ptr execute_realtime;
static on_reset_ptr reset;
static volatile float pending_rpm;

static bool can_run (sys_state_t state)
{
    return state == STATE_IDLE || state == STATE_CYCLE || state == STATE_JOG;
}

static bool set_rpm (spindle_ptrs_t *pump, float rpm)
{
    spindle_state_t command = { .on = rpm != 0.0f, .ccw = rpm < 0.0f };
    return spindle_set_state(pump, command, fabsf(rpm));
}

static status_code_t pump_command (sys_state_t state, char *args)
{
    uint_fast8_t pos = 0;
    float rpm;

    if(!args || !read_float(args, &pos, &rpm) || args[pos] != '\0')
        return Status_BadNumberFormat;
    if(!isfinite(rpm) || fabsf(rpm) > PUMP_MAX_RPM)
        return Status_GcodeValueOutOfRange;

    spindle_ptrs_t *pump = spindle_get(0);
    if(!pump || pump->type != SpindleType_Stepper || !pump->get_data)
        return Status_SettingDisabled;

    // Reject the old linear A profile. Always allow a stop.
    if(rpm != 0.0f) {
        if(!can_run(state))
            return Status_NotAllowedCriticalEvent;
        if(settings.stepper_spindle_flags.mask || settings.axis[A_AXIS].steps_per_mm != 3200.0f ||
           settings.axis[A_AXIS].max_rate != PUMP_MAX_RPM)
            return Status_SettingValueOutOfRange;
    }

    pending_rpm = 0.0f;
    if(rpm != 0.0f) {
        spindle_state_t current = pump->get_state(pump);

        // A direct reversal blocks the Stepper Spindle. Finish the ramp
        // asynchronously, keeping only the latest request during a stop.
        if(current.on && current.ccw != (rpm < 0.0f)) {
            if(!set_rpm(pump, 0.0f))
                return Status_NotAllowedCriticalEvent;
            pending_rpm = rpm;
            return Status_OK;
        }
        if(!current.on && pump->get_data(SpindleData_RPM)->rpm != 0.0f) {
            pending_rpm = rpm;
            return Status_OK;
        }
    }

    return set_rpm(pump, rpm) ? Status_OK : Status_NotAllowedCriticalEvent;
}

static void service_pump (sys_state_t state)
{
    execute_realtime(state);

    if(pending_rpm != 0.0f) {
        spindle_ptrs_t *pump = spindle_get(0);
        if(!can_run(state_get()) || !pump || pump->get_state(pump).on)
            pending_rpm = 0.0f;
        else if(pump->get_data(SpindleData_RPM)->rpm == 0.0f) {
            float rpm = pending_rpm;
            pending_rpm = 0.0f;
            set_rpm(pump, rpm);
        }
    }
}

static void cancel_pending (void)
{
    pending_rpm = 0.0f;
    if(reset)
        reset();
}

void my_plugin_init (void)
{
    static const sys_command_t commands[] = {
        {"PUMP", pump_command, {0}, { .str = "set E0 speed in rpm (-500 to 500, 0 stops)" }}
    };
    static sys_commands_t pump_commands = {
        .n_commands = sizeof(commands) / sizeof(commands[0]),
        .commands = commands
    };

    system_register_commands(&pump_commands);
    execute_realtime = grbl.on_execute_realtime;
    grbl.on_execute_realtime = service_pump;
    reset = grbl.on_reset;
    grbl.on_reset = cancel_pending;
}
