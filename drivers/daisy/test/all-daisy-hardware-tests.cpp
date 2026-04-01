#include "daisy_seed.h"
#include "daisy-flash-driver.hpp"

// Daisy Seed has 1 MB QSPI flash (IS25LP080D).
// Use the last 16 sectors (64 KB) for testing.
static constexpr size_t DaisyTestFlashSize = 0x100000;  // 1 MB
static constexpr size_t DaisyTestNumSectors = 16;
static constexpr size_t DaisyTestStartSector =
    (DaisyTestFlashSize / DaisyFlashDriver::Geometry.sectorSize) - DaisyTestNumSectors;

static daisy::QSPIHandle* testQspiHandle = nullptr;

#define TEST_FLASH_DRIVER DaisyFlashDriver

static constexpr size_t TestRegionStartSector = DaisyTestStartSector;
static constexpr size_t TestRegionNumSectors = DaisyTestNumSectors;

inline void initTestFlashDriver(DaisyFlashDriver& driver) {
    driver.init(testQspiHandle, DaisyTestFlashSize);

    for (size_t i = 0; i < TestRegionNumSectors; i++) {
        driver.eraseSector((TestRegionStartSector + i) * DaisyFlashDriver::Geometry.sectorSize);
    }
}

#include "unity.h"
#include "test-runner.hpp"
#include "led.hpp"

using namespace daisy;

static DaisySeed hw;

void setUp() {}
void tearDown() {}

int main() {
    hw.Init();
    testQspiHandle = &hw.qspi;

    LED led;
    led.init(hw);

    UNITY_BEGIN();

    runAllTests();

    int result = UNITY_END();

    led.set(result == 0);

    while (true) {
        System::Delay(100);

        if (result != 0) {
            led.toggle();
        }
    }

    return result;
}
