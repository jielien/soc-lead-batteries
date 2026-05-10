#ifndef _H_ONE_WIRE
#define _H_ONE_WIRE

#include "esp_log.h"
#include "driver/gpio.h"
#include "onewire_bus.h"
#include "ds18b20.h"

#include "device_state.h"

#define ONEWIRE_BUS_GPIO GPIO_NUM_23

void one_wire_init(struct DeviceState* state);
float one_wire_get_reading(const ds18b20_device_handle_t* device_handle);

#endif