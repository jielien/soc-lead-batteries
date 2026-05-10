#ifndef _H_WIFI
#define _H_WIFI

#include "esp_wifi.h"
#include "esp_log.h"

#include "lwip/err.h"
#include "lwip/sys.h"

#include "device_state.h"

void wifi_init_sta(struct DeviceState* state);

#endif