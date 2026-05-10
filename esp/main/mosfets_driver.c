#include "mosfets_driver.h"

static const char* TAG = "MOSFETS";

// GPIO to mask bit mapping
typedef struct {
    gpio_num_t gpio;
    uint16_t bit;
} GpioMaskPair;

static const GpioMaskPair gpio_mask_map[] = {
    {GPIO_CTRL1, MOSFET_MASK_CTRL1},
    {GPIO_CTRL2, MOSFET_MASK_CTRL2},
    {GPIO_CTRL3, MOSFET_MASK_CTRL3},
    {GPIO_CTRL4, MOSFET_MASK_CTRL4},
    {GPIO_CTRL5, MOSFET_MASK_CTRL5},
    {GPIO_CTRL6, MOSFET_MASK_CTRL6},
    {GPIO_SWTCH1, MOSFET_MASK_SWTCH1},
    {GPIO_SWTCH2, MOSFET_MASK_SWTCH2},
    {GPIO_SWTCH3, MOSFET_MASK_SWTCH3},
    {GPIO_SWTCH4, MOSFET_MASK_SWTCH4},
};

#define NUM_MOSFET_PINS (sizeof(gpio_mask_map) / sizeof(gpio_mask_map[0]))

void mosfets_init(void)
{
    gpio_config_t io_conf = {0};
    
    // configure all CTRL and SWTCH pins as out
    for (int i = 0; i < NUM_MOSFET_PINS; i++) {
        io_conf.pin_bit_mask |= (1ULL << gpio_mask_map[i].gpio);
    }
    
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    
    gpio_config(&io_conf);
    
    // init all pins to LOW
    apply_mask(0);
    
    ESP_LOGI(TAG, "MOSFET driver initialized");
}

void apply_mask(const uint16_t mask)
{
    for (int i = 0; i < NUM_MOSFET_PINS; i++) {
        uint32_t level = (mask & gpio_mask_map[i].bit) ? 1 : 0;
        gpio_set_level(gpio_mask_map[i].gpio, level);
    }
}

uint16_t get_mask(void)
{
    uint16_t result = 0;
    
    for (int i = 0; i < NUM_MOSFET_PINS; i++) {
        uint32_t level = gpio_get_level(gpio_mask_map[i].gpio);
        if (level) {
            result |= gpio_mask_map[i].bit;
        }
    }
    
    return result;
}
