#pragma once

#ifdef TEST_FLASH_DRIVER
using TestFlashDriver = TEST_FLASH_DRIVER;
#else
#include "mock-flash-driver.hpp"
using TestFlashDriver = MockFlashDriver<262144>;
#endif
