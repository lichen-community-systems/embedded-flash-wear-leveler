// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include "hardware/flash.h"
#include "pico/error.h"
#include "pico/flash.h"
#include "tread.hpp"

// The Pico SDK linker scripts define this symbol at the end of the firmware
// image in flash. It is weak because the no_flash linker scripts do not define
// it.
extern "C" char __flash_binary_end __attribute__((weak));

namespace Tread {

/**
 * @brief Describes one program or erase call that RPPicoFlashDriver runs
 * through flash_safe_execute().
 */
struct RPPicoFlashOperation {
    // Offset from the start of flash, in bytes.
    uint32_t offset;

    // Data to program, or nullptr for an erase.
    const uint8_t* data;

    // Number of bytes to program or erase.
    size_t size;
};

/**
 * @brief Flash driver for RP2040 and RP2350 microcontrollers.
 *
 * The driver programs and erases flash through the Pico SDK's
 * flash_safe_execute(), which disables interrupts and pauses the other core
 * while flash is unavailable. If the firmware links pico_multicore, core 1
 * must call flash_safe_execute_core_init(), or the firmware must define
 * PICO_FLASH_ASSUME_CORE1_SAFE=1. Otherwise write() and eraseSector() fail.
 *
 * The driver refuses to program or erase the flash that contains the firmware
 * image.
 */
struct RPPicoFlashDriver {
    static constexpr FlashGeometry Geometry = {
        FLASH_PAGE_SIZE, FLASH_SECTOR_SIZE, FLASH_BLOCK_SIZE
    };

#ifdef PICO_FLASH_SIZE_BYTES
    // Flash size defined by the board header, in bytes.
    static constexpr size_t DefaultTotalSize = PICO_FLASH_SIZE_BYTES;
#else
    // The board header does not define PICO_FLASH_SIZE_BYTES, so the caller
    // must pass the flash size to init().
    static constexpr size_t DefaultTotalSize = 0;
#endif

    // Time that flash_safe_execute() waits for the other core to pause, and
    // again for it to resume, in milliseconds.
    static constexpr uint32_t SafeExecuteTimeout = 1000;

    // Size of the flash device, in bytes.
    size_t totalSize = 0;

    /**
     * @brief Initializes the driver.
     *
     * @param totalSize the size of the flash device, in bytes
     */
    void init(size_t totalSize = DefaultTotalSize) {
        this->totalSize = totalSize;
    }

    /**
     * @brief Checks whether a range lies inside the flash device.
     *
     * @param address the offset of the range from the start of flash, in bytes
     * @param size the length of the range, in bytes
     * @return true if the whole range lies inside the flash device
     */
    bool isWithinMemoryBounds(size_t address, size_t size) const {
        return address + size <= totalSize;
    }

    /**
     * @brief Returns the offset of the first byte after the firmware image.
     *
     * @return the offset from the start of flash, in bytes, or 0 if the
     * firmware does not run from flash
     */
    static size_t firmwareEnd() {
        if (&__flash_binary_end == nullptr) {
            return 0;
        }

        return (size_t) ((uintptr_t) &__flash_binary_end - XIP_BASE);
    }

    /**
     * @brief Checks whether a range that starts at an offset overlaps the
     * firmware image.
     *
     * The firmware image starts at offset 0, so a range overlaps it whenever
     * the range starts before the end of the image.
     *
     * @param address the offset of the range from the start of flash, in bytes
     * @return true if the range overlaps the firmware image
     */
    static bool overlapsFirmware(size_t address) {
        return address < firmwareEnd();
    }

    /**
     * @brief Checks whether a buffer lies entirely in SRAM.
     *
     * flash_range_program() disables execute-in-place while it programs, so
     * it cannot read data that is stored in flash.
     *
     * @param data the start of the buffer
     * @param size the length of the buffer, in bytes
     * @return true if the whole buffer lies in SRAM
     */
    static bool isInSram(const uint8_t* data, size_t size) {
        uintptr_t start = (uintptr_t) data;

        return start >= SRAM_BASE && start <= SRAM_END &&
            size <= SRAM_END - start;
    }

    /**
     * @brief Reads data from flash.
     *
     * @param address the offset to read from, in bytes
     * @param data the buffer to read into
     * @param size the number of bytes to read
     * @return Success, or OutOfBounds if the range lies outside the device
     */
    Status read(size_t address, uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        const uint8_t* src = (const uint8_t*) (XIP_BASE + address);
        std::memcpy(data, src, size);

        return Status::Success;
    }

    /**
     * @brief Programs whole pages of flash.
     *
     * If the data does not lie entirely in SRAM, the driver copies it into a
     * RAM buffer and programs one page at a time.
     *
     * @param address the page-aligned offset to program, in bytes
     * @param data the data to program
     * @param size the number of bytes to program, a multiple of the page size
     * @return Success, OutOfBounds, WriteAddressNotPageAligned,
     * WriteSizeNotPageAligned, or WriteError
     */
    Status write(size_t address, const uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        if (address % Geometry.pageSize != 0) {
            return Status::WriteAddressNotPageAligned;
        }

        if (size % Geometry.pageSize != 0) {
            return Status::WriteSizeNotPageAligned;
        }

        if (overlapsFirmware(address)) {
            return Status::OutOfBounds;
        }

        if (isInSram(data, size)) {
            return program(address, data, size);
        }

        return programThroughPageBuffer(address, data, size);
    }

    /**
     * @brief Erases one sector of flash.
     *
     * @param address the sector-aligned offset of the sector, in bytes
     * @return Success, EraseAddressNotSectorAligned, OutOfBounds, or
     * EraseError
     */
    Status eraseSector(size_t address) {
        size_t sectorSize = Geometry.sectorSize;

        if (address % sectorSize != 0) {
            return Status::EraseAddressNotSectorAligned;
        }

        if (!isWithinMemoryBounds(address, sectorSize)) {
            return Status::OutOfBounds;
        }

        if (overlapsFirmware(address)) {
            return Status::OutOfBounds;
        }

        RPPicoFlashOperation operation = {
            (uint32_t) address, nullptr, sectorSize
        };

        int result = flash_safe_execute(eraseCallback, &operation,
            SafeExecuteTimeout);
        if (result != PICO_OK) {
            return Status::EraseError;
        }

        return Status::Success;
    }

    /**
     * @brief Programs a range from a buffer that lies in SRAM.
     *
     * @param address the page-aligned offset to program, in bytes
     * @param data the data to program, which must lie in SRAM
     * @param size the number of bytes to program, a multiple of the page size
     * @return Success, or WriteError if flash_safe_execute() failed
     */
    [[nodiscard]] Status program(size_t address, const uint8_t* data,
        size_t size) {
        RPPicoFlashOperation operation = {(uint32_t) address, data, size};

        int result = flash_safe_execute(programCallback, &operation,
            SafeExecuteTimeout);
        if (result != PICO_OK) {
            return Status::WriteError;
        }

        return Status::Success;
    }

    /**
     * @brief Programs a range one page at a time, copying each page into a
     * RAM buffer first.
     *
     * @param address the page-aligned offset to program, in bytes
     * @param data the data to program, which may lie in flash
     * @param size the number of bytes to program, a multiple of the page size
     * @return Success, or WriteError if flash_safe_execute() failed
     */
    [[nodiscard]] Status programThroughPageBuffer(size_t address,
        const uint8_t* data, size_t size) {
        uint8_t pageBuffer[Geometry.pageSize];

        for (size_t offset = 0; offset < size; offset += Geometry.pageSize) {
            std::memcpy(pageBuffer, data + offset, Geometry.pageSize);

            Status status = program(address + offset, pageBuffer,
                Geometry.pageSize);
            if (status != Status::Success) {
                return status;
            }
        }

        return Status::Success;
    }

    /**
     * @brief Programs flash from inside flash_safe_execute().
     *
     * @param param a pointer to an RPPicoFlashOperation
     */
    static void programCallback(void* param) {
        const RPPicoFlashOperation* operation =
            static_cast<const RPPicoFlashOperation*>(param);

        flash_range_program(operation->offset, operation->data,
            operation->size);
    }

    /**
     * @brief Erases flash from inside flash_safe_execute().
     *
     * @param param a pointer to an RPPicoFlashOperation
     */
    static void eraseCallback(void* param) {
        const RPPicoFlashOperation* operation =
            static_cast<const RPPicoFlashOperation*>(param);

        flash_range_erase(operation->offset, operation->size);
    }
};

}
