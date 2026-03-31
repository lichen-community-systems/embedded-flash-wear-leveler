#pragma once

#include "driver-tests.hpp"
#include "round-robin-storage-tests.hpp"
#include "erase-counting-storage-tests.hpp"

inline void runAllTests() {
    runDriverTests();
    runRoundRobinTests();
    runEraseCountingTests();
}
