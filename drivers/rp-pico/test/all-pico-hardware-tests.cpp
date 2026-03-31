#include <cstdint>
#include <cstdio>
#include "pico/stdlib.h"
#include "pico-hardware-test-driver.hpp"

#define TEST_FLASH_DRIVER PicoHardwareTestDriverWrapper

#include "unity.h"
#include "test-runner.hpp"
#include "led.hpp"

void setUp(void) {
    stdio_flush();
}

void tearDown(void) {
    stdio_flush();
}

int main() {
    stdio_init_all();

    LED led;
    led.init();

    // Wait for USB CDC to enumerate and the host to open the port.
    sleep_ms(3000);

    UNITY_BEGIN();

    runAllTests();

    int result = UNITY_END();

    // LED steadily on if the tests passed.
    led.set(result == 0);

    while (true) {
        sleep_ms(100);

        // Blink if there were test failures.
        if (result != 0) {
            led.toggle();
        }
    }

    return result;
}
