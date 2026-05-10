#ifndef _H_MOSFETS_DRIVER
#define _H_MOSFETS_DRIVER

#include "inttypes.h"
#include "driver/gpio.h"
#include "esp_log.h"

/* ===== GPIO Pin Definitions ===== */

#define GPIO_CTRL1 GPIO_NUM_4
#define GPIO_CTRL2 GPIO_NUM_17
#define GPIO_CTRL3 GPIO_NUM_15
#define GPIO_CTRL4 GPIO_NUM_2
#define GPIO_CTRL5 GPIO_NUM_16
#define GPIO_CTRL6 GPIO_NUM_5

#define GPIO_SWTCH1 GPIO_NUM_27
#define GPIO_SWTCH2 GPIO_NUM_14
#define GPIO_SWTCH3 GPIO_NUM_26
#define GPIO_SWTCH4 GPIO_NUM_25

/* ===== Bit masks for MOSFET control ===== */
//
//      (16-bit)   0b   X|X|X|X|X|X|S|S   S|S|C|C|C|C|C|C
//
//              C: load control (CTRL MOSFETs)
//              S: battery mode control (SWTCH MOSFETs)
//              X: unused

// load control masks (bits 0-5)
#define MOSFET_MASK_CTRL1 (1 << 0)
#define MOSFET_MASK_CTRL2 (1 << 1)
#define MOSFET_MASK_CTRL3 (1 << 2)
#define MOSFET_MASK_CTRL4 (1 << 3)
#define MOSFET_MASK_CTRL5 (1 << 4)
#define MOSFET_MASK_CTRL6 (1 << 5)
#define MOSFET_MASK_CTRL (MOSFET_MASK_CTRL1 | MOSFET_MASK_CTRL2 | MOSFET_MASK_CTRL3 | MOSFET_MASK_CTRL4 | MOSFET_MASK_CTRL5 | MOSFET_MASK_CTRL6)

// battery mode switch masks (bits 6-9)
#define MOSFET_MASK_SWTCH1 (1 << 6)
#define MOSFET_MASK_SWTCH2 (1 << 7)
#define MOSFET_MASK_SWTCH3 (1 << 8)
#define MOSFET_MASK_SWTCH4 (1 << 9)
#define MOSFET_MASK_SWTCH (MOSFET_MASK_SWTCH1 | MOSFET_MASK_SWTCH2 | MOSFET_MASK_SWTCH3 | MOSFET_MASK_SWTCH4)

/* ===== MOSFET Driver Functions ===== */

void mosfets_init(void);

// set GPIO pins according to mask bits
void apply_mask(const uint16_t mask);

// get current mask state by reading GPIO pin levels
uint16_t get_mask(void);

#endif