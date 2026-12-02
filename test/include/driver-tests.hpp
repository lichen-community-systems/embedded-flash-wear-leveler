// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstring>
#include "tread.hpp"
#include "unity.h"
#include "test-driver-config.hpp"

using namespace Tread;

void testDriverReadErasedFlash(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    uint8_t buf[256] = {};
    Status s = driver.read(TestRegionStartAddress, buf, sizeof(buf));
    TEST_ASSERT_TRUE(s == Status::Success);

    bool allOnes = true;
    for (size_t i = 0; i < sizeof(buf); i++) {
        if (buf[i] != 0xFF) {
            allOnes = false;
            break;
        }
    }
    TEST_ASSERT_TRUE(allOnes);
}

void testDriverWriteAndRead(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    uint8_t writeData[256];
    for (size_t i = 0; i < sizeof(writeData); i++) {
        writeData[i] = (uint8_t)(i ^ 0xAA);
    }

    Status s = driver.write(TestRegionStartAddress, writeData, sizeof(writeData));
    TEST_ASSERT_TRUE(s == Status::Success);

    uint8_t readData[256] = {};
    s = driver.read(TestRegionStartAddress, readData, sizeof(readData));
    TEST_ASSERT_TRUE(s == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(writeData, readData, sizeof(writeData));
}

void testDriverEraseClearsData(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    uint8_t writeData[256];
    memset(writeData, 0x42, sizeof(writeData));
    driver.write(TestRegionStartAddress, writeData, sizeof(writeData));

    Status s = driver.eraseSector(TestRegionStartAddress);
    TEST_ASSERT_TRUE(s == Status::Success);

    uint8_t readData[256] = {};
    driver.read(TestRegionStartAddress, readData, sizeof(readData));

    bool allOnes = true;
    for (size_t i = 0; i < sizeof(readData); i++) {
        if (readData[i] != 0xFF) {
            allOnes = false;
            break;
        }
    }
    TEST_ASSERT_TRUE(allOnes);
}

void testDriverWriteRejectsUnalignedAddress(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    uint8_t data[256] = {};
    Status s = driver.write(TestRegionStartAddress + 1, data, sizeof(data));
    TEST_ASSERT_TRUE(s == Status::WriteAddressNotPageAligned);
}

void testDriverWriteRejectsUnalignedSize(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    uint8_t data[100] = {};
    Status s = driver.write(TestRegionStartAddress, data, sizeof(data));
    TEST_ASSERT_TRUE(s == Status::WriteSizeNotPageAligned);
}

void testDriverReadRejectsOutOfBounds(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    uint8_t buf[4] = {};
    Status s = driver.read(driver.totalSize, buf,
        sizeof(buf));
    TEST_ASSERT_TRUE(s == Status::OutOfBounds);
}

void testDriverEraseRejectsUnalignedAddress(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    Status s = driver.eraseSector(TestRegionStartAddress + 1);
    TEST_ASSERT_TRUE(s == Status::EraseAddressNotSectorAligned);
}

void testCRC32StandardCheckValue(void) {
    // CRC32 of "123456789" must produce the standard check value 0xCBF43926
    const uint8_t checkInput[] = {
        '1', '2', '3', '4', '5', '6', '7', '8', '9'
    };
    uint32_t crc = calculateCRC32(checkInput, sizeof(checkInput));
    TEST_ASSERT_EQUAL_UINT32(0xCBF43926, crc);
}

void testCRC32EmptyInput(void) {
    uint32_t crc = calculateCRC32(nullptr, 0);
    TEST_ASSERT_EQUAL_UINT32(0x00000000, crc);
}

inline void runDriverTests(void) {
    RUN_TEST(testDriverReadErasedFlash);
    RUN_TEST(testDriverWriteAndRead);
    RUN_TEST(testDriverEraseClearsData);
    RUN_TEST(testDriverWriteRejectsUnalignedAddress);
    RUN_TEST(testDriverWriteRejectsUnalignedSize);
    RUN_TEST(testDriverReadRejectsOutOfBounds);
    RUN_TEST(testDriverEraseRejectsUnalignedAddress);
    RUN_TEST(testCRC32StandardCheckValue);
    RUN_TEST(testCRC32EmptyInput);
}
