#include <cstdint>
#include <cstdio>
#include "pico/stdlib.h"
#include "pico-hardware-test-driver.hpp"

#define TEST_FLASH_DRIVER PicoHardwareTestDriverWrapper

#include "unity.h"
#include "driver-tests.hpp"
#include "round-robin-storage-tests.hpp"
#include "erase-counting-storage-tests.hpp"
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

    runDriverTests();
    runRoundRobinTests();
    runEraseCountingTests();

    int result = UNITY_END();

    // Solid LED = all passed, blinking = failures
    led.set(result == 0);

    while (true) {
        sleep_ms(100);
        if (result != 0) {
            led.toggle();
        }
    }

    return result;
}
