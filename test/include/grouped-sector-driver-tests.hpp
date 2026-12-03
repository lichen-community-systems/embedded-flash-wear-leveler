// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include "unity.h"
#include "tread.hpp"
#include "mock-flash-driver.hpp"
#include "grouped-sector-flash-driver.hpp"

using namespace Tread;

static constexpr size_t SectorsPerGroup = 8;

using GroupedSectorDriver = GroupedSectorFlashDriver<MockFlashDriver, SectorsPerGroup>;

static constexpr size_t MockSectorSize = MockFlashDriver::Geometry.sectorSize;
static constexpr size_t MockPageSize = MockFlashDriver::Geometry.pageSize;

static void programFirstPageOfSector(MockFlashDriver& flash, size_t sector) {
    uint8_t page[MockPageSize] = {};
    TEST_ASSERT_TRUE(flash.write(sector * MockSectorSize, page, sizeof(page))
        == Status::Success);
}

static bool isSectorErased(const MockFlashDriver& flash, size_t sector) {
    for (size_t i = 0; i < MockSectorSize; i++) {
        if (flash.buffer[sector * MockSectorSize + i] != 0xFF) {
            return false;
        }
    }

    return true;
}

void testGroupedSectorDriverPresentsGroupsOfSectorsAsOneSector(void) {
    TEST_ASSERT_EQUAL_UINT(MockFlashDriver::Geometry.pageSize,
        GroupedSectorDriver::Geometry.pageSize);
    TEST_ASSERT_EQUAL_UINT(MockFlashDriver::Geometry.sectorSize * SectorsPerGroup,
        GroupedSectorDriver::Geometry.sectorSize);
}

void testGroupedSectorDriverErasesEverySectorInAGroup(void) {
    MockFlashDriver flash;
    flash.init();
    GroupedSectorDriver driver;
    driver.init(&flash);
    for (size_t sector = 0; sector <= SectorsPerGroup; sector++) {
        programFirstPageOfSector(flash, sector);
    }

    TEST_ASSERT_TRUE(driver.eraseSector(0) == Status::Success);

    for (size_t sector = 0; sector < SectorsPerGroup; sector++) {
        TEST_ASSERT_TRUE(isSectorErased(flash, sector));
    }
    TEST_ASSERT_FALSE(isSectorErased(flash, SectorsPerGroup));
}

void testGroupedSectorDriverReadsAndWritesTheSameAddresses(void) {
    MockFlashDriver flash;
    flash.init();
    GroupedSectorDriver driver;
    driver.init(&flash);
    const size_t address = 3 * MockSectorSize + MockPageSize;
    uint8_t page[MockPageSize];
    for (size_t i = 0; i < MockPageSize; i++) {
        page[i] = (uint8_t) i;
    }

    TEST_ASSERT_TRUE(driver.write(address, page, sizeof(page)) == Status::Success);
    uint8_t readData[MockPageSize] = {};
    TEST_ASSERT_TRUE(driver.read(address, readData, sizeof(readData)) == Status::Success);

    TEST_ASSERT_EQUAL_MEMORY(page, readData, sizeof(page));
    TEST_ASSERT_EQUAL_MEMORY(page, flash.buffer.data() + address, sizeof(page));
}

void testGroupedSectorDriverStoresRecordsLargerThanASector(void) {
    MockFlashDriver flash;
    flash.init();
    GroupedSectorDriver driver;
    driver.init(&flash);
    static uint8_t data[3 * MockSectorSize];
    for (size_t i = 0; i < sizeof(data); i++) {
        data[i] = (uint8_t) (i * 7);
    }

    LeveledStorage<GroupedSectorDriver, 0, 2> storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);

    LeveledStorage<GroupedSectorDriver, 0, 2> restarted;
    TEST_ASSERT_TRUE(restarted.init(&driver) == Status::Success);
    static uint8_t readData[3 * MockSectorSize];
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(restarted.read(readData, sizeof(readData), &bytesRead)
        == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(data), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(data, readData, sizeof(data));
}

inline void runGroupedSectorDriverTests(void) {
    RUN_TEST(testGroupedSectorDriverPresentsGroupsOfSectorsAsOneSector);
    RUN_TEST(testGroupedSectorDriverErasesEverySectorInAGroup);
    RUN_TEST(testGroupedSectorDriverReadsAndWritesTheSameAddresses);
    RUN_TEST(testGroupedSectorDriverStoresRecordsLargerThanASector);
}
