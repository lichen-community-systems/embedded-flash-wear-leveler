#pragma once

#include "tread.hpp"
#include <cstring>
#include "unity.h"

#include "test-driver-config.hpp"
using namespace Tread;
using RoundRobinTestStorage = RoundRobinStorage<TestFlashDriver>;

void testRoundRobinInitValid(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::Success);
}

void testRoundRobinInitRejectsSingleSector(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 1
    });
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::RegionTooSmall);
}

void testRoundRobinWriteRead(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::Success);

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
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    // First write: active is sector 0, so write goes to sector 1
    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(TestRegionStartSector + 1, storage.state.activeSector);

    // Second write: active is 1, so write goes to sector 0
    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(TestRegionStartSector + 0, storage.state.activeSector);

    // Third write: active is 0, back to sector 1
    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(TestRegionStartSector + 1, storage.state.activeSector);

    // Verify erase counts are balanced (sector 1 has one more write)
    uint16_t eraseCount = 0;
    status = storage.getSectorEraseCount(TestRegionStartSector + 0, &eraseCount);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, eraseCount);

    status = storage.getSectorEraseCount(TestRegionStartSector + 1, &eraseCount);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(2, eraseCount);
}

void testRoundRobinDataTooLarge(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });
    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t largeData[5000] = {0};
    status = storage.write(largeData, sizeof(largeData));
    TEST_ASSERT_TRUE(status == Status::DataSizeOutOfBounds);
}

void testRoundRobinEmptyFlashReadFails(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });
    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t buffer[100];
    status = storage.read(buffer, sizeof(buffer), nullptr);
    TEST_ASSERT_TRUE(status == Status::InvalidHeader);
    TEST_ASSERT_EQUAL_UINT(0, storage.state.currentSequence);
}

void testRoundRobinPersistenceAcrossReinit(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage1;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });

    Status status = storage1.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t calData[20] = {0xCA, 0x1B, 0xDA, 0x7A};
    status = storage1.write(calData, sizeof(calData));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Re-initialize (simulating power cycle)
    RoundRobinTestStorage storage2;
    status = storage2.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t readCal[20] = {0};
    status = storage2.read(readCal, sizeof(readCal), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(calData, readCal, sizeof(calData));
}

void testRoundRobinMultipleSectors(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 4
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {0};
    // With 4 sectors, writes should cycle through all of them
    for (int i = 0; i < 8; i++) {
        data[0] = (uint8_t)i;
        status = storage.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
    }

    // Each sector should have been erased exactly 2 times
    for (int i = 0; i < 4; i++) {
        uint16_t eraseCount;
        Status status = storage.getSectorEraseCount(TestRegionStartSector + i, &eraseCount);
        TEST_ASSERT_TRUE(status == Status::Success);
        TEST_ASSERT_EQUAL_UINT(2, eraseCount);
    }
}

void testRoundRobinChecksumValidation(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });

    Status status = storage.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[100];
    for (int i = 0; i < 100; i++) {
        data[i] = (uint8_t) i;
    }

    status = storage.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Read back and verify integrity
    uint8_t readData[100];
    status = storage.read(readData, sizeof(readData), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(data, readData, sizeof(data));
}

void testRoundRobinWriteDataSpanningMultiplePages(void) {
    // Data size is 300 bytes, larger than one page.
    // The first page holds 240 bytes of data,
    // which leaves a 60-byte remainder.
    TestFlashDriver driver;
    initTestFlashDriver(driver);
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::Success);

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

    // Manually write two sector headers simulating a wraparound:
    //   Sector 0: seq = 0xFFFFFFFF  (last write before wraparound)
    //   Sector 1: seq = 0x00000001  (first write after wraparound — the newer one)
    const size_t sectorSize = TestFlashDriver::Geometry.sectorSize;

    SectorHeader oldHeader = {};
    oldHeader.magic       = SECTOR_MAGIC;
    oldHeader.eraseCount  = 5;
    oldHeader.dataLength  = 4;
    oldHeader.sequenceNum = 0xFFFFFFFF;
    uint8_t oldData[4]    = {0xAA, 0xBB, 0xCC, 0xDD};
    oldHeader.checksum    = calculateCRC32(oldData, 4);

    SectorHeader newHeader = {};
    newHeader.magic       = SECTOR_MAGIC;
    newHeader.eraseCount  = 5;
    newHeader.dataLength  = 4;
    newHeader.sequenceNum = 0x00000001;
    uint8_t newData[4]    = {0x11, 0x22, 0x33, 0x44};
    newHeader.checksum    = calculateCRC32(newData, 4);

    // Write both headers + their data directly into flash.
    uint8_t page[TestFlashDriver::Geometry.pageSize];
    memset(page, 0xFF, sizeof(page));
    memcpy(page, &oldHeader, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), oldData, 4);
    driver.write(TestRegionStartAddress + 0 * sectorSize, page, sizeof(page));

    memset(page, 0xFF, sizeof(page));
    memcpy(page, &newHeader, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), newData, 4);
    driver.write(TestRegionStartAddress + 1 * sectorSize, page, sizeof(page));

    // Init should identify sector 1 (seq=1 post-wrap) as the active sector.
    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {
        .startSector = TestRegionStartSector,
        .numSectors = 2
    });
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::Success);

    // Without the fix, findActiveSector picks sector 0 (0xFFFFFFFF > 0x1).
    // With the fix it correctly picks sector 1.
    TEST_ASSERT_EQUAL_UINT(TestRegionStartSector + 1, storage.state.activeSector);

    uint8_t readData[4] = {0};
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(storage.read(readData, 4, &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(newData, readData, 4);
}

void testRoundRobinEraseCountSaturatesAtMax(void) {
    TestFlashDriver driver;
    initTestFlashDriver(driver);

    // Inject a sector already at the maximum count
    const size_t sectorSize = TestFlashDriver::Geometry.sectorSize;
    uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};
    uint8_t page[TestFlashDriver::Geometry.pageSize];

    SectorHeader h = {};
    h.magic = SECTOR_MAGIC;
    h.eraseCount = 0xFFFF;
    h.dataLength = 4;
    h.sequenceNum = 1;
    h.checksum = calculateCRC32(data, 4);

    memset(page, 0xFF, sizeof(page));
    memcpy(page, &h, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), data, 4);
    driver.write(TestRegionStartAddress + 0 * sectorSize, page, sizeof(page));

    RoundRobinTestStorage storage;
    auto p = Partition::forRegion(TestFlashDriver::Geometry, {.startSector = TestRegionStartSector, .numSectors = 2});
    TEST_ASSERT_TRUE(storage.init(&driver, p) == Status::Success);

    // Force a write to sector 0 by making it the active sector
    // and having selectSector return sector 0's neighbour, then writing again
    uint8_t writeData[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    storage.write(writeData, sizeof(writeData));  // writes to sector 1
    storage.write(writeData, sizeof(writeData));  // writes back to sector 0

    // Sector 0's count must have saturated, not wrapped to 0
    uint16_t eraseCount = 0;
    Status status = storage.getSectorEraseCount(TestRegionStartSector + 0, &eraseCount);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(0xFFFF, eraseCount);
}

inline void runRoundRobinTests(void) {
    RUN_TEST(testRoundRobinInitValid);
    RUN_TEST(testRoundRobinInitRejectsSingleSector);
    RUN_TEST(testRoundRobinWriteRead);
    RUN_TEST(testRoundRobinAlternation);
    RUN_TEST(testRoundRobinDataTooLarge);
    RUN_TEST(testRoundRobinEmptyFlashReadFails);
    RUN_TEST(testRoundRobinPersistenceAcrossReinit);
    RUN_TEST(testRoundRobinMultipleSectors);
    RUN_TEST(testRoundRobinChecksumValidation);
    RUN_TEST(testRoundRobinWriteDataSpanningMultiplePages);
    RUN_TEST(testRoundRobinSequenceNumberWraparoundRecovery);
    RUN_TEST(testRoundRobinEraseCountSaturatesAtMax);
}
