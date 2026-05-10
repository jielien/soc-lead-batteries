#ifndef _H_MQTT
#define _H_MQTT

#include <string.h>
#include "esp_mac.h"
#include "esp_log.h"
#include "mqtt_client.h"

#include "error.h"
#include "device_state.h"
#include "commands.h"

/* ==== MQTT topic format strings ==== */
#define MQTT_TOPIC_DEVICES_BASE_FMT           "devices/%s-" MACSTR "/"
#define MQTT_TOPIC_MEASUREMENTS_FMT           "measurements/%s"

// topics to publish to
// eg.  _devices_topic_for(&topic[0], sizeof(topic), MQTT_TOPIC_ALIAS_FMT, state);
#define MQTT_TOPIC_ALIAS_FMT    MQTT_TOPIC_DEVICES_BASE_FMT "alias"     // "devices/<alias>/alias"
#define MQTT_TOPIC_MAC_FMT      MQTT_TOPIC_DEVICES_BASE_FMT "mac"       // "devices/<alias>/mac"
#define MQTT_TOPIC_RESPONSE_FMT     MQTT_TOPIC_DEVICES_BASE_FMT "response"  // "devices/<alias>/response"

// topics to subscribe to
#define MQTT_TOPIC_COMMANDS_FMT MQTT_TOPIC_DEVICES_BASE_FMT "cmd"       // "devices/<alias>/cmd"

void mqtt_init(struct DeviceState* state);

/**
 * MQTT comm functions
 * return msg_id of sent PUBLISH/SUBSCRIBE message or <0 for error
 */

int mqtt_publish_device_info(const struct DeviceState* state);
int mqtt_publish_measurement_int(esp_mqtt_client_handle_t client, const char* measurement_name, int measurement_value);
int mqtt_publish_measurement_float(esp_mqtt_client_handle_t client, const char* measurement_name, float measurement_value);
int mqtt_publish_error(struct DeviceState* state, uint err_code);
int mqtt_publish_response(struct DeviceState* state, const char* response);
int mqtt_subscribe_to_commands(const struct DeviceState* state);

#endif