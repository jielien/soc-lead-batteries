#ifndef _H_MEASURE
#define _H_MEASURE

#include "inttypes.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "device_state.h"
#include "commands.h"
#include "mosfets_driver.h"

/* ===== Measurement task arguments ===== */

struct MeasConstArgs {
    uint32_t period_ms;
};
struct MeasSquareArgs {
    uint32_t period_ms;
};
struct MeasBuffArgs {
    uint32_t period_ms;
    struct DeviceState* state;
};

/* ===== Measurement curcuit mask ===== */

// returns bit mask corersponding to state described by load and battery_mode
// load and battery_mode may be null
uint16_t measure_get_mask_for(const char* load, const char* battery_mode);

/* ===== Measurement tasks ===== */

void measure_task_const(void* args);
void measure_task_square(void* args);
void measure_task_buffer(void* args);

/* ===== Buffer management ===== */

// adds new curcuit mask
// the added curcuit mask will be editted so that it aligns with previous state correctly
void measurement_buffer_add(struct DeviceState* state, const uint32_t ticks, uint16_t curcuit_mask, float cutoff_voltage);
void measurement_buffer_output(struct DeviceState* state);
void measurement_buffer_clear(struct DeviceState* state);

#endif