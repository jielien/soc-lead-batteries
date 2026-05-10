#include "led.h"

void led_init() {
    gpio_reset_pin(LED_GPIO_PIN);
    /* Set the GPIO as a push/pull output */
    gpio_set_direction(LED_GPIO_PIN, GPIO_MODE_INPUT_OUTPUT);
    gpio_set_level(LED_GPIO_PIN, 0);
}

void led_toggle() {
    gpio_set_level(LED_GPIO_PIN, !gpio_get_level(LED_GPIO_PIN));
}
