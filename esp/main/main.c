#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "nvs_flash.h"

#include "utils.h"
#include "device_state.h"
#include "wifi.h"
#include "mqtt.h"
#include "i2c.h"
#include "one_wire.h"
#include "mosfets_driver.h"

static struct DeviceState state;

void app_main(void)
{
    /* ==== ESP init ==== */
    const char* TAG = "MAIN";

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    if (CONFIG_LOG_MAXIMUM_LEVEL > CONFIG_LOG_DEFAULT_LEVEL) {
        esp_log_level_set("wifi", CONFIG_LOG_MAXIMUM_LEVEL);
    }
    
    /* ==== State init ==== */
    ESP_LOGI(TAG, "DeviceState init");

    // Initialize state defaults
    strncpy(state.device_alias, "esp_device", sizeof(state.device_alias) - 1);
    state.is_wifi_connected = false;
    state.is_mqtt_connected = false;
    state.mqtt_state = MQTT_SM_DISCONNECTED;

    state.sense_task = NULL;
    state.measure_task = NULL;

    state.next_curcuit_state = 0;

    esp_efuse_mac_get_default(&state.mac[0]);
    ESP_LOGI(TAG, "Device alias set to: '%s'", state.device_alias);

    // LED
    led_init();

    // MOSFETS
    mosfets_init();

    // Wifi
    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");
    wifi_init_sta(&state); 
    if (!state.is_wifi_connected) {
        ESP_LOGE(TAG, "Could not establish WiFi connection. Aborting...");
        abort();
    }
    ESP_LOGI(TAG, "WiFi onnection established!");

    // MQTT
    ESP_LOGI(TAG, "Establishing MQTT connection...");
    mqtt_init(&state);
    if (!wait_until(&state.is_mqtt_connected, 100, 50)) {
        ESP_LOGE(TAG, "Could not establish MQTT connection. Aborting...");
        abort();
    }
    ESP_LOGI(TAG, "MQTT connection established!");

    // wait for MQTT setup
    while (true) {
        if (state.mqtt_state == MQTT_SM_IDLE) {
            ESP_LOGI(TAG, "MQTT idling...");
            break;
        }
        vTaskDelay(100);
    }

    // i2c
    i2c_init(&state);
    i2c_ina_config(&state);

    // one wire (temp sensor)
    one_wire_init(&state);

    
    // state struct needs app_main to stay alive
    while (true) {
        vTaskDelay(1000);
        // test temperature sensor
        //float temperature = one_wire_get_reading(&state.temperature_sensor);
        //mqtt_publish_measurement_float(state.mqtt_client, "temperature", temperature);
    }
}