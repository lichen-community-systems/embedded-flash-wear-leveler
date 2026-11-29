#include <cstdint>
#include <cstdio>
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "rp-pico-flash-driver.hpp"

using namespace Tread;

// Pico 2 W has 4 MB flash. Use the last 16 sectors (64 KB) for testing.
static constexpr size_t PicoTestFlashSize = MEGABYTES(4);
static constexpr size_t PicoTestNumSectors = 16;
static constexpr size_t PicoTestStartSector =
    (PicoTestFlashSize / FLASH_SECTOR_SIZE) - PicoTestNumSectors;

#define TEST_FLASH_DRIVER RPPicoFlashDriver

static constexpr size_t TestRegionStartSector = PicoTestStartSector;
static constexpr size_t TestRegionNumSectors = PicoTestNumSectors;

inline void initTestFlashDriver(RPPicoFlashDriver& driver) {
    driver.init(PicoTestFlashSize);

    for (size_t i = 0; i < TestRegionNumSectors; i++) {
        driver.eraseSector((TestRegionStartSector + i) * RPPicoFlashDriver::Geometry.sectorSize);
    }
}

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
