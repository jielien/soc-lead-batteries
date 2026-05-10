#ifndef _H_COMMANDS
#define _H_COMMANDS

#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_system.h"

#include "error.h"
#include "led.h"
#include "device_state.h"
#include "load.h"
#include "sense.h"
#include "measure.h"
#include "mqtt.h"
#include "i2c.h"
#include "mosfets_driver.h"

/* ==== Commands ==== */

// common commands
#define COMMAND_STOP "stop"

// system commands
#define COMMAND_ABORT   "abort"     // triggers device abort
#define COMMAND_RESTART "restart"   // trigger device restart

// debug commands
#define COMMAND_LED         "led"           // toggles led using command_toggle_led()
#define COMMAND_MASK        "mask"          // apply MOSFET configuration
#define COMMAND_MASK_FMT    "mask %s"       // applies MOSFET configuration for load or battery mode %s

// measure commands
#define COMMAND_MEASURE_PFX                 "meas"                  // prefix for measurement tasks
#define COMMAND_MEASURE_TASK_FMT            "meas %" SCNu32 " %64c"          // initializes measurement of u_bat(t), i_shunt(t) and temps every %u ticks with  config %64c
#define COMMAND_MEASURE_CURCUIT_FMT         "meas buffadd %64c"     // adds new curcuit state to buffer
#define COMMAND_MEASURE_CONST_PFX           "const" 
#define COMMAND_MEASURE_CONST_FMT           "const %s"              // configures load as constant using load %s, which is load identifier
#define COMMAND_MEASURE_SQUARE_PFX          "square"    
#define COMMAND_MEASURE_SQUARE_FMT          "square %s %" SCNu32 " %" SCNu32       // configures load as periodic square using load %s, with %u [s] ON, %u [s] OFF
#define COMMAND_MEASURE_BUFFER              "buffer"                // measurement procedure is defined by stored buffer populated using MQTT comms
#define COMMAND_MEASURE_BUFF                "buffout"                  // outputs buffer via MQTT
#define COMMAND_MEASURE_BUFFCLEAR           "buffclear"             // clears buffer
#define COMMAND_MEASURE_BUFFADD             "buffadd"
#define COMMAND_MEASURE_LOAD_PFX            "load"  
#define COMMAND_MEASURE_LOAD_FMT            "load %" SCNu32 " %s %f"         // add new load to buffer at %u ticks into measurement with %f V cutoff voltage
#define COMMAND_MEASURE_BATTERY_MODE_PFX    "bttr"  
#define COMMAND_MEASURE_BATTERY_MODE_FMT    "bttr %" SCNu32 " %s"            // add new battery mode change to buffer at %u ticks into measurement

// sense commands
#define COMMAND_SENSE_PFX         "sense"                // prefix for sense tasks
#define COMMAND_SENSE_FMT         "sense %64c"           // sense command initiating SoC sensing
#define COMMAND_SENSE_CC_PFX      "cc"
#define COMMAND_SENSE_CC_FMT      "cc %" SCNu32 " %f %f"          // sense cc <C_bat> <SoC(0)> <n_peukert>
#define COMMAND_SENSE_POLY_PFX    "poly"
#define COMMAND_SENSE_POLY_FMT    "poly %f %f %f %f"     // sense poly <a> <b> <c> <d>
#define COMMAND_SENSE_POLYR_PFX   "polyr"
#define COMMAND_SENSE_POLYR_FMT   "polyr %f %f %f %f %f" // sense poly <a> <b> <c> <d> <R_int>

// load identifiers
#define COMMAND_LOAD_INF    "inf"   // no connection
#define COMMAND_LOAD_7      "L7"    // 330R
#define COMMAND_LOAD_6      "L6"    // 165R
#define COMMAND_LOAD_5      "L5"    // 110R
#define COMMAND_LOAD_4      "L4"    // 55R
#define COMMAND_LOAD_3      "L3"    // 8R
#define COMMAND_LOAD_2      "L2"    // 4R
#define COMMAND_LOAD_1      "L1"    // 2R67

// battery modes
#define COMMAND_BATTERY_DISCHARGE   "dchrg"
#define COMMAND_BATTERY_CHARGE      "chrg"
#define COMMAND_BATTERY_DISCONNECT  "disc"

// ina debug
#define COMMAND_INA "ina"
#define COMMAND_INA_ID    "id"
#define COMMAND_INA_VBUS  "vbus"
#define COMMAND_INA_AMP   "amp"

// temperature debug
#define COMMAND_TEMP "temp"

/* ==== Structs ==== */

struct CmdArgs {
    char* cmd;
    int cmd_len;
    struct DeviceState* state;
};

/* ==== Functions ==== */

void command_interpret(const char* cmd, const int cmd_len, struct DeviceState* state);

/* ==== Command callbacks ==== */

void command_toggle_led();
void command_abort();
void command_restart();
void command_ina(struct DeviceState* state, struct CmdArgs* args);
void command_temp(struct DeviceState* state);
void command_mask(struct DeviceState* state, struct CmdArgs* args);
void command_measure_task(void* args); //const struct CmdArgs args
void command_sense_task(void* args);


#endif