#pragma once

#include "tread.hpp"
#include <cstring>
#include "unity.h"

#include "test-driver-config.hpp"
using namespace Tread;

static constexpr size_t CustomStartSector = TestRegionStartSector + 8;
static constexpr size_t CustomNumSectors = 4;

// A custom sector selector that repairs empty or corrupt sectors first,
// then overwrites the oldest data.
struct OldestDataSelector {
    static constexpr size_t NoSector = SIZE_MAX;

    template<typename TStorage>
    static size_t selectSector(const TStorage& storage) {
        size_t repairable = firstRepairableSector(storage);

        if (repairable != NoSector) {
            return repairable;
        }

        return oldestDataSector(storage);
    }

    template<typename TStorage>
    static size_t firstRepairableSector(const TStorage& storage) {
        size_t start = storage.partition.startSector;

        for (size_t i = 0; i < storage.partition.numSectors; i++) {
            size_t sector = start + i;
            if (sector == storage.state.activeSector) {
                continue;
            }

            if (!storage.sectorCache[i].isValid(storage.maxDataSize)) {
                return sector;
            }
        }

        return NoSector;
    }

    template<typename TStorage>
    static size_t oldestDataSector(const TStorage& storage) {
        size_t start = storage.partition.startSector;
        size_t best = start;
        uint32_t oldestSeq = 0;
        bool found = false;

        for (size_t i = 0; i < storage.partition.numSectors; i++) {
            size_t sector = start + i;
            if (sector == storage.state.activeSector) {
                continue;
            }

            const SectorHeader& header = storage.sectorCache[i];
            // Subtraction handles sequence wraparound.
            bool isOlder = ((int32_t) (oldestSeq - header.sequenceNum)) > 0;
            if (!found || isOlder) {
                oldestSeq = header.sequenceNum;
                best = sector;
                found = true;
            }
        }

        return best;
    }
};

using CustomSelectorStorage = LeveledStorage<TestFlashDriver,
    CustomStartSector, CustomNumSectors, OldestDataSelector>;

void testSelectorRepairsEmptySectorsFirst(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    CustomSelectorStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t data[4] = {1, 2, 3, 4};

    // The active sector defaults to the first sector, so the first
    // write should repair the second, then the first, then the remaining two.
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 1, storage.state.activeSector);

    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 0, storage.state.activeSector);

    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 2, storage.state.activeSector);

    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 3, storage.state.activeSector);
}

void testSelectorOverwritesOldestData(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    CustomSelectorStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t data[4] = {0};
    for (int i = 0; i < 4; i++) {
        data[0] = (uint8_t) i;
        TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    }

    // All sectors now hold valid data, so the oldest (written first,
    // at CustomStartSector + 1) is overwritten next.
    data[0] = 0xAB;
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(CustomStartSector + 1, storage.state.activeSector);

    uint16_t eraseCount = 0;
    Status status = storage.getSectorEraseCount(CustomStartSector + 1,
        &eraseCount);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(2, eraseCount);

    // The most recent write is readable.
    uint8_t readData[4] = {0};
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData),
        &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(4, bytesRead);
    TEST_ASSERT_EQUAL_UINT8(0xAB, readData[0]);
}

inline void runSelectorTests(void) {
    RUN_TEST(testSelectorRepairsEmptySectorsFirst);
    RUN_TEST(testSelectorOverwritesOldestData);
}
