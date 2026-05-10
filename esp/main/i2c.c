#include "i2c.h"

void i2c_init(struct DeviceState* state) {
    // i2c master config
    i2c_master_bus_config_t i2c_mst_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = 0, // deafault i2c port
        .scl_io_num = I2C_SCL_IO,
        .sda_io_num = I2C_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    // assign master handle
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_mst_config, &state->i2c_master));

    // ina device config
    i2c_device_config_t ina_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x40, // default, A0 and A1 unsoldered
        .scl_speed_hz = 100000, // 100kHz
    };
    // create ina handle
    ESP_ERROR_CHECK(i2c_master_bus_add_device(state->i2c_master, &ina_cfg, &state->i2c_ina));
}

void i2c_read(struct DeviceState* state, uint8_t reg, uint16_t* buffer) {
    uint8_t buf[2];
    esp_err_t res = i2c_master_transmit_receive(state->i2c_ina, &reg, 1, buf, 2, pdMS_TO_TICKS(1000));

    if (res == ESP_OK)
        *buffer = (buf[0] << 8) | buf[1];  // INA226 sends MSB first
}
void i2c_write(struct DeviceState* state, uint8_t reg, uint16_t value) {
    uint8_t buf[3] = {
        reg,
        (value >> 8) & 0xFF,  // MSB first
        value & 0xFF
    };
    i2c_master_transmit(state->i2c_ina, buf, sizeof(buf), pdMS_TO_TICKS(1000));
}

void i2c_ina_config(struct DeviceState* state) {
    // config register:
    //
    //    X | 0 | 0 | 0 | 1 | 0 | 0 | 1  -  0 | 0 | X | X | X | 1 | 1 | 1
    //        ---------   ---------   -----------               ---------
    //          AVG         VBUSCT       VSHCT                     MODE
    //
    // X      - reserved
    // AVG    - 1 sample (no averaging)
    // VBUSCT - 1.1ms VBUS conversion time
    // VSHCT  - 1.1ms VSHUNT conversion time
    // MODE   - continous measurement
    uint16_t config = 0x4127; // value above
    i2c_write(state, I2C_REG_CONFIG, config);

    // shunt and desired resolution
    // calib value  = 0.00512 / ((max_current/2^15) * r_shunt)
    // calib value  = 0.00512 / ((5/2^15) * 0.01)
    // calib value ~= 3355
    // -> ~152.58 uA/bit
    i2c_write(state, I2C_REG_CALIB, 3355);
}
