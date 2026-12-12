// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include "tread.hpp"
#include <cstring>
#include "unity.h"

#include "test-driver-config.hpp"
#include "test-helpers.hpp"
#include "fault-injecting-driver.hpp"
using namespace Tread;

static constexpr size_t RRStartSector = TestRegionStartSector;

using RoundRobin2 = LeveledStorage<TestFlashDriver, RRStartSector, 2, RoundRobinSelector>;
using RoundRobin4 = LeveledStorage<TestFlashDriver, RRStartSector, 4, RoundRobinSelector>;

void testRoundRobinInitValid(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
}

void testRoundRobinWriteRead(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t testData[100];
    for (int i = 0; i < 100; i++) {
        testData[i] = (uint8_t) i;
    }

    Status status = storage.write(testData, sizeof(testData));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, storage.state.writeCount);

    uint8_t readData[100] = {0};
    size_t bytesRead = 0;

    status = storage.read(readData, sizeof(readData), &bytesRead);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(testData), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(testData, readData, sizeof(testData));
}

void testRoundRobinAlternation(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;

    Status status = storage.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    // A full-size record fills a sector, so every write moves to the other sector.
    static uint8_t data[RoundRobin2::maxDataSize];

    // First write: there is no active record, so the write goes to the sector after the first.
    data[0] = 1;
    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(RRStartSector + 1, storage.state.activeSector);

    data[0] = 2;
    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(RRStartSector + 0, storage.state.activeSector);

    data[0] = 3;
    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(RRStartSector + 1, storage.state.activeSector);

    TEST_ASSERT_EQUAL_UINT(3, storage.state.eraseCount);
}

void testRoundRobinDataTooLarge(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    Status status = storage.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    static uint8_t largeData[RoundRobin2::maxDataSize + 1] = {0};
    status = storage.write(largeData, sizeof(largeData));
    TEST_ASSERT_TRUE(status == Status::DataSizeOutOfBounds);
}

void testRoundRobinEmptyFlashReadFails(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    Status status = storage.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t buffer[100];
    status = storage.read(buffer, sizeof(buffer), nullptr);
    TEST_ASSERT_TRUE(status == Status::NoData);
    TEST_ASSERT_FALSE(storage.state.hasActiveRecord);
}

void testRoundRobinPersistenceAcrossReinit(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage1;

    Status status = storage1.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t calData[20] = {0xCA, 0x1B, 0xDA, 0x7A};
    status = storage1.write(calData, sizeof(calData));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Re-initialize (simulating power cycle)
    RoundRobin2 storage2;
    status = storage2.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t readCal[20] = {0};
    status = storage2.read(readCal, sizeof(readCal), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(calData, readCal, sizeof(calData));
}

void testRoundRobinMultipleSectors(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin4 storage;

    Status status = storage.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    // Full-size records cycle through all four sectors.
    static uint8_t data[RoundRobin4::maxDataSize];
    for (size_t i = 0; i < 8; i++) {
        data[0] = (uint8_t) i;
        status = storage.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
        TEST_ASSERT_EQUAL_UINT(RRStartSector + (i + 1) % 4,
            storage.state.activeSector);
    }

    TEST_ASSERT_EQUAL_UINT(8, storage.state.eraseCount);
}

void testRoundRobinChecksumValidation(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;

    Status status = storage.init(&driver);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[100];
    for (int i = 0; i < 100; i++) {
        data[i] = (uint8_t) i;
    }

    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);

    size_t payloadAddress = storage.dataAddress(storage.state.activeSector,
        storage.state.activePage);
    TEST_ASSERT_TRUE(clearTestByte(driver, payloadAddress + 10)
        == Status::Success);

    uint8_t readData[100];
    status = storage.read(readData, sizeof(readData), nullptr);
    TEST_ASSERT_TRUE(status == Status::ChecksumMismatch);
}

void testRoundRobinWriteDataSpanningMultiplePages(void) {
    // Data size is 300 bytes, larger than one page.
    // The first page contains 236 bytes of data,
    // which leaves a 64-byte remainder.
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t writeData[300];
    uint8_t readData[300] = {0};
    for (int i = 0; i < 300; i++) writeData[i] = (uint8_t)i;

    TEST_ASSERT_TRUE(storage.write(writeData, sizeof(writeData)) == Status::Success);

    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(300, bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(writeData, readData, 300);
}

void testRoundRobinSequenceNumberWraparoundRecovery(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    // Sector 0 contains the last record before the sequence number wraps around.
    // Sector 1 contains the first record after it, which is the newer one.
    uint8_t oldData[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    uint8_t newData[4] = {0x11, 0x22, 0x33, 0x44};
    TEST_ASSERT_TRUE(programTestRecord(driver, RRStartSector + 0, 0,
        0xFFFFFFFF, oldData, sizeof(oldData)) == Status::Success);
    TEST_ASSERT_TRUE(programTestRecord(driver, RRStartSector + 1, 0,
        0x00000001, newData, sizeof(newData)) == Status::Success);

    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(RRStartSector + 1, storage.state.activeSector);
    TEST_ASSERT_EQUAL_UINT32(2, storage.state.nextSequence);

    uint8_t readData[4] = {0};
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(storage.read(readData, 4, &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(newData, readData, 4);
}

void testRoundRobinSummariesMatchFlashAfterWrites(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin4 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    static uint8_t data[1000] = {0};
    for (size_t i = 0; i < 24; i++) {
        data[0] = (uint8_t) i;
        size_t size = 100 + (i * 150) % 900;
        TEST_ASSERT_TRUE(storage.write(data, size) == Status::Success);
    }

    // A fresh scan of the flash must produce the same summaries and state.
    RoundRobin4 rescanned;
    TEST_ASSERT_TRUE(rescanned.init(&driver) == Status::Success);

    for (size_t i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL(storage.sectors[i].hasRecords,
            rescanned.sectors[i].hasRecords);
        TEST_ASSERT_EQUAL_UINT32(storage.sectors[i].newestSequence,
            rescanned.sectors[i].newestSequence);
        TEST_ASSERT_EQUAL_UINT(storage.sectors[i].nextFreePage,
            rescanned.sectors[i].nextFreePage);
    }

    TEST_ASSERT_EQUAL_UINT(storage.state.activeSector,
        rescanned.state.activeSector);
    TEST_ASSERT_EQUAL_UINT(storage.state.activePage,
        rescanned.state.activePage);
    TEST_ASSERT_EQUAL_UINT32(storage.state.nextSequence,
        rescanned.state.nextSequence);
}

void testRoundRobinSmallWritesAppendToActiveSector(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t first[10] = {1};
    uint8_t second[10] = {2};
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);
    size_t firstSector = storage.state.activeSector;
    TEST_ASSERT_TRUE(storage.write(second, sizeof(second)) == Status::Success);

    TEST_ASSERT_EQUAL_UINT(firstSector, storage.state.activeSector);
    TEST_ASSERT_EQUAL_UINT(1, storage.state.eraseCount);

    uint8_t readData[10] = {0};
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), nullptr) == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(second, readData, sizeof(second));
}

void testRoundRobinReadBeforeInitReturnsNotInitialized(void) {
    RoundRobin2 storage;
    uint8_t buffer[10];
    size_t bytesRead = 99;

    TEST_ASSERT_TRUE(storage.read(buffer, sizeof(buffer), &bytesRead)
        == Status::NotInitialized);
    TEST_ASSERT_EQUAL_UINT(0, bytesRead);
}

void testRoundRobinReadIntoSmallBufferReturnsBufferTooSmall(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t data[100] = {1};
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);

    uint8_t readData[50];
    size_t bytesRead = 99;
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), &bytesRead)
        == Status::BufferTooSmall);
    TEST_ASSERT_EQUAL_UINT(0, bytesRead);
    TEST_ASSERT_EQUAL_UINT32(sizeof(data), storage.state.activeRecord.length);
}

void testRoundRobinUnchangedDataIsNotRewritten(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t data[100] = {1, 2, 3};
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    size_t activePage = storage.state.activePage;
    uint32_t sequence = storage.state.activeRecord.sequence;

    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, storage.state.writeCount);
    TEST_ASSERT_EQUAL_UINT(activePage, storage.state.activePage);
    TEST_ASSERT_EQUAL_UINT32(sequence, storage.state.activeRecord.sequence);
}

void testRoundRobinLargeRecordUsesThreeDriverWrites(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultInjectingDriver<TestFlashDriver> driver;
    driver.flash = &flash;
    LeveledStorage<FaultInjectingDriver<TestFlashDriver>, RRStartSector, 2>
        storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    // The record needs a first page, a run of full pages, and a partial last page.
    static uint8_t data[4000];
    for (size_t i = 0; i < sizeof(data); i++) {
        data[i] = (uint8_t) i;
    }

    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    TEST_ASSERT_EQUAL_INT(3, driver.writeCalls);
    TEST_ASSERT_EQUAL_INT(1, driver.eraseCalls);

    static uint8_t readData[4000];
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(data, readData, sizeof(data));
}

struct ConstantTestData {
    uint8_t bytes[600];
};

constexpr ConstantTestData makeConstantTestData() {
    ConstantTestData data = {};

    for (size_t i = 0; i < sizeof(data.bytes); i++) {
        data.bytes[i] = (uint8_t) (i * 7 + 3);
    }

    return data;
}

// On microcontrollers, constant data is stored in flash. The record includes a full page that the library passes to the driver directly.
static constexpr ConstantTestData constantTestData = makeConstantTestData();

void testRoundRobinWriteFromConstantData(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    TEST_ASSERT_TRUE(storage.write(constantTestData.bytes,
        sizeof(constantTestData.bytes)) == Status::Success);

    uint8_t readData[sizeof(constantTestData.bytes)];
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(constantTestData.bytes, readData,
        sizeof(readData));
}

void testRoundRobinReinitAfterEraseClearsState(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t data[10] = {1};
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);

    initTestFlashDriver(driver);
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    TEST_ASSERT_FALSE(storage.state.hasActiveRecord);
    TEST_ASSERT_EQUAL_UINT32(1, storage.state.nextSequence);
    TEST_ASSERT_EQUAL_UINT(0, storage.state.writeCount);

    for (size_t i = 0; i < 2; i++) {
        TEST_ASSERT_FALSE(storage.sectors[i].hasRecords);
    }
}

void testRoundRobinDataAddressLocatesTheActiveRecordsData(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobin2 storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    uint8_t first[10] = {1};
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);
    uint8_t second[10] = {2, 3, 4};
    TEST_ASSERT_TRUE(storage.write(second, sizeof(second)) == Status::Success);

    size_t address = storage.dataAddress(storage.state.activeSector,
        storage.state.activePage);

    uint8_t stored[10];
    TEST_ASSERT_TRUE(driver.read(address, stored, sizeof(stored))
        == Status::Success);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(second, stored, sizeof(second));
}

inline void runRoundRobinTests(void) {
    RUN_TEST(testRoundRobinInitValid);
    RUN_TEST(testRoundRobinWriteRead);
    RUN_TEST(testRoundRobinAlternation);
    RUN_TEST(testRoundRobinDataTooLarge);
    RUN_TEST(testRoundRobinEmptyFlashReadFails);
    RUN_TEST(testRoundRobinPersistenceAcrossReinit);
    RUN_TEST(testRoundRobinMultipleSectors);
    RUN_TEST(testRoundRobinChecksumValidation);
    RUN_TEST(testRoundRobinWriteDataSpanningMultiplePages);
    RUN_TEST(testRoundRobinSequenceNumberWraparoundRecovery);
    RUN_TEST(testRoundRobinSummariesMatchFlashAfterWrites);
    RUN_TEST(testRoundRobinSmallWritesAppendToActiveSector);
    RUN_TEST(testRoundRobinReadBeforeInitReturnsNotInitialized);
    RUN_TEST(testRoundRobinReadIntoSmallBufferReturnsBufferTooSmall);
    RUN_TEST(testRoundRobinUnchangedDataIsNotRewritten);
    RUN_TEST(testRoundRobinLargeRecordUsesThreeDriverWrites);
    RUN_TEST(testRoundRobinWriteFromConstantData);
    RUN_TEST(testRoundRobinReinitAfterEraseClearsState);
    RUN_TEST(testRoundRobinDataAddressLocatesTheActiveRecordsData);
}
