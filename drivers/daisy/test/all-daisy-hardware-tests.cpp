// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#ifdef TREAD_DAISY_PATCH_SM
#include "daisy_patch_sm.h"
using DaisyTestBoard = daisy::patch_sm::DaisyPatchSM;
#else
#include "daisy_seed.h"
using DaisyTestBoard = daisy::DaisySeed;
#endif

#ifdef TREAD_DAISY_DIRECT_DRIVER
#include "daisy-direct-flash-driver.hpp"
#else
#include "daisy-flash-driver.hpp"
#endif

using namespace Tread;

#ifdef TREAD_DAISY_DIRECT_DRIVER
using DaisyTestFlashDriver = DaisyDirectFlashDriver;
#else
using DaisyTestFlashDriver = DaisyFlashDriver;
#endif

// The Daisy Seed and Daisy Patch SM have 8 MB of QSPI flash (IS25LP064A).
// The tests use the 16 sectors (64 KB) below the 1 MB mark.
static constexpr size_t DaisyTestFlashSize = 0x100000;
static constexpr size_t DaisyTestNumSectors = 16;
static constexpr size_t DaisyTestStartSector =
    (DaisyTestFlashSize / DaisyTestFlashDriver::Geometry.sectorSize) - DaisyTestNumSectors;

static daisy::QSPIHandle* testQspiHandle = nullptr;

#define TEST_FLASH_DRIVER DaisyTestFlashDriver

static constexpr size_t TestRegionStartSector = DaisyTestStartSector;
static constexpr size_t TestRegionNumSectors = DaisyTestNumSectors;

inline void initTestFlashDriver(DaisyTestFlashDriver& driver) {
    driver.init(testQspiHandle, DaisyTestFlashSize);

    for (size_t i = 0; i < TestRegionNumSectors; i++) {
        Status s = driver.eraseSector((TestRegionStartSector + i) * DaisyTestFlashDriver::Geometry.sectorSize);
        if (s != Status::Success) {
            return;
        }
    }
}

#include "unity.h"
#include "test-runner.hpp"
#include "daisy-test-runner.hpp"

static DaisyTestBoard hw;

void setUp() {}
void tearDown() {}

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
    hw.Init();
    testQspiHandle = &hw.qspi;
    OnDeviceTesting::runDaisyTests(hw, runTests);
}
