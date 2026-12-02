// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include "tread.hpp"
#include <cstring>
#include "unity.h"

#include "test-driver-config.hpp"
#include "oldest-data-selector.hpp"
using namespace Tread;

static constexpr size_t CustomStartSector = TestRegionStartSector + 8;
static constexpr size_t CustomNumSectors = 4;

using CustomSelectorStorage = LeveledStorage<TestFlashDriver,
    CustomStartSector, CustomNumSectors, OldestDataSelector>;

void testSelectorRepairsEmptySectorsFirst(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    CustomSelectorStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    // A full-size record fills a sector, so every write consults the selector.
    static uint8_t data[CustomSelectorStorage::maxDataSize];

    // The active sector defaults to the first sector, so the first
    // write should repair the second, then the first, then the remaining two.
    data[0] = 1;
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 1, storage.state.activeSector);

    data[0] = 2;
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 0, storage.state.activeSector);

    data[0] = 3;
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 2, storage.state.activeSector);

    data[0] = 4;
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 3, storage.state.activeSector);
}

void testSelectorOverwritesOldestData(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    CustomSelectorStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    static uint8_t data[CustomSelectorStorage::maxDataSize];
    for (int i = 0; i < 4; i++) {
        data[0] = (uint8_t) i;
        TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    }

    // All sectors now contain records, so the oldest (written first,
    // at CustomStartSector + 1) is overwritten next.
    data[0] = 0xAB;
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 1, storage.state.activeSector);
    TEST_ASSERT_EQUAL_UINT(5, storage.state.eraseCount);

    // The most recent write is readable.
    static uint8_t readData[CustomSelectorStorage::maxDataSize];
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData),
        &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(data), bytesRead);
    TEST_ASSERT_EQUAL_UINT8(0xAB, readData[0]);
}

// A faulty selector that returns the sector after the end of the partition.
struct PastEndSelector {
    template<typename TStorage>
    static size_t selectSector(const TStorage& storage) {
        return storage.partition.startSector + storage.partition.numSectors;
    }
};

void testSelectorOutsidePartitionIsRejected(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    LeveledStorage<TestFlashDriver, CustomStartSector, CustomNumSectors,
        PastEndSelector> storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t data[10] = {1};
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data))
        == Status::InvalidArgument);

    // The sector after the partition is untouched.
    size_t pastEnd = (CustomStartSector + CustomNumSectors)
        * TestFlashDriver::Geometry.sectorSize;
    RecordHeader header;
    TEST_ASSERT_TRUE(driver.read(pastEnd, (uint8_t*) &header, sizeof(header))
        == Status::Success);
    TEST_ASSERT_TRUE(header.isErased());
}

// A faulty selector that always returns the active sector.
struct ActiveSectorSelector {
    template<typename TStorage>
    static size_t selectSector(const TStorage& storage) {
        return storage.state.activeSector;
    }
};

void testSelectorReturningActiveSectorIsRejected(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    LeveledStorage<TestFlashDriver, CustomStartSector, CustomNumSectors,
        ActiveSectorSelector> storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    // Before the first write, the active sector contains no data and may be selected.
    static uint8_t first[CustomSelectorStorage::maxDataSize];
    first[0] = 1;
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);

    // The first record fills its sector, so the next write needs a new sector.
    static uint8_t second[CustomSelectorStorage::maxDataSize];
    second[0] = 2;
    TEST_ASSERT_TRUE(storage.write(second, sizeof(second))
        == Status::InvalidArgument);

    static uint8_t readData[CustomSelectorStorage::maxDataSize];
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(first, readData, sizeof(first));
}

inline void runSelectorTests(void) {
    RUN_TEST(testSelectorRepairsEmptySectorsFirst);
    RUN_TEST(testSelectorOverwritesOldestData);
    RUN_TEST(testSelectorOutsidePartitionIsRejected);
    RUN_TEST(testSelectorReturningActiveSectorIsRejected);
}
