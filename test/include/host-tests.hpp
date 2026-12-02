// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstring>
#include <vector>
#include "tread.hpp"
#include "unity.h"

using namespace Tread;

/**
 * @brief In-memory flash with 128 KiB sectors, like some microcontrollers' internal flash.
 */
struct LargeSectorFlashDriver {
    static constexpr FlashGeometry Geometry = { 256, 131072, 131072 };

    std::vector<uint8_t> buffer = std::vector<uint8_t>(2 * 131072, 0xFF);

    /**
     * @brief Copies bytes out of the buffer.
     *
     * @param address the address to read from
     * @param data the buffer to read into
     * @param size the number of bytes to read
     * @return Success
     */
    Status read(size_t address, uint8_t* data, size_t size) {
        memcpy(data, buffer.data() + address, size);
        return Status::Success;
    }

    /**
     * @brief Programs bytes into the buffer, changing only 1 bits to 0.
     *
     * @param address the address to write to
     * @param data the bytes to write
     * @param size the number of bytes to write
     * @return Success
     */
    Status write(size_t address, const uint8_t* data, size_t size) {
        for (size_t i = 0; i < size; i++) {
            buffer[address + i] &= data[i];
        }

        return Status::Success;
    }

    /**
     * @brief Erases one sector of the buffer.
     *
     * @param address the address of the sector
     * @return Success
     */
    Status eraseSector(size_t address) {
        memset(buffer.data() + address, 0xFF, Geometry.sectorSize);
        return Status::Success;
    }
};

void testLargeSectorRecordLongerThan16Bits(void) {
    static LargeSectorFlashDriver driver;
    static LeveledStorage<LargeSectorFlashDriver, 0, 2> storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    static uint8_t data[70000];
    for (size_t i = 0; i < sizeof(data); i++) {
        data[i] = (uint8_t) (i * 13);
    }

    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);

    static uint8_t readData[70000];
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), &bytesRead)
        == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(data), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(data, readData, sizeof(data));
}

inline void runHostTests(void) {
    RUN_TEST(testLargeSectorRecordLongerThan16Bits);
}
