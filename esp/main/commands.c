#include "commands.h"
#include "mosfets_driver.h"
#include "one_wire.h"
static const char* TAG = "COMMANDS";

static inline bool is_valid_load(const char load_id[16]) {
    return true;
}
static inline bool is_valid_battery_mode(const char battery_mode[16]) {
    return true;
}



static inline bool cmd_begins_with(const char* cmd, const int cmd_len, const char* pfx) {
    size_t pfx_len = strlen(pfx);
    if ((size_t)cmd_len < pfx_len) return false;
    if (strncmp(cmd, pfx, pfx_len) != 0) return false;
    return (size_t)cmd_len == pfx_len || cmd[pfx_len] == ' ';
}

void command_interpret(const char* cmd, const int cmd_len, struct DeviceState* state) {
    // args need to be persistent to be read in tasks
    // args are freed when: a) command doesnt accept args, here in interpreter b) command task is finished, inside the task c) invalid command, here in interpreter
    struct CmdArgs* args = malloc(sizeof(struct CmdArgs));
    assert(args != NULL);
    args->cmd = cmd;
    args->cmd[cmd_len] = '\0';
    args->cmd_len = cmd_len;
    args->state = state;

    if (cmd_begins_with(cmd, cmd_len, COMMAND_LED)) {
        command_toggle_led();
        mqtt_publish_response(state, "led toggled");
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_ABORT)) {
        mqtt_publish_response(state, "aborting");
        command_abort();
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_RESTART)) {
        mqtt_publish_response(state, "restarting");
        command_restart();
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_INA)) {
        command_ina(state, args);
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_TEMP)) {
        command_temp(state);
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_MASK)) {
        command_mask(state, args);
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_MEASURE_PFX)) {
        xTaskCreate(command_measure_task, "cmd_meas", 4096, (void*)args, 1, NULL);
        return; // do not free args
    } else if (cmd_begins_with(cmd, cmd_len, COMMAND_SENSE_PFX)) {
        mqtt_publish_response(state, "starting sense task");
        xTaskCreate(command_sense_task, "cmd_sense", 2048, (void*)args, 1, NULL);
        return; // do not free args
    } else {
        ESP_LOGE(TAG, "Invalid command: \'%*.s\'", cmd_len, cmd);
        mqtt_publish_error(state, ERROR_INVALID_COMMAND);
    }
    free(args);
}

void command_toggle_led() {
    led_toggle();
}
void command_abort() {
    abort();
}
void command_restart() {
    esp_restart();
}

// ina id
// ina vbus
// ina amp
void command_ina(struct DeviceState* state, struct CmdArgs* args) {
    if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_INA " " COMMAND_INA_ID)) {
        uint16_t ina_id = 0;
        i2c_read(state, I2C_REG_ID, &ina_id);
        char resp[32];
        sprintf(resp, "INA226 ID: 0x%X", ina_id);
        mqtt_publish_response(state, resp);
    } else if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_INA " " COMMAND_INA_VBUS)) {
        uint16_t readout = 0;
        i2c_read(state, I2C_REG_VBUS, &readout);
        float vbus = readout*0.00125;
        mqtt_publish_measurement_float(state->mqtt_client, "vbus", vbus);
    } else if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_INA " " COMMAND_INA_AMP)) {
        uint16_t readout = 0;
        i2c_read(state, I2C_REG_AMP, &readout);
        float amp = ((int16_t)readout) * 0.00015258; // (uint -> int) * (amp/bit)
        mqtt_publish_measurement_float(state->mqtt_client, "amp", amp);
    }
}

void command_temp(struct DeviceState* state) {
    float temperature = one_wire_get_reading(&state->temperature_sensor);
    if (temperature != -1) {
        mqtt_publish_measurement_float(state->mqtt_client, "temp", temperature);
    } else {
        mqtt_publish_error(state, ERROR_BAD_SYNTAX);
    }
}

// mask L2
// mask disc
void command_mask(struct DeviceState* state, struct CmdArgs* args) {
    char cfg[16] = {0};
    if (sscanf(args->cmd, COMMAND_MASK_FMT, cfg) != 1) {
        ESP_LOGE(TAG, "Bad mask syntax: %.*s", args->cmd_len, args->cmd);
        mqtt_publish_error(state, ERROR_BAD_SYNTAX);
        return;
    }

    uint16_t mask = 0;
    bool is_load = false;

    // load identifier
    if (strcmp(cfg, COMMAND_LOAD_INF) == 0 || 
        strcmp(cfg, COMMAND_LOAD_1) == 0 || 
        strcmp(cfg, COMMAND_LOAD_2) == 0 || 
        strcmp(cfg, COMMAND_LOAD_3) == 0 || 
        strcmp(cfg, COMMAND_LOAD_4) == 0 || 
        strcmp(cfg, COMMAND_LOAD_5) == 0 || 
        strcmp(cfg, COMMAND_LOAD_6) == 0 || 
        strcmp(cfg, COMMAND_LOAD_7) == 0) {
        mask = measure_get_mask_for(cfg, NULL);
        is_load = true;
    }
    // battery mode
    else if (strcmp(cfg, COMMAND_BATTERY_DISCHARGE) == 0 || 
             strcmp(cfg, COMMAND_BATTERY_CHARGE) == 0 || 
             strcmp(cfg, COMMAND_BATTERY_DISCONNECT) == 0) {
        mask = measure_get_mask_for(NULL, cfg);
    }
    
    else {
        ESP_LOGE(TAG, "Unknown mask identifier: '%s'", cfg);
        mqtt_publish_error(state, ERROR_BAD_SYNTAX);
        return;
    }

    apply_mask(mask);
    
    char resp[64];
    if (is_load) {
        sprintf(resp, "Applied load mask: %s (0x%04X)", cfg, mask);
    } else {
        sprintf(resp, "Applied battery mode mask: %s (0x%04X)", cfg, mask);
    }
    mqtt_publish_response(state, resp);
    ESP_LOGI(TAG, "Applied mask: 0x%04X for '%s'", mask, cfg);
}

// meas 100 const 110R
// meas 250 const 2R67
// meas 100 square 4R 900 600
// meas 400 mqtt
// meas stop
// meas buffadd load 1200 L7 11.5
// meas buffadd bttr 0 dchrg
// meas buffclear
// meas 1000 buff
void command_measure_task(void* void_args) {
    struct CmdArgs* args = (struct CmdArgs*)void_args;
    if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_MEASURE_PFX " " COMMAND_STOP)) {
        if (args->state->measure_task != NULL) {
            vTaskDelete(args->state->measure_task);
            args->state->measure_task = NULL;
        }
        free(args);vTaskDelete(NULL);
    }

    // ===== Buffer branch =====
    // output buffer, clear buffer, add to buffer

    if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_MEASURE_PFX " " COMMAND_MEASURE_BUFF)) {
        measurement_buffer_output(args->state);
        free(args);vTaskDelete(NULL);
    } else if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_MEASURE_PFX " " COMMAND_MEASURE_BUFFCLEAR)) {
        measurement_buffer_clear(args->state);
        free(args);vTaskDelete(NULL);
    } else if (cmd_begins_with(args->cmd, args->cmd_len, COMMAND_MEASURE_PFX " " COMMAND_MEASURE_BUFFADD)) {
        char circuit_cfg[65] = {0};
        if (sscanf(args->cmd, COMMAND_MEASURE_CURCUIT_FMT, circuit_cfg) != 1) {
            ESP_LOGE(TAG, "Bad buffadd syntax: %.*s", args->cmd_len, args->cmd);
            mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
            free(args);vTaskDelete(NULL);
        }
        int circuit_cfg_len = strlen(circuit_cfg);
 
        if (cmd_begins_with(circuit_cfg, circuit_cfg_len, COMMAND_MEASURE_LOAD_PFX)) {
            uint32_t ticks;
            float cutoff_voltage;
            char load_id[16] = {0};
            if (sscanf(circuit_cfg, COMMAND_MEASURE_LOAD_FMT, &ticks, load_id, &cutoff_voltage) != 3) {
                ESP_LOGE(TAG, "Bad buffadd load syntax: %.*s", args->cmd_len, args->cmd);
                mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
                free(args);vTaskDelete(NULL);
            }
            if (!is_valid_load(load_id)) {
                ESP_LOGE(TAG, "Unknown load identifier: '%s'", load_id);
                mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
                free(args);vTaskDelete(NULL);
            }
            measurement_buffer_add(args->state, ticks, measure_get_mask_for(load_id, NULL), cutoff_voltage);
 
        } else if (cmd_begins_with(circuit_cfg, circuit_cfg_len, COMMAND_MEASURE_BATTERY_MODE_PFX)) {
            uint32_t ticks;
            char battery_mode[16] = {0};
            if (sscanf(circuit_cfg, COMMAND_MEASURE_BATTERY_MODE_FMT, &ticks, battery_mode) != 2) {
                ESP_LOGE(TAG, "Bad buffadd bttr syntax: %.*s", args->cmd_len, args->cmd);
                mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
                free(args);vTaskDelete(NULL);
            }
            if (!is_valid_battery_mode(battery_mode)) {
                ESP_LOGE(TAG, "Unknown battery mode: '%s'", battery_mode);
                mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
                free(args);vTaskDelete(NULL);
            }
            measurement_buffer_add(args->state, ticks, measure_get_mask_for(NULL, battery_mode), 0.0f);
 
        } else {
            ESP_LOGE(TAG, "Unknown buffadd subcommand: '%s'", circuit_cfg);
            mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
        }
        free(args);vTaskDelete(NULL);
    }
    
    // ===== Measure task branch =====

    uint32_t period_ms;
    char load_cfg[65] = {0};
    if (sscanf(args->cmd, COMMAND_MEASURE_TASK_FMT, &period_ms, load_cfg) != 2) {
        ESP_LOGE(TAG, "Bad meas syntax: %.*s", args->cmd_len, args->cmd);
        mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
        free(args);vTaskDelete(NULL);
    }
    int load_cfg_len = strlen(load_cfg);
    

    if (args->state->measure_task != NULL) {
        ESP_LOGE(TAG, "Measurement task already exists. Stop it with 'meas stop' first.");
        mqtt_publish_error(args->state, ERROR_MEASUREMENT_TASK_ALREADY_EXISTS);
        free(args);vTaskDelete(NULL);
    }

    if (cmd_begins_with(load_cfg, load_cfg_len, COMMAND_MEASURE_CONST_PFX)) {
        struct MeasConstArgs* meas_args = (struct MeasConstArgs*)malloc(sizeof(struct MeasConstArgs));
        meas_args->period_ms = period_ms;
        xTaskCreate(measure_task_const, "measurement_const", 2048, meas_args, 1, &args->state->measure_task);
    } else if (cmd_begins_with(load_cfg, load_cfg_len, COMMAND_MEASURE_SQUARE_PFX)) {
        struct MeasSquareArgs* meas_args = (struct MeasSquareArgs*)malloc(sizeof(struct MeasSquareArgs));
        meas_args->period_ms = period_ms;
        xTaskCreate(measure_task_square, "measurement_square", 2048, meas_args, 1, &args->state->measure_task);
    } else if (cmd_begins_with(load_cfg, load_cfg_len, COMMAND_MEASURE_BUFFER)) {
        struct MeasBuffArgs* meas_args = (struct MeasBuffArgs*)malloc(sizeof(struct MeasBuffArgs));
        meas_args->period_ms = period_ms;
        meas_args->state = args->state;
        xTaskCreate(measure_task_buffer, "measurement_buffer", 4096, meas_args, 1, &args->state->measure_task);
        free(args);
        vTaskDelete(NULL);
        return;
    } else {
        ESP_LOGE(TAG, "Unknown load config: '%s'", load_cfg);
        mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
    }
    free(args);vTaskDelete(NULL);
}

// sense cc 4680 0.97 1.12
// sense poly 1 2 3 4
// sense polyr 1 2 3 4 3.72
// sense stop
void command_sense_task(void* void_args) {
    struct CmdArgs* args = (struct CmdArgs*)void_args;
    char sense_cfg[65] = {0};
    if (sscanf(args->cmd, COMMAND_SENSE_FMT, sense_cfg) != 1) {
        ESP_LOGE(TAG, "Bad sense syntax: %.*s", args->cmd_len, args->cmd);
        mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
        free(args);vTaskDelete(NULL);
    }

    int sense_cfg_len = strlen(sense_cfg);
    if (cmd_begins_with(sense_cfg, sense_cfg_len, COMMAND_STOP)) {
        if (args->state->sense_task != NULL) {
            vTaskDelete(args->state->sense_task);
            args->state->sense_task = NULL;
        }
    } else {
        if (args->state->sense_task != NULL) {
            ESP_LOGE(TAG, "Sense task already exists. Stop it with 'sense stop' first.");
            mqtt_publish_error(args->state, ERROR_SENSE_TASK_ALREADY_EXISTS);
            free(args);vTaskDelete(NULL);
        }
        if (cmd_begins_with(sense_cfg, sense_cfg_len, COMMAND_SENSE_CC_PFX)) {
            xTaskCreate(sense_task_cc, "sense_cc", 2048, NULL, 1, &args->state->sense_task);
        } else if (cmd_begins_with(sense_cfg, sense_cfg_len, COMMAND_SENSE_POLY_PFX)) {
            xTaskCreate(sense_task_poly, "sense_poly", 2048, NULL, 1, &args->state->sense_task);
        } else if (cmd_begins_with(sense_cfg, sense_cfg_len, COMMAND_SENSE_POLYR_PFX)) {
            xTaskCreate(sense_task_polyr, "sense_polyr", 2048, NULL, 1, &args->state->sense_task);
        } else {
            ESP_LOGE(TAG, "Unknown sense config: '%s'", sense_cfg);
            mqtt_publish_error(args->state, ERROR_BAD_SYNTAX);
        }
    }
    free(args);vTaskDelete(NULL);
}