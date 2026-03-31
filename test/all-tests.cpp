#include "unity.h"
#include "test-runner.hpp"

void setUp(void) {

}

void tearDown(void) {

}

int main() {
    UNITY_BEGIN();

    runAllTests();

    return UNITY_END();
}
