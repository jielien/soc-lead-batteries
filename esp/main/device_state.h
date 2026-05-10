#ifndef _H_DEVICE_STATE
#define _H_DEVICE_STATE

#include "sys/time.h"
#include "esp_wifi.h"
#include "time.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "ds18b20.h"

#define CURCUIT_STATES_BUFFER_SIZE 64

/* ==== State machines ==== */

enum MQTT_SM {
	MQTT_SM_DISCONNECTED,	// (-> CONNECTED)   - non-funcioning
	MQTT_SM_CONNECTED,		// (-> SENT_ALIAS)  - just after connection

	MQTT_SM_SENT_ALIAS,		// (-> SUBBED_CMDS) - visible in GUI, without any functionality
	MQTT_SM_SUBBED_CMDS,	// (-> IDLE)		- user can control device using commands topic

	MQTT_SM_IDLE
};

/* ==== Measurement curcuit state ==== */

struct CurcuitState {
	uint32_t timestamp;
	uint16_t state_mask; // see in measure.h
	float cutoff_voltage; // cutoff voltage [V] (0.0 = no cutoff)
};

/* ==== GLOBAL DEVICE STATE ==== */

struct DeviceState {
	char device_alias[64];
	uint8_t mac[6];

	// WiFi
	bool is_wifi_connected;
	esp_ip4_addr_t ip;

	// MQTT
	bool is_mqtt_connected;
	esp_mqtt_client_handle_t mqtt_client;
	enum MQTT_SM mqtt_state;
	int mqtt_msg_id; // msg_id that is often referenced in state machine transitions (eg. confirming subscriptions)

	// I2C
	i2c_master_bus_handle_t i2c_master;
	i2c_master_dev_handle_t i2c_ina;

	// One-Wire
	ds18b20_device_handle_t temperature_sensor;

	// tasks
	TaskHandle_t measure_task;
	TaskHandle_t sense_task;

	// measurement curcuit states buffer
	struct CurcuitState curcuit_states_buffer[CURCUIT_STATES_BUFFER_SIZE];
	unsigned int next_curcuit_state; // points to next empty buffer slot
};

#endif