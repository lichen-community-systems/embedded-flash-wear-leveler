#pragma once

#include "tread.hpp"
#include <cstring>
#include "unity.h"

#include "test-driver-config.hpp"
using namespace Tread;
using EraseCountingTestStorage = EraseCountingStorage<TestFlashDriver>;

void testEraseCountingInitValid(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 8
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);
}

void testEraseCountingInitRejectsZeroSectors(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 0
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::RegionTooSmall);
}

void testEraseCountingWriteRead(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 8
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t testData[50];
    for (int i = 0; i < 50; i++) {
        testData[i] = (uint8_t)(i * 2);
    }

    status = storage.write(testData, sizeof(testData));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, storage.state.writeCount);

    uint8_t readData[50] = {0};
    size_t bytesRead = 0;
    status = storage.read(readData, sizeof(readData), &bytesRead);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(testData), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(testData, readData, sizeof(testData));
}

void testEraseCountingWearDistribution(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 4
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {0};

    // Write 8 times — should distribute evenly across 4 sectors
    for (int i = 0; i < 8; i++) {
        data[0] = (uint8_t) i;
        status = storage.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
    }

    // Each sector should have been written exactly 2 times
    for (int i = 0; i < 4; i++) {
        uint16_t eraseCount;
        status = storage.getSectorEraseCount(TestRegionStartSector + 2 + i, &eraseCount);
        TEST_ASSERT_TRUE(status == Status::Success);
        TEST_ASSERT_EQUAL_UINT(2, eraseCount);
    }
}

void testEraseCountingSequenceTracking(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 4
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {0};
    for (int i = 0; i < 5; i++) {
        status = storage.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
    }

    TEST_ASSERT_EQUAL_UINT(5, storage.state.currentSequence);

    // Re-initialize and verify sequence is recovered from flash
    EraseCountingTestStorage storage2;
    status = storage2.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(5, storage2.state.currentSequence);
}

void testEraseCountingPersistenceAcrossReinit(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage1;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 4
    });

    Status status = storage1.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t logData[20] = {0x10, 0x6D, 0xDA, 0x7A};
    status = storage1.write(logData, sizeof(logData));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Re-initialize
    EraseCountingTestStorage storage2;
    status = storage2.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t readLog[20] = {0};
    status = storage2.read(readLog, sizeof(readLog), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(logData, readLog, sizeof(logData));
}

void testEraseCountingDataTooLarge(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 4
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t largeData[5000] = {0};
    status = storage.write(largeData, sizeof(largeData));
    TEST_ASSERT_TRUE(status == Status::DataSizeOutOfBounds);
}

void testEraseCountingNeverSelectsActiveSector(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    // Craft a state where the active sector (2) has the lowest erase count.
    // Sectors 3, 4, 5 all have eraseCount=2.
    // Sector 2 is active (highest sequenceNum) but eraseCount=1.
    // Without the fix, selectSector picks sector 2 because 1 < 2,
    // before sequence number tie-breaking is ever reached.
    const size_t sectorSize = TestFlashDriver::Geometry.sectorSize;
    uint8_t data[4] = {1, 2, 3, 4};
    uint8_t page[TestFlashDriver::Geometry.pageSize];

    for (int i = 3; i <= 5; i++) {
        SectorHeader h = {};
        h.magic = SECTOR_MAGIC;
        h.eraseCount = 2;
        h.dataLength = 4;
        h.sequenceNum = i - 2;  // seq 1, 2, 3
        h.checksum = calculateCRC32(data, 4);
        memset(page, 0xFF, sizeof(page));
        memcpy(page, &h, sizeof(SectorHeader));
        memcpy(page + sizeof(SectorHeader), data, 4);
        driver.write((TestRegionStartSector + i) * sectorSize, page, sizeof(page));
    }

    SectorHeader active = {};
    active.magic = SECTOR_MAGIC;
    active.eraseCount = 1;   // lowest erase count — wins without the fix
    active.dataLength = 4;
    active.sequenceNum = 10;  // highest seq — identified as active on init
    active.checksum = calculateCRC32(data, 4);
    memset(page, 0xFF, sizeof(page));
    memcpy(page, &active, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), data, 4);
    driver.write((TestRegionStartSector + 2) * sectorSize, page, sizeof(page));

    EraseCountingTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector + 2,
        .numSectors = 4
    });
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(TestRegionStartSector + 2, storage.state.activeSector);  // confirm sector 2 is active

    // Without fix: returns 2 (lowest eraseCount wins outright)
    // With fix: returns one of 3, 4, 5
    uint32_t next = storage.selectSector();
    TEST_ASSERT_NOT_EQUAL(TestRegionStartSector + 2, next);
}

inline void runEraseCountingTests(void) {
    RUN_TEST(testEraseCountingInitValid);
    RUN_TEST(testEraseCountingInitRejectsZeroSectors);
    RUN_TEST(testEraseCountingWriteRead);
    RUN_TEST(testEraseCountingWearDistribution);
    RUN_TEST(testEraseCountingSequenceTracking);
    RUN_TEST(testEraseCountingPersistenceAcrossReinit);
    RUN_TEST(testEraseCountingDataTooLarge);
    RUN_TEST(testEraseCountingNeverSelectsActiveSector);
}
