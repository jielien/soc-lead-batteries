#ifndef _H_UTILS
#define _H_UTILS

#include <sys/types.h>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"

bool wait_until(bool* is_done, const TickType_t check_interval, const uint max_checks);

#endif
