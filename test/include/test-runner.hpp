// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include "driver-tests.hpp"
#include "round-robin-storage-tests.hpp"
#include "selector-tests.hpp"
#include "fault-tolerance-tests.hpp"

// Host tests need more memory than the hardware test runners have.
#ifndef TEST_FLASH_DRIVER
#include "host-tests.hpp"
#include "grouped-sector-driver-tests.hpp"
#endif

inline void runAllTests() {
    runDriverTests();
    runRoundRobinTests();
    runSelectorTests();
    runFaultToleranceTests();

#ifndef TEST_FLASH_DRIVER
    runHostTests();
    runGroupedSectorDriverTests();
#endif
}
