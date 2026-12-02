// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstring>
#include "tread.hpp"
#include "test-driver-config.hpp"

using namespace Tread;

/**
 * @brief Programs a record directly through the driver, bypassing LeveledStorage.
 *
 * @param driver the driver to program with
 * @param sector the index of the sector, which must already be erased
 * @param page the index of the page within the sector
 * @param sequence the record's sequence number
 * @param data the record's payload, which must fit in one page after the header
 * @param size the length of the payload, in bytes
 * @return the driver's write status
 */
inline Status programTestRecord(TestFlashDriver& driver, size_t sector,
    size_t page, uint32_t sequence, const uint8_t* data, size_t size) {
    constexpr size_t pageSize = TestFlashDriver::Geometry.pageSize;
    RecordHeader header = {RecordMagic, sequence, (uint32_t) size,
        calculateCRC32(data, size), 0};
    header.headerChecksum = header.calculateHeaderChecksum();

    uint8_t pageBuffer[pageSize];
    memset(pageBuffer, 0xFF, pageSize);
    memcpy(pageBuffer, &header, sizeof(header));
    memcpy(pageBuffer + sizeof(header), data, size);

    size_t address = sector * TestFlashDriver::Geometry.sectorSize
        + page * pageSize;

    return driver.write(address, pageBuffer, pageSize);
}

/**
 * @brief Programs one byte of flash to zero and leaves the rest of its page unchanged.
 *
 * @param driver the driver to program with
 * @param address the address of the byte
 * @return the driver's write status
 */
inline Status clearTestByte(TestFlashDriver& driver, size_t address) {
    constexpr size_t pageSize = TestFlashDriver::Geometry.pageSize;
    uint8_t pageBuffer[pageSize];
    memset(pageBuffer, 0xFF, pageSize);
    pageBuffer[address % pageSize] = 0x00;

    return driver.write(address - address % pageSize, pageBuffer, pageSize);
}
