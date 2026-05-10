#include "utils.h"

static const char* TAG = "UTILS";

bool wait_until(bool* is_done, const TickType_t check_interval, const uint max_checks) {
  for(uint acc = 0; acc < max_checks; ++acc) {
    if (*is_done == true) {
      return true;
    } else {
      vTaskDelay(check_interval);
    }
  }
  return false;
}