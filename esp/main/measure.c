#include "measure.h"
#include "esp_log.h"
#include "string.h"
#include "stdlib.h"

static const char* TAG = "MEASURE";

/* ===== Internal measurement mask helper ===== */

// returns bit mask corresponding to state described by load and battery_mode
// load and battery_mode may be null
uint16_t measure_get_mask_for(const char *load, const char *battery_mode)
{
    uint16_t result = 0;

    // COMMAND_LOAD_INF corresponds to 0
    if (load != NULL) {
        if (strcmp(load, COMMAND_LOAD_INF) == 0) {
            result &= ~MOSFET_MASK_CTRL; // turn all CTRL to 0
        } else if (strcmp(load, COMMAND_LOAD_1) == 0) {
            result |= MOSFET_MASK_CTRL1 | MOSFET_MASK_CTRL2;
        } else if (strcmp(load, COMMAND_LOAD_2) == 0) {
            result |= MOSFET_MASK_CTRL1;
        } else if (strcmp(load, COMMAND_LOAD_3) == 0) {
            result |= MOSFET_MASK_CTRL2;
        } else if (strcmp(load, COMMAND_LOAD_4) == 0) {
            result |= MOSFET_MASK_CTRL3 | MOSFET_MASK_CTRL4 | MOSFET_MASK_CTRL5 | MOSFET_MASK_CTRL6;
        } else if (strcmp(load, COMMAND_LOAD_5) == 0) {
            result |= MOSFET_MASK_CTRL4 | MOSFET_MASK_CTRL5 | MOSFET_MASK_CTRL6;
        } else if (strcmp(load, COMMAND_LOAD_6) == 0) {
            result |= MOSFET_MASK_CTRL5 | MOSFET_MASK_CTRL6;
        } else if (strcmp(load, COMMAND_LOAD_7) == 0) {
            result |= MOSFET_MASK_CTRL6;
        } else {
            ESP_LOGE(TAG, "Invalid load id: %s", load);
        }
    }
    
    // COMMAND_BATTERY_DISCONNECT corresponds to 0
    if (battery_mode != NULL) {
        if (strcmp(battery_mode, COMMAND_BATTERY_CHARGE) == 0) {
            result |= MOSFET_MASK_SWTCH2 | MOSFET_MASK_SWTCH4;
        } else if (strcmp(battery_mode, COMMAND_BATTERY_DISCHARGE) == 0) {
            result |= MOSFET_MASK_SWTCH1 | MOSFET_MASK_SWTCH3;
        } else if (strcmp(battery_mode, COMMAND_BATTERY_DISCONNECT) == 0) {
            result &= ~MOSFET_MASK_SWTCH; // turn all SWTCH to 0
        } else {
            ESP_LOGE(TAG, "Invalid battery mode id: %s", battery_mode);
        }
    }

    return result;
}

/* ===== Measure tasks ===== */
// 
// - control CTRL mosfets (load on the battery)
// - control SWTCH mosfets (toggle between charging/discharging)
// - read out measurements (VBUS, Ishunt)

void measure_task_const(void *args_ptr)
{
    struct MeasConstArgs* args = (struct MeasConstArgs*)args_ptr;
    while (true) {
        vTaskDelay(1000);
    }
    free(args);
}

void measure_task_square(void *args_ptr)
{
    struct MeasSquareArgs* args = (struct MeasSquareArgs*)args_ptr;
    while (true) {
        vTaskDelay(1000);
    }
    free(args);
}

void measure_task_buffer(void *args_ptr)
{
    struct MeasBuffArgs* args = (struct MeasBuffArgs*)args_ptr;
    struct DeviceState* state = args->state;
    
    if (state->next_curcuit_state == 0) {
        ESP_LOGW(TAG, "Buffer is empty, nothing to measure");
        state->measure_task = NULL;
        free(args);
        vTaskDelete(NULL);
        return;
    }
    
    uint32_t start_tick = xTaskGetTickCount();
    uint32_t current_state_idx = 0;
    uint32_t last_measurement_tick = start_tick;
    uint32_t measurement_interval_ticks = args->period_ms / portTICK_PERIOD_MS;
    
    // initial mask
    apply_mask(state->curcuit_states_buffer[0].state_mask);
    ESP_LOGI(TAG, "Started buffer measurement, initial mask 0x%04" PRIx16, 
             state->curcuit_states_buffer[0].state_mask);
    vTaskDelay(100/portTICK_PERIOD_MS); // wait 100ms for circuit to initialize properly
    
    while (true) {
        uint32_t current_tick = xTaskGetTickCount();
        uint32_t elapsed_ticks = current_tick - start_tick;
        uint32_t elapsed_ms = (elapsed_ticks * 1000) / configTICK_RATE_HZ;
        uint32_t elapsed_s = elapsed_ms / 1000;
        
        // timestamp transition
        if (current_state_idx + 1 < state->next_curcuit_state) {
            uint32_t next_state_timestamp = state->curcuit_states_buffer[current_state_idx + 1].timestamp;
            if (elapsed_s >= next_state_timestamp) {
                current_state_idx++;
                apply_mask(state->curcuit_states_buffer[current_state_idx].state_mask);
                ESP_LOGI(TAG, "[%lu s] Transitioned to state %lu, mask 0x%04" PRIx16, 
                         elapsed_s, current_state_idx, 
                         state->curcuit_states_buffer[current_state_idx].state_mask);
            }
        } else {
            // end of buffer
            uint32_t last_timestamp = state->curcuit_states_buffer[current_state_idx].timestamp;
            if (elapsed_s >= last_timestamp + 10) {
                ESP_LOGI(TAG, "[%lu s] Reached end of measurement sequence", elapsed_s);
                break;
            }
        }
        
        /* cutoff conditions */

        struct CurcuitState current_state = state->curcuit_states_buffer[current_state_idx];
        
        // voltage for load state
        if ((current_state.state_mask & MOSFET_MASK_CTRL) && current_state.cutoff_voltage > 0.0f) {
            uint16_t vbus_raw = 0;
            i2c_read(state, I2C_REG_VBUS, &vbus_raw);
            float vbus = vbus_raw * 0.00125;
            
            if (vbus <= current_state.cutoff_voltage && current_state_idx + 1 < state->next_curcuit_state) {
                current_state_idx++;
                uint32_t new_state_timestamp = state->curcuit_states_buffer[current_state_idx].timestamp;
                
                // shift timestamp
                uint32_t target_elapsed_ticks = (new_state_timestamp * configTICK_RATE_HZ) / 1000;
                start_tick = current_tick - target_elapsed_ticks;
                
                apply_mask(state->curcuit_states_buffer[current_state_idx].state_mask);
                ESP_LOGI(TAG, "[%lu s] Voltage cutoff reached: %.2f V <= %.2f V, advanced to state %lu, mask 0x%04" PRIx16, 
                         elapsed_s, vbus, current_state.cutoff_voltage, current_state_idx,
                         state->curcuit_states_buffer[current_state_idx].state_mask);
            }
        }
        
        // current cutoff when charging
        if ((current_state.state_mask & (MOSFET_MASK_SWTCH2 | MOSFET_MASK_SWTCH4)) == (MOSFET_MASK_SWTCH2 | MOSFET_MASK_SWTCH4)) {
            uint16_t amp_raw = 0;
            i2c_read(state, I2C_REG_AMP, &amp_raw);
            float amp = ((int16_t)amp_raw) * 0.00015258f;
            
            if (amp < 0.080f && current_state_idx + 1 < state->next_curcuit_state) { // 80mA cutoff
                current_state_idx++;
                uint32_t new_state_timestamp = state->curcuit_states_buffer[current_state_idx].timestamp;
                
                // shift timestamp
                uint32_t target_elapsed_ticks = (new_state_timestamp * configTICK_RATE_HZ) / 1000;
                start_tick = current_tick - target_elapsed_ticks;
                
                apply_mask(state->curcuit_states_buffer[current_state_idx].state_mask);
                ESP_LOGI(TAG, "[%lu s] Charging current cutoff reached: %.3f A < 0.080 A, advanced to state %lu, mask 0x%04" PRIx16, 
                         elapsed_s, amp, current_state_idx,
                         state->curcuit_states_buffer[current_state_idx].state_mask);
            }
        }
        
        // measure and publish every period
        if (current_tick >= last_measurement_tick + measurement_interval_ticks) {
            uint16_t vbus_raw = 0, amp_raw = 0;
            i2c_read(state, I2C_REG_VBUS, &vbus_raw);
            i2c_read(state, I2C_REG_AMP, &amp_raw);
            float vbus = vbus_raw * 0.00125;
            float amp = ((int16_t)amp_raw) * 0.00015258f;
            
            mqtt_publish_measurement_float(state->mqtt_client, "vbus", vbus);
            mqtt_publish_measurement_float(state->mqtt_client, "amp", amp);
            ESP_LOGI(TAG, "[%lu s] State %lu | V: %.2f V, I: %.3f A", elapsed_s, current_state_idx, vbus, amp);
            
            last_measurement_tick = current_tick;
        }
        
        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
    
    // disconnect all at end
    apply_mask(0);
    state->measure_task = NULL;
    ESP_LOGI(TAG, "Buffer measurement complete, all MOSFETs disconnected");
    free(args);
    vTaskDelete(NULL);
}

/* ===== Buffer management ===== */

void measurement_buffer_add(struct DeviceState* state, const uint32_t timestamp, uint16_t curcuit_mask, float cutoff_voltage) {
    // merge with previous entry if same timestamp
    if (state->next_curcuit_state > 0 && 
        state->curcuit_states_buffer[state->next_curcuit_state - 1].timestamp == timestamp) {
        // merge masks
        state->curcuit_states_buffer[state->next_curcuit_state - 1].state_mask |= curcuit_mask;
        // use cutoff_voltage from load command if present
        if ((curcuit_mask & MOSFET_MASK_CTRL) && cutoff_voltage > 0.0f) {
            state->curcuit_states_buffer[state->next_curcuit_state - 1].cutoff_voltage = cutoff_voltage;
        }
        ESP_LOGI(TAG, "Merged with timestamp %lu: mask now 0x%04" PRIx16, timestamp,
                 state->curcuit_states_buffer[state->next_curcuit_state - 1].state_mask);
        return;
    }
    
    // add new buffer entry
    if (state->next_curcuit_state < CURCUIT_STATES_BUFFER_SIZE) {
        struct CurcuitState cs = {0};
        cs.timestamp = timestamp;
        cs.state_mask = curcuit_mask;
        cs.cutoff_voltage = cutoff_voltage;
        state->curcuit_states_buffer[state->next_curcuit_state] = cs;
        ++state->next_curcuit_state;
        ESP_LOGI(TAG, "Added to buffer: %lu s, mask 0x%04" PRIx16 ", cutoff %.2f V", timestamp, curcuit_mask, cutoff_voltage);
    } else {
        ESP_LOGE(TAG, "Curcuit states buffer full.");
        mqtt_publish_error(state, ERROR_CURCUIT_STATES_BUFFER_FULL);
    }
}

void measurement_buffer_output(struct DeviceState* state) {
    char msg[512] = {0};
    size_t offset = 0;

    for (size_t i = 0; i < state->next_curcuit_state; i++)
    {
        int written = snprintf(msg + offset, sizeof(msg) - offset, "%s[t%lus|m0x%04" PRIx16 "|cv%.1f]",
                               (i > 0 ? "," : ""),
                               state->curcuit_states_buffer[i].timestamp,
                               state->curcuit_states_buffer[i].state_mask,
                               state->curcuit_states_buffer[i].cutoff_voltage);

        if (written < 0 || offset + written >= sizeof(msg)) {
            ESP_LOGW(TAG, "Message buffer truncated at entry %zu", i);
            break;
        }

        offset += written;
    }

    mqtt_publish_response(state, msg);
}

void measurement_buffer_clear(struct DeviceState* state) {
    state->next_curcuit_state = 0;
}

