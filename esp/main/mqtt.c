#include "mqtt.h"

static const char* TAG = "MQTT";

static int _devices_topic_for(char* out_topic, size_t topic_len, const char* fmt, const struct DeviceState* state) {
    return snprintf(out_topic, topic_len, fmt, state->device_alias, MAC2STR(state->mac));
}

static int _measurement_topic_for(char* out_topic, size_t topic_len, const char* measurement_name) {
    return snprintf(out_topic, topic_len, MQTT_TOPIC_MEASUREMENTS_FMT, measurement_name);
}

void log_error_if_nonzero(const char *message, int error_code)
{
    if (error_code != 0) {
        ESP_LOGE(TAG, "Last error %s: 0x%x", message, error_code);
    }
}

void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32 "", base, event_id);
    esp_mqtt_event_handle_t event = event_data;

    struct DeviceState* state = (struct DeviceState*)handler_args;
    state->mqtt_client = event->client;
    state->is_mqtt_connected = true;

    int msg_id;
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        state->mqtt_state = MQTT_SM_CONNECTED;
        
        // submit alias to become visible in GUI
        state->mqtt_msg_id = mqtt_publish_device_info(state);
        
        /*
        msg_id = esp_mqtt_client_subscribe(client, "/topic/qos1", 1);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_unsubscribe(client, "/topic/qos1");
        ESP_LOGI(TAG, "sent unsubscribe successful, msg_id=%d", msg_id);
        */
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        if (state->mqtt_state == MQTT_SM_SENT_ALIAS) {
            if (state->mqtt_msg_id == event->msg_id) {
                // successfuly subbed to commands topic
                ESP_LOGI(TAG, "Subbed to CMDS!");
                state->mqtt_state = MQTT_SM_IDLE;
            }
        }
        //msg_id = esp_mqtt_client_publish(state->mqtt_client, "/topic/qos0", "data", 0, 0, 0);
        //ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
        break;
    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
        break;
    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        if(state->mqtt_state == MQTT_SM_CONNECTED) {
            // waiting for alias published ack
            if (state->mqtt_msg_id == event->msg_id) {
                ESP_LOGI(TAG, "Sent alias!");
                state->mqtt_state = MQTT_SM_SENT_ALIAS;

                // user can send commands to ESP through MQTT_TOPIC_COMMANDS topic
                state->mqtt_msg_id = mqtt_subscribe_to_commands(state);
            }
        }
        break;
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "MQTT_EVENT_DATA");
        printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
        printf("DATA=%.*s\r\n", event->data_len, event->data);

        /* build expected command topic for this device */
        char cmd_topic[128];
        int cmd_len = _devices_topic_for(cmd_topic, sizeof(cmd_topic), MQTT_TOPIC_COMMANDS_FMT, state);
        if (cmd_len > 0 && (size_t)cmd_len == event->topic_len && strncmp(event->topic, cmd_topic, event->topic_len) == 0) {
            // interpret commands from cmd topic
            command_interpret(event->data, event->data_len, state);
        }
        break;
    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            log_error_if_nonzero("reported from esp-tls", event->error_handle->esp_tls_last_esp_err);
            log_error_if_nonzero("reported from tls stack", event->error_handle->esp_tls_stack_err);
            log_error_if_nonzero("captured as transport's socket errno",  event->error_handle->esp_transport_sock_errno);
            ESP_LOGI(TAG, "Last errno string (%s)", strerror(event->error_handle->esp_transport_sock_errno));

        }
        break;
    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;
    }
}

void mqtt_init(struct DeviceState* state)
{
    esp_mqtt_client_config_t mqtt_cfg = {
    .broker.address.uri = "mqtt://10.188.100.199:1883",
    };

    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, state);
    esp_mqtt_client_start(client);
}

/* ==== MQTT publish procedures ==== */

int mqtt_publish_device_info(const struct DeviceState* state) {
    char topic[128];
    char mac_msg[20];

    _devices_topic_for(&topic[0], sizeof(topic), MQTT_TOPIC_ALIAS_FMT, state); // alias topic
    int msg_id = esp_mqtt_client_publish(state->mqtt_client, topic, state->device_alias, 0, 1, 0); // send alias message
    ESP_LOGI("SEND_INFO", "topic=%s payload=%s msg_id=%d", topic, state->device_alias, msg_id);

    snprintf(mac_msg, sizeof(mac_msg), MACSTR, MAC2STR(state->mac)); // mac msg
    _devices_topic_for(&topic[0], sizeof(topic), MQTT_TOPIC_MAC_FMT, state); // mac topic
    msg_id = esp_mqtt_client_publish(state->mqtt_client, topic, mac_msg, 0, 1, 0); // send mac message
    ESP_LOGI("SEND_INFO", "topic=%s payload=%s msg_id=%d", topic, mac_msg, msg_id);

    return msg_id;
}

int mqtt_publish_measurement_int(esp_mqtt_client_handle_t client, const char* measurement_name, int measurement_value) {
    char topic[128];
    char msg[20];

    sprintf(&msg[0], "%d", measurement_value); // measurement message
    _measurement_topic_for(&topic[0], sizeof(topic), measurement_name); // measurement topic
    int msg_id = esp_mqtt_client_publish(client, topic, msg, 0, 1, 0); // send measurement message
    ESP_LOGI("SEND_MEASUREMENT", "topic=%s payload=%s msg_id=%d", topic, msg, msg_id);

    return msg_id;
}

int mqtt_publish_measurement_float(esp_mqtt_client_handle_t client, const char* measurement_name, float measurement_value) {
    char topic[128];
    char msg[20];

    sprintf(&msg[0], "%f", measurement_value); // measurement message
    _measurement_topic_for(&topic[0], sizeof(topic), measurement_name); // measurement topic
    int msg_id = esp_mqtt_client_publish(client, topic, msg, 0, 1, 0); // send measurement message
    ESP_LOGI("SEND_MEASUREMENT", "topic=%s payload=%s msg_id=%d", topic, msg, msg_id);

    return msg_id;
}

int mqtt_publish_error(struct DeviceState* state, uint err_code) {
    switch (err_code) {
        case ERROR_INVALID_COMMAND:
            return mqtt_publish_response(state, "ERR: invalid command");
            break;
        case ERROR_BAD_SYNTAX:
            return mqtt_publish_response(state, "ERR: bad syntax");
            break;
        case ERROR_INA226_NOT_RESPONDING:
            return mqtt_publish_response(state, "ERR: ina226 not responding");
            break;
        case ERROR_MEASUREMENT_TASK_ALREADY_EXISTS:
            return mqtt_publish_response(state, "ERR: meas task already exists");
            break;
        case ERROR_CURCUIT_STATES_BUFFER_FULL:
            return mqtt_publish_response(state, "ERR: curcuit states buffer full");
            break;
        case ERROR_SENSE_TASK_ALREADY_EXISTS:
            return mqtt_publish_response(state, "ERR: sense task already exists");
            break;
        default:
            ESP_LOGE(TAG, "Invalid error code: %x", err_code);
            return -1;
    }
}

int mqtt_publish_response(struct DeviceState* state, const char* response) {
    char topic[128];

    _devices_topic_for(&topic[0], sizeof(topic), MQTT_TOPIC_RESPONSE_FMT, state); // response topic
    int msg_id = esp_mqtt_client_publish(state->mqtt_client, topic, response, 0, 1, 0); // send response message
    ESP_LOGI("SEND_RESPONSE", "topic=%s payload=%s msg_id=%d", topic, response, msg_id);

    return msg_id;
}

/* ==== MQTT subscribe procedures ==== */

int mqtt_subscribe_to_commands(const struct DeviceState* state) {
    char topic[128];
    _devices_topic_for(&topic[0], sizeof(topic), MQTT_TOPIC_COMMANDS_FMT, state);
    int msg_id = esp_mqtt_client_subscribe(state->mqtt_client, topic, 0);
    ESP_LOGI("SUBSCRIBE_CMDS", "topic=%s msg_id=%d", topic, msg_id);
    return msg_id;
}
