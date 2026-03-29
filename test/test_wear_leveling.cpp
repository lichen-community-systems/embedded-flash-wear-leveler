#include "round-robin-storage.hpp"
#include "erase-counting-storage.hpp"
#include "drivers.hpp"
#include "mock/mock-flash-driver.hpp"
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
    TEST_ASSERT_TRUE(status == Status::InvalidArgument);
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
    TEST_ASSERT_TRUE(status == Status::InvalidArgument);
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

int main() {
    UNITY_BEGIN();

    // Cold tests
    RUN_TEST(test_cold_init_valid);
    RUN_TEST(test_cold_init_rejects_single_sector);
    RUN_TEST(test_cold_write_read);
    RUN_TEST(test_cold_alternation);
    RUN_TEST(test_cold_data_too_large);
    RUN_TEST(test_cold_empty_flash_read_fails);
    RUN_TEST(test_cold_persistence_across_reinit);
    RUN_TEST(test_cold_round_robin_multiple_sectors);

    // Hot tests
    RUN_TEST(test_hot_init_valid);
    RUN_TEST(test_hot_init_rejects_zero_sectors);
    RUN_TEST(test_hot_write_read);
    RUN_TEST(test_hot_wear_distribution);
    RUN_TEST(test_hot_sequence_tracking);
    RUN_TEST(test_hot_persistence_across_reinit);
    RUN_TEST(test_hot_data_too_large);

    RUN_TEST(test_checksum_validation);

    return UNITY_END();
}
