#pragma once

#ifdef CYW43_WL_GPIO_LED_PIN
#include "pico/cyw43_arch.h"
#else
#include "hardware/gpio.h"
#endif

class LED {
public:
    bool state = false;

    void init() {
        #ifdef CYW43_WL_GPIO_LED_PIN
            cyw43_arch_init();
        #else
            gpio_init(PICO_DEFAULT_LED_PIN);
            gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
        #endif
    }

    void set(bool state) {
        if (this->state == state) {
            return;
        }

        this->state = state;

        #ifdef CYW43_WL_GPIO_LED_PIN
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, state);
        #else
            gpio_put(PICO_DEFAULT_LED_PIN, state);
        #endif
    }

    void toggle() {
        state = !state;
        set(state);
    }
};
