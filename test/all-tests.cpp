#include "unity.h"
#include "driver-tests.hpp"
#include "round-robin-storage-tests.hpp"
#include "erase-counting-storage-tests.hpp"

void setUp(void) {

}

void tearDown(void) {

}

int main() {
    UNITY_BEGIN();

    runDriverTests();
    runRoundRobinTests();
    runEraseCountingTests();

    return UNITY_END();
}
