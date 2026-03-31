#include "round-robin-storage.hpp"
#include "erase-counting-storage.hpp"
#include "mock-flash-driver.hpp"
#include <cstring>

// Unity requires these even if empty
extern "C" {
    #include "unity.h"

    void setUp(void) {

    }

    void tearDown(void) {

    }
}

using TestFlashDriver = MockFlashDriver<262144>;
using RoundRobinTestStorage = RoundRobinStorage<TestFlashDriver>;
using EraseCountingTestStorage = EraseCountingStorage<TestFlashDriver>;

// =============================================================================
// Cold Leveling Tests
// =============================================================================

void test_cold_init_valid(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 2
    });
    TEST_ASSERT_TRUE(cold.init(&driver, p) == Status::Success);
}

void test_cold_init_rejects_single_sector(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 1
    });
    TEST_ASSERT_TRUE(cold.init(&driver, p) == Status::RegionTooSmall);
}

void test_cold_write_read(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 2
    });
    TEST_ASSERT_TRUE(cold.init(&driver, p) == Status::Success);

    uint8_t testData[100];
    for (int i = 0; i < 100; i++) {
        testData[i] = (uint8_t) i;
    }

    Status status = cold.write(testData, sizeof(testData));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, cold.state.writeCount);

    uint8_t readData[100] = {0};
    size_t bytesRead = 0;

    status = cold.read(readData, sizeof(readData), &bytesRead);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(testData), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(testData, readData, sizeof(testData));
}

void test_cold_alternation(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 2
    });

    Status status = cold.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

    // First write: active is sector 0, so write goes to sector 1
    status = cold.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, cold.state.activeSector);

    // Second write: active is 1, so write goes to sector 0
    status = cold.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(0, cold.state.activeSector);

    // Third write: active is 0, back to sector 1
    status = cold.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, cold.state.activeSector);

    // Verify erase counts are balanced (sector 1 has one more write)
    TEST_ASSERT_EQUAL_UINT(1, cold.getSectorEraseCount(0));
    TEST_ASSERT_EQUAL_UINT(2, cold.getSectorEraseCount(1));
}

void test_cold_data_too_large(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({0, 2});
    Status status = cold.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t largeData[5000] = {0};
    status = cold.write(largeData, sizeof(largeData));
    TEST_ASSERT_TRUE(status == Status::DataSizeOutOfBounds);
}

void test_cold_empty_flash_read_fails(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({0, 2});
    Status status = cold.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t buffer[100];
    status = cold.read(buffer, sizeof(buffer), nullptr);
    TEST_ASSERT_TRUE(status == Status::InvalidHeader);
    TEST_ASSERT_EQUAL_UINT(0, cold.state.currentSequence);
}

// =============================================================================
// Hot Leveling Tests
// =============================================================================

void test_hot_init_valid(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 8
    });

    Status status = hot.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);
}

void test_hot_init_rejects_zero_sectors(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 0
    });

    Status status = hot.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::RegionTooSmall);
}

void test_hot_write_read(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 8
    });

    Status status = hot.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t testData[50];
    for (int i = 0; i < 50; i++) {
        testData[i] = (uint8_t)(i * 2);
    }

    status = hot.write(testData, sizeof(testData));
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(1, hot.state.writeCount);

    uint8_t readData[50] = {0};
    size_t bytesRead = 0;
    status = hot.read(readData, sizeof(readData), &bytesRead);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(sizeof(testData), bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(testData, readData, sizeof(testData));
}

void test_hot_wear_distribution(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 4
    });

    Status status = hot.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {0};

    // Write 8 times — should distribute evenly across 4 sectors
    for (int i = 0; i < 8; i++) {
        data[0] = (uint8_t) i;
        status = hot.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
    }

    // Each sector should have been written exactly 2 times
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_UINT(2, hot.getSectorEraseCount(2 + i));
    }
}

void test_hot_sequence_tracking(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 4
    });

    Status status = hot.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {0};
    for (int i = 0; i < 5; i++) {
        status = hot.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
    }

    TEST_ASSERT_EQUAL_UINT(5, hot.state.currentSequence);

    // Re-initialize and verify sequence is recovered from flash
    EraseCountingTestStorage hot2;
    status = hot2.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_UINT(5, hot2.state.currentSequence);
}

// =============================================================================
// Persistence Tests
// =============================================================================

void test_cold_persistence_across_reinit(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold1;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 2
    });

    Status status = cold1.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t calData[20] = {0xCA, 0x1B, 0xDA, 0x7A};
    status = cold1.write(calData, sizeof(calData));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Re-initialize (simulating power cycle)
    RoundRobinTestStorage cold2;
    status = cold2.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t readCal[20] = {0};
    status = cold2.read(readCal, sizeof(readCal), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(calData, readCal, sizeof(calData));
}

void test_hot_persistence_across_reinit(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot1;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 4
    });

    Status status = hot1.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t logData[20] = {0x10, 0x6D, 0xDA, 0x7A};
    status = hot1.write(logData, sizeof(logData));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Re-initialize
    EraseCountingTestStorage hot2;
    status = hot2.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t readLog[20] = {0};
    status = hot2.read(readLog, sizeof(readLog), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(logData, readLog, sizeof(logData));
}

void test_checksum_validation(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 2
    });

    Status status = cold.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[100];
    for (int i = 0; i < 100; i++) {
        data[i] = (uint8_t) i;
    }

    status = cold.write(data, sizeof(data));
    TEST_ASSERT_TRUE(status == Status::Success);

    // Read back and verify integrity
    uint8_t readData[100];
    status = cold.read(readData, sizeof(readData), nullptr);
    TEST_ASSERT_TRUE(status == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(data, readData, sizeof(data));
}

void test_hot_data_too_large(void) {
    TestFlashDriver driver;
    driver.init();
    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 2,
        .numSectors = 4
    });

    Status status = hot.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t largeData[5000] = {0};
    status = hot.write(largeData, sizeof(largeData));
    TEST_ASSERT_TRUE(status == Status::DataSizeOutOfBounds);
}

void test_cold_round_robin_multiple_sectors(void) {
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({
        .startSector = 0,
        .numSectors = 4
    });

    Status status = cold.init(&driver, p);
    TEST_ASSERT_TRUE(status == Status::Success);

    uint8_t data[10] = {0};
    // With 4 sectors, writes should cycle through all of them
    for (int i = 0; i < 8; i++) {
        data[0] = (uint8_t)i;
        status = cold.write(data, sizeof(data));
        TEST_ASSERT_TRUE(status == Status::Success);
    }

    // Each sector should have been erased exactly 2 times
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_UINT(2, cold.getSectorEraseCount(i));
    }
}

void test_write_data_spanning_multiple_pages(void) {
    // Data size is 300 bytes, larger than one page.
    // The first page holds 240 bytes of data,
    // which leaves a 60-byte remainder.
    TestFlashDriver driver;
    driver.init();
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({.startSector = 0, .numSectors = 2});
    TEST_ASSERT_TRUE(cold.init(&driver, p) == Status::Success);

    uint8_t writeData[300];
    uint8_t readData[300] = {0};
    for (int i = 0; i < 300; i++) writeData[i] = (uint8_t)i;

    TEST_ASSERT_TRUE(cold.write(writeData, sizeof(writeData)) == Status::Success);

    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(cold.read(readData, sizeof(readData), &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(300, bytesRead);
    TEST_ASSERT_EQUAL_MEMORY(writeData, readData, 300);
}

void test_sequence_number_wraparound_recovery(void) {
    TestFlashDriver driver;
    driver.init();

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
    driver.write(0 * sectorSize, page, sizeof(page));

    memset(page, 0xFF, sizeof(page));
    memcpy(page, &newHeader, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), newData, 4);
    driver.write(1 * sectorSize, page, sizeof(page));

    // Init should identify sector 1 (seq=1 post-wrap) as the active sector.
    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({.startSector = 0, .numSectors = 2});
    TEST_ASSERT_TRUE(cold.init(&driver, p) == Status::Success);

    // Without the fix, findActiveSector picks sector 0 (0xFFFFFFFF > 0x1).
    // With the fix it correctly picks sector 1.
    TEST_ASSERT_EQUAL_UINT(1, cold.state.activeSector);

    uint8_t readData[4] = {0};
    size_t bytesRead = 0;
    TEST_ASSERT_TRUE(cold.read(readData, 4, &bytesRead) == Status::Success);
    TEST_ASSERT_EQUAL_MEMORY(newData, readData, 4);
}

void test_erase_count_saturates_at_max(void) {
    TestFlashDriver driver;
    driver.init();

    // Inject a sector already at the maximum count
    const size_t sectorSize = TestFlashDriver::Geometry.sectorSize;
    uint8_t data[4] = {0x01, 0x02, 0x03, 0x04};
    uint8_t page[TestFlashDriver::Geometry.pageSize];

    SectorHeader h = {};
    h.magic       = SECTOR_MAGIC;
    h.eraseCount  = 0xFFFF;
    h.dataLength  = 4;
    h.sequenceNum = 1;
    h.checksum    = calculateCRC32(data, 4);

    memset(page, 0xFF, sizeof(page));
    memcpy(page, &h, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), data, 4);
    driver.write(0 * sectorSize, page, sizeof(page));

    RoundRobinTestStorage cold;
    auto p = Partition::forRegion<TestFlashDriver>({.startSector = 0, .numSectors = 2});
    TEST_ASSERT_TRUE(cold.init(&driver, p) == Status::Success);

    // Force a write to sector 0 by making it the active sector
    // and having selectSector return sector 0's neighbour, then writing again
    uint8_t writeData[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    cold.write(writeData, sizeof(writeData));  // writes to sector 1
    cold.write(writeData, sizeof(writeData));  // writes back to sector 0

    // Sector 0's count must have saturated, not wrapped to 0
    TEST_ASSERT_EQUAL_UINT(0xFFFF, cold.getSectorEraseCount(0));
}

void test_erase_counting_never_selects_active_sector(void) {
    TestFlashDriver driver;
    driver.init();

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
        h.magic       = SECTOR_MAGIC;
        h.eraseCount  = 2;
        h.dataLength  = 4;
        h.sequenceNum = i - 2;  // seq 1, 2, 3
        h.checksum    = calculateCRC32(data, 4);
        memset(page, 0xFF, sizeof(page));
        memcpy(page, &h, sizeof(SectorHeader));
        memcpy(page + sizeof(SectorHeader), data, 4);
        driver.write(i * sectorSize, page, sizeof(page));
    }

    SectorHeader active = {};
    active.magic       = SECTOR_MAGIC;
    active.eraseCount  = 1;   // lowest erase count — wins without the fix
    active.dataLength  = 4;
    active.sequenceNum = 10;  // highest seq — identified as active on init
    active.checksum    = calculateCRC32(data, 4);
    memset(page, 0xFF, sizeof(page));
    memcpy(page, &active, sizeof(SectorHeader));
    memcpy(page + sizeof(SectorHeader), data, 4);
    driver.write(2 * sectorSize, page, sizeof(page));

    EraseCountingTestStorage hot;
    auto p = Partition::forRegion<TestFlashDriver>({.startSector = 2, .numSectors = 4});
    TEST_ASSERT_TRUE(hot.init(&driver, p) == Status::Success);
    TEST_ASSERT_EQUAL_UINT(2, hot.state.activeSector);  // confirm sector 2 is active

    // Without fix: returns 2 (lowest eraseCount wins outright)
    // With fix: returns one of 3, 4, 5
    uint32_t next = hot.selectSector();
    TEST_ASSERT_NOT_EQUAL(2, next);
}

int main() {
    UNITY_BEGIN();

    RUN_TEST(test_cold_init_valid);
    RUN_TEST(test_cold_init_rejects_single_sector);
    RUN_TEST(test_cold_write_read);
    RUN_TEST(test_cold_alternation);
    RUN_TEST(test_cold_data_too_large);
    RUN_TEST(test_cold_empty_flash_read_fails);
    RUN_TEST(test_cold_persistence_across_reinit);
    RUN_TEST(test_cold_round_robin_multiple_sectors);

    RUN_TEST(test_hot_init_valid);
    RUN_TEST(test_hot_init_rejects_zero_sectors);
    RUN_TEST(test_hot_write_read);
    RUN_TEST(test_hot_wear_distribution);
    RUN_TEST(test_hot_sequence_tracking);
    RUN_TEST(test_hot_persistence_across_reinit);
    RUN_TEST(test_hot_data_too_large);

    RUN_TEST(test_checksum_validation);
    RUN_TEST(test_write_data_spanning_multiple_pages);
    RUN_TEST(test_sequence_number_wraparound_recovery);
    RUN_TEST(test_erase_count_saturates_at_max);
    RUN_TEST(test_erase_counting_never_selects_active_sector);

    return UNITY_END();
}
