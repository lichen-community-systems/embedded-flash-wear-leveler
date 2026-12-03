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

using FaultyDriver = FaultInjectingDriver<TestFlashDriver>;
using FaultyStorage = LeveledStorage<FaultyDriver, TestRegionStartSector, 2>;
using PlainStorage = LeveledStorage<TestFlashDriver, TestRegionStartSector, 2>;

static void fillTestData(uint8_t* data, size_t size, uint8_t seed) {
    for (size_t i = 0; i < size; i++) {
        data[i] = (uint8_t) (seed + i);
    }
}

void testInitFallsBackAfterTornWrite(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;

    FaultyStorage beforePowerLoss;
    TEST_ASSERT_TRUE(beforePowerLoss.init(&driver) == Status::Success);
    static uint8_t good[600];
    fillTestData(good, sizeof(good), 1);
    TEST_ASSERT_TRUE(beforePowerLoss.write(good, sizeof(good)) == Status::Success);

    // Power is lost after the first page of the next record is programmed.
    static uint8_t next[600];
    fillTestData(next, sizeof(next), 99);
    driver.failWritesAfter(1);
    TEST_ASSERT_TRUE(beforePowerLoss.write(next, sizeof(next)) == Status::WriteError);
    driver.writesBeforeFailure = -1;

    FaultyStorage afterPowerLoss;
    TEST_ASSERT_TRUE(afterPowerLoss.init(&driver) == Status::Success);

    static uint8_t readData[600];
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(afterPowerLoss.read(readData, sizeof(readData), &bytesRead)
        == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(good), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(good, readData, sizeof(good));
}

void testWriteAfterTornWriteBecomesActive(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;

    // A full-size record fills its sector, so the torn write starts a new sector.
    FaultyStorage beforePowerLoss;
    TEST_ASSERT_TRUE(beforePowerLoss.init(&driver) == Status::Success);
    static uint8_t first[FaultyStorage::maxDataSize];
    fillTestData(first, sizeof(first), 1);
    TEST_ASSERT_TRUE(beforePowerLoss.write(first, sizeof(first)) == Status::Success);

    static uint8_t torn[FaultyStorage::maxDataSize];
    fillTestData(torn, sizeof(torn), 2);
    driver.failWritesAfter(1);
    TEST_ASSERT_TRUE(beforePowerLoss.write(torn, sizeof(torn)) == Status::WriteError);
    driver.writesBeforeFailure = -1;

    FaultyStorage afterPowerLoss;
    TEST_ASSERT_TRUE(afterPowerLoss.init(&driver) == Status::Success);
    static uint8_t third[FaultyStorage::maxDataSize];
    fillTestData(third, sizeof(third), 3);
    TEST_ASSERT_TRUE(afterPowerLoss.write(third, sizeof(third)) == Status::Success);

    FaultyStorage afterReboot;
    TEST_ASSERT_TRUE(afterReboot.init(&driver) == Status::Success);
    static uint8_t readData[FaultyStorage::maxDataSize];
    TEST_ASSERT_TRUE(afterReboot.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(third, readData, sizeof(third));
}

void testAppendMovesToNewSectorWhenPagesAreNotErased(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    PlainStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);

    uint8_t first[10] = {1};
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);
    size_t firstSector = storage.state.activeSector;

    // The page after the record has an erased header but is not erased.
    size_t nextPageAddress = storage.recordAddress(firstSector, 1);
    TEST_ASSERT_TRUE(clearTestByte(driver, nextPageAddress + 100)
        == Status::Success);

    PlainStorage restarted;
    TEST_ASSERT_TRUE(restarted.init(&driver) == Status::Success);
    uint8_t second[200];
    fillTestData(second, sizeof(second), 2);
    TEST_ASSERT_TRUE(restarted.write(second, sizeof(second)) == Status::Success);
    TEST_ASSERT_TRUE(restarted.state.activeSector != firstSector);

    uint8_t readData[200];
    TEST_ASSERT_TRUE(restarted.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(second, readData, sizeof(second));
}

void testInitReturnsReadError(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;

    FaultyStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    uint8_t data[10] = {1};
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);

    driver.readFailures = 1;
    FaultyStorage restarted;
    TEST_ASSERT_TRUE(restarted.init(&driver) == Status::ReadError);
}

void testWriteAfterFailedInitReturnsNotInitialized(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;

    FaultyStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    uint8_t first[10] = {'A'};
    uint8_t second[10] = {'B'};
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);
    TEST_ASSERT_TRUE(storage.write(second, sizeof(second)) == Status::Success);

    // A write after a failed scan would restart the sequence numbers and roll the data back.
    driver.readFailures = 1;
    FaultyStorage failed;
    TEST_ASSERT_TRUE(failed.init(&driver) == Status::ReadError);
    uint8_t third[10] = {'C'};
    TEST_ASSERT_TRUE(failed.write(third, sizeof(third)) == Status::NotInitialized);

    FaultyStorage restarted;
    TEST_ASSERT_TRUE(restarted.init(&driver) == Status::Success);
    uint8_t readData[10] = {0};
    TEST_ASSERT_TRUE(restarted.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(second, readData, sizeof(second));
}

void testWriteDetectsUnprogrammedRecord(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;

    FaultyStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    uint8_t first[10] = {1};
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);

    // The driver reports success but programs nothing.
    driver.dropWrites = true;
    uint8_t second[10] = {2};
    TEST_ASSERT_TRUE(storage.write(second, sizeof(second)) == Status::VerifyFailed);
    driver.dropWrites = false;

    uint8_t readData[10] = {0};
    TEST_ASSERT_TRUE(storage.read(readData, sizeof(readData), nullptr)
        == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(first, readData, sizeof(first));
}

void testFailedWriteClearsSummaryOfErasedSector(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;

    // Full-size records fill both sectors, so the next write erases the older one.
    FaultyStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    static uint8_t data[FaultyStorage::maxDataSize];
    for (uint8_t i = 0; i < 2; i++) {
        data[0] = i;
        TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    }

    size_t target = RoundRobinSelector::selectSector(storage);
    TEST_ASSERT_TRUE(storage.summaryOf(target).hasRecords);

    data[0] = 2;
    driver.failWritesAfter(0);
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::WriteError);
    TEST_ASSERT_FALSE(storage.summaryOf(target).hasRecords);
}

void testHasNoDamagedNewerRecordWhenEveryRecordIsIntact(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    PlainStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    uint8_t first[10] = {1};
    uint8_t second[10] = {2};
    TEST_ASSERT_TRUE(storage.write(first, sizeof(first)) == Status::Success);
    TEST_ASSERT_TRUE(storage.write(second, sizeof(second)) == Status::Success);

    PlainStorage restarted;
    TEST_ASSERT_TRUE(restarted.init(&driver) == Status::Success);

    TEST_ASSERT_FALSE(restarted.state.hasDamagedNewerRecord);
}

static void writeRecordThenTearTheNext(FaultyDriver& driver) {
    FaultyStorage beforePowerLoss;
    TEST_ASSERT_TRUE(beforePowerLoss.init(&driver) == Status::Success);
    static uint8_t good[600];
    fillTestData(good, sizeof(good), 1);
    TEST_ASSERT_TRUE(beforePowerLoss.write(good, sizeof(good)) == Status::Success);

    // Power is lost after the first page of the next record is programmed.
    static uint8_t next[600];
    fillTestData(next, sizeof(next), 99);
    driver.failWritesAfter(1);
    TEST_ASSERT_TRUE(beforePowerLoss.write(next, sizeof(next)) == Status::WriteError);
    driver.writesBeforeFailure = -1;
}

void testHasDamagedNewerRecordAfterTornWrite(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;
    writeRecordThenTearTheNext(driver);

    FaultyStorage afterPowerLoss;
    TEST_ASSERT_TRUE(afterPowerLoss.init(&driver) == Status::Success);

    TEST_ASSERT_TRUE(afterPowerLoss.state.hasActiveRecord);
    TEST_ASSERT_TRUE(afterPowerLoss.state.hasDamagedNewerRecord);
}

void testHasDamagedNewerRecordWhenNoRecordIsIntact(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    PlainStorage storage;
    TEST_ASSERT_TRUE(storage.init(&driver) == Status::Success);
    uint8_t data[10];
    fillTestData(data, sizeof(data), 1);
    TEST_ASSERT_TRUE(storage.write(data, sizeof(data)) == Status::Success);
    size_t dataAddress = storage.recordAddress(storage.state.activeSector,
        storage.state.activePage) + PlainStorage::headerSize;
    TEST_ASSERT_TRUE(clearTestByte(driver, dataAddress) == Status::Success);

    PlainStorage restarted;
    TEST_ASSERT_TRUE(restarted.init(&driver) == Status::Success);

    TEST_ASSERT_FALSE(restarted.state.hasActiveRecord);
    TEST_ASSERT_TRUE(restarted.state.hasDamagedNewerRecord);
    TEST_ASSERT_TRUE(restarted.read(data, sizeof(data), nullptr)
        == Status::NoData);
}

void testHasNoDamagedNewerRecordAfterNextWrite(void) {
    TestFlashDriver flash;
    initTestFlashDriver(flash);
    FaultyDriver driver;
    driver.flash = &flash;
    writeRecordThenTearTheNext(driver);
    FaultyStorage afterPowerLoss;
    TEST_ASSERT_TRUE(afterPowerLoss.init(&driver) == Status::Success);

    uint8_t third[10] = {3};
    TEST_ASSERT_TRUE(afterPowerLoss.write(third, sizeof(third)) == Status::Success);

    TEST_ASSERT_FALSE(afterPowerLoss.state.hasDamagedNewerRecord);
    FaultyStorage afterReboot;
    TEST_ASSERT_TRUE(afterReboot.init(&driver) == Status::Success);
    TEST_ASSERT_FALSE(afterReboot.state.hasDamagedNewerRecord);
}

inline void runFaultToleranceTests(void) {
    RUN_TEST(testInitFallsBackAfterTornWrite);
    RUN_TEST(testWriteAfterTornWriteBecomesActive);
    RUN_TEST(testAppendMovesToNewSectorWhenPagesAreNotErased);
    RUN_TEST(testInitReturnsReadError);
    RUN_TEST(testWriteAfterFailedInitReturnsNotInitialized);
    RUN_TEST(testWriteDetectsUnprogrammedRecord);
    RUN_TEST(testFailedWriteClearsSummaryOfErasedSector);
    RUN_TEST(testHasNoDamagedNewerRecordWhenEveryRecordIsIntact);
    RUN_TEST(testHasDamagedNewerRecordAfterTornWrite);
    RUN_TEST(testHasDamagedNewerRecordWhenNoRecordIsIntact);
    RUN_TEST(testHasNoDamagedNewerRecordAfterNextWrite);
}
