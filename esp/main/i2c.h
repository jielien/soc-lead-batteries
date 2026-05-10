#ifndef _H_I2C
#define _H_I2C

#include "driver/gpio.h"
#include "driver/i2c_master.h"

#include "device_state.h"

#define I2C_SCL_IO GPIO_NUM_32
#define I2C_SDA_IO GPIO_NUM_33

#define I2C_REG_CONFIG 0x00
#define I2C_REG_VBUS   0x02
#define I2C_REG_AMP    0x04
#define I2C_REG_CALIB  0x05
#define I2C_REG_ID     0xFE

#define I2C_READ_DATA_LENGTH 64

void i2c_init(struct DeviceState* state);
void i2c_read(struct DeviceState* state, uint8_t reg, uint16_t* buffer);
void i2c_write(struct DeviceState* state, uint8_t reg, uint16_t value);
void i2c_ina_config(struct DeviceState* state);

#endif