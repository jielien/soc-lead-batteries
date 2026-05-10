#ifndef _H_SENSE
#define _H_SENSE

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void sense_task_cc(void* params);
void sense_task_poly(void* params);
void sense_task_polyr(void* params);

#endif