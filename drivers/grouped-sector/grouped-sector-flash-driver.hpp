// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include "tread.hpp"

namespace Tread {

/**
 * @brief Groups a flash driver's sectors as if they were a single sector.
 *
 * @tparam TFlashDriver the flash driver
 * @tparam numSectorsPerGroup the number of sectors in each group
 */
template<typename TFlashDriver, size_t numSectorsPerGroup>
struct GroupedSectorFlashDriver {
    /**
     * @brief The flash driver's geometry, with each group as one sector.
     */
    static constexpr FlashGeometry Geometry = {
        TFlashDriver::Geometry.pageSize,
        TFlashDriver::Geometry.sectorSize * numSectorsPerGroup,
        TFlashDriver::Geometry.blockSize
    };

    /**
     * @brief The flash driver.
     */
    TFlashDriver* driver = nullptr;

    /**
     * @brief Initializes the group driver.
     *
     * @param flashDriver the flash driver, which must outlive this wrapper
     */
    void init(TFlashDriver* flashDriver) {
        driver = flashDriver;
    }

    /**
     * @brief Reads bytes from flash.
     *
     * @param address the offset to read from, in bytes
     * @param data the buffer to read into
     * @param size the number of bytes to read
     * @return the flash driver's status
     */
    Status read(size_t address, uint8_t* data, size_t size) {
        return driver->read(address, data, size);
    }

    /**
     * @brief Programs whole pages.
     *
     * @param address the page-aligned offset to write to, in bytes
     * @param data the bytes to write
     * @param size the number of bytes to write, which must be a whole number of pages
     * @return the flash driver's status
     */
    Status write(size_t address, const uint8_t* data, size_t size) {
        return driver->write(address, data, size);
    }

    /**
     * @brief Erases the sectors in a group.
     *
     * @param address the offset of the group, in bytes, which must be a multiple of the group's size
     * @return Success, or the flash driver's status for the first sector that it didn't erase
     */
    Status eraseSector(size_t address) {
        for (size_t i = 0; i < numSectorsPerGroup; i++) {
            Status status = driver->eraseSector(
                address + i * TFlashDriver::Geometry.sectorSize);
            if (status != Status::Success) {
                return status;
            }
        }

        return Status::Success;
    }
};

}
