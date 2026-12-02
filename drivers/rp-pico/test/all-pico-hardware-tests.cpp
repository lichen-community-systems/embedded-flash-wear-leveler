// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#include <cstdint>
#include <cstdio>
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "rp-pico-flash-driver.hpp"

using namespace Tread;

// The tests use the last 16 sectors (64 KB) of the first 4 MB of flash.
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
#include "pico-test-runner.hpp"

void setUp(void) {
    stdio_flush();
}

void tearDown(void) {
    stdio_flush();
}

/**
 * @brief Runs every test.
 *
 * @return the number of failed tests
 */
int runTests() {
    UNITY_BEGIN();
    runAllTests();

    return UNITY_END();
}

int main() {
    stdio_init_all();
    OnDeviceTesting::runPicoTests(runTests);
}
