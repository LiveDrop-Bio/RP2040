// M101 P<signed rpm> controls the E0 pump independently of XYZ motion.
#include <math.h>
#include "grbl/hal.h"
#include "grbl/state_machine.h"

#define PUMP_MCODE UserMCode_Generic1
#define PUMP_MAX_RPM 500.0f

static user_mcode_ptrs_t previous;
static on_execute_realtime_ptr execute_realtime;
static on_reset_ptr reset;
static volatile float pending_rpm;

static user_mcode_type_t check (user_mcode_t code)
{
    if(code == PUMP_MCODE)
        return UserMCode_Normal;

    return previous.check ? previous.check(code) : UserMCode_Unsupported;
}

static bool can_run (sys_state_t state)
{
    return state == STATE_IDLE || state == STATE_CYCLE;
}

static status_code_t validate (parser_block_t *block)
{
    if(block->user_mcode != PUMP_MCODE)
        return previous.validate ? previous.validate(block) : Status_Unhandled;

    if(!block->words.p)
        return Status_GcodeValueWordMissing;

    float rpm = block->values.p;
    spindle_ptrs_t *pump = spindle_get(0);

    if(!isfinite(rpm) || fabsf(rpm) > PUMP_MAX_RPM)
        return Status_GcodeValueOutOfRange;
    if(!pump || pump->type != SpindleType_Stepper || !pump->get_data)
        return Status_SettingDisabled;

    // Reject the old linear A profile. Always allow a stop.
    if(rpm != 0.0f) {
        if(settings.stepper_spindle_flags.mask || settings.axis[A_AXIS].steps_per_mm != 3200.0f ||
           settings.axis[A_AXIS].max_rate != PUMP_MAX_RPM)
            return Status_SettingValueOutOfRange;
        if(!can_run(state_get()) && state_get() != STATE_CHECK_MODE)
            return Status_NotAllowedCriticalEvent;
    }

    block->words.p = Off;
    block->user_mcode_sync = false;
    return Status_OK;
}

static void set_rpm (spindle_ptrs_t *pump, float rpm)
{
    spindle_state_t command = { .on = rpm != 0.0f, .ccw = rpm < 0.0f };
    spindle_set_state(pump, command, fabsf(rpm));
}

static void execute (sys_state_t state, parser_block_t *block)
{
    if(block->user_mcode != PUMP_MCODE) {
        if(previous.execute)
            previous.execute(state, block);
        return;
    }

    spindle_ptrs_t *pump = spindle_get(0);
    float rpm = block->values.p;
    spindle_state_t current = pump->get_state(pump);
    pending_rpm = 0.0f;

    // The Stepper Spindle blocks on a direct reversal. Stop first, then
    // service the latest request once the software ramp reaches zero.
    if(rpm == 0.0f)
        set_rpm(pump, 0.0f);
    else if(can_run(state)) {
        if(current.on && current.ccw != (rpm < 0.0f)) {
            set_rpm(pump, 0.0f);
            pending_rpm = rpm;
        } else if(!current.on && pump->get_data(SpindleData_RPM)->rpm != 0.0f)
            pending_rpm = rpm;
        else
            set_rpm(pump, rpm);
    }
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
    previous = grbl.user_mcode;
    grbl.user_mcode.check = check;
    grbl.user_mcode.validate = validate;
    grbl.user_mcode.execute = execute;
    execute_realtime = grbl.on_execute_realtime;
    grbl.on_execute_realtime = service_pump;
    reset = grbl.on_reset;
    grbl.on_reset = cancel_pending;
}
