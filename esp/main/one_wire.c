#include "one_wire.h"

static const char* TAG = "ONE_WIRE"; 

void one_wire_init(struct DeviceState* state) {
    /* config */

    onewire_bus_handle_t bus = NULL;
    onewire_bus_config_t bus_config = {
        .bus_gpio_num = ONEWIRE_BUS_GPIO,
        .flags = {
            .en_pull_up = 1, // internal pullup
        }
    };

    onewire_bus_rmt_config_t rmt_config = {
        .max_rx_bytes = 10, // 1byte ROM command + 8byte ROM number + 1byte device command
    };
    ESP_ERROR_CHECK(onewire_new_bus_rmt(&bus_config, &rmt_config, &bus));
    ESP_LOGI(TAG, "1-Wire bus installed on GPIO%d by RMT backend", ONEWIRE_BUS_GPIO);

    /* search for DS18B20 */

    onewire_device_iter_handle_t iter = NULL;
    onewire_device_t next_onewire_device;
    esp_err_t search_result = ESP_OK;

    // create 1-wire device iterator, which is used for device search
    ESP_ERROR_CHECK(onewire_new_device_iter(bus, &iter));
    ESP_LOGI(TAG, "Device iterator created, start searching...");
    do {
        search_result = onewire_device_iter_get_next(iter, &next_onewire_device);
        if (search_result == ESP_OK) { // found a new device, let's check if we can upgrade it to a DS18B20
            ds18b20_config_t ds_cfg = {};
            onewire_device_address_t address;
            // check if the device is a DS18B20, if so, return the ds18b20 handle
            if (ds18b20_new_device_from_enumeration(&next_onewire_device, &ds_cfg, &state->temperature_sensor) == ESP_OK) {
                // found the sensor, save address and break
                ds18b20_get_device_address(state->temperature_sensor, &address);
                ESP_LOGI(TAG, "Found a DS18B20, address: %016llX", address);
                break;
            } else {
                ESP_LOGI(TAG, "Found an unknown device, address: %016llX", next_onewire_device.address);
            }
        }
    } while (search_result != ESP_ERR_NOT_FOUND);
    ESP_ERROR_CHECK(onewire_del_device_iter(iter));
    ESP_LOGI(TAG, "Searching for DS18B20 done.");
}

float one_wire_get_reading(const ds18b20_device_handle_t* device_handle) {
    esp_err_t err = ds18b20_trigger_temperature_conversion(*device_handle);
    if (err != ESP_OK) {
        return -1;
    }

    vTaskDelay(pdMS_TO_TICKS(750));
    
    float temperature;
    err = ds18b20_get_temperature(*device_handle, &temperature);
    ESP_ERROR_CHECK(err);
    ESP_LOGI(TAG, "temperature read from DS18B20: %.2fC", temperature);
    return temperature;
}
