// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include "tread.hpp"

using namespace Tread;

/**
 * @brief Wraps a flash driver and injects read errors, write errors, and dropped writes.
 *
 * @tparam TDriver the driver to wrap
 */
template<typename TDriver>
struct FaultInjectingDriver {
    static constexpr FlashGeometry Geometry = TDriver::Geometry;

    TDriver* flash = nullptr;

    // Number of write calls that succeed before every later write call fails. A negative value means that writes never fail.
    int writesBeforeFailure = -1;

    // Number of upcoming read calls that fail.
    int readFailures = 0;

    // If true, write calls report success without programming anything.
    bool dropWrites = false;

    int readCalls = 0;
    int writeCalls = 0;
    int eraseCalls = 0;

    /**
     * @brief Reads from the wrapped driver unless a read failure is pending.
     *
     * @param address the address to read from
     * @param data the buffer to read into
     * @param size the number of bytes to read
     * @return ReadError if a failure was injected, otherwise the wrapped driver's status
     */
    Status read(size_t address, uint8_t* data, size_t size) {
        readCalls++;

        if (readFailures > 0) {
            readFailures--;
            return Status::ReadError;
        }

        return flash->read(address, data, size);
    }

    /**
     * @brief Writes through the wrapped driver unless a failure or dropped write is injected.
     *
     * @param address the address to write to
     * @param data the bytes to write
     * @param size the number of bytes to write
     * @return WriteError if a failure was injected, otherwise the wrapped driver's status
     */
    Status write(size_t address, const uint8_t* data, size_t size) {
        writeCalls++;

        if (writesBeforeFailure >= 0 && writeCalls > writesBeforeFailure) {
            return Status::WriteError;
        }

        if (dropWrites) {
            return Status::Success;
        }

        return flash->write(address, data, size);
    }

    /**
     * @brief Erases a sector through the wrapped driver.
     *
     * @param address the address of the sector
     * @return the wrapped driver's status
     */
    Status eraseSector(size_t address) {
        eraseCalls++;

        return flash->eraseSector(address);
    }

    /**
     * @brief Makes every write call after the next count calls fail.
     *
     * @param count the number of write calls that succeed first
     */
    void failWritesAfter(int count) {
        writesBeforeFailure = writeCalls + count;
    }
};
