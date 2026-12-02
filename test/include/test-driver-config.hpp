// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

using namespace Tread;

#ifdef TEST_FLASH_DRIVER
using TestFlashDriver = TEST_FLASH_DRIVER;

// The platform test runner must define these constants before including test-runner.hpp:
//   static constexpr size_t TestRegionStartSector
//   static constexpr size_t TestRegionNumSectors
//   void initTestFlashDriver(TestFlashDriver& driver)
#else
#include "mock-flash-driver.hpp"

using TestFlashDriver = MockFlashDriver;
static constexpr size_t TestRegionStartSector = 0;
static constexpr size_t TestRegionNumSectors = 64;

inline void initTestFlashDriver(MockFlashDriver& driver) {
    driver.init();
}
#endif

static constexpr size_t TestRegionStartAddress =
    TestRegionStartSector * TestFlashDriver::Geometry.sectorSize;
