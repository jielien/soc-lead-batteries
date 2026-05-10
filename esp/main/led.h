#ifndef _H_LED
#define _H_LED

#include "driver/gpio.h"

#define LED_GPIO_PIN 2

void led_init();
void led_toggle();

#endif