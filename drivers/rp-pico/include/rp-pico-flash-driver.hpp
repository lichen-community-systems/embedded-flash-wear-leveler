#pragma once

#include <cstddef>
#include <cstring>
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "partition.hpp"
#include "status.hpp"

#define WITHOUT_INTERRUPTS(block)                                           \
    do {                                                                    \
        uint32_t _WITHOUT_INTERRUPTS_saved = save_and_disable_interrupts(); \
        do { block } while (0);                                             \
        restore_interrupts(_WITHOUT_INTERRUPTS_saved);                      \
    } while (0);

constexpr size_t MEGABYTES(size_t n) {
    return n * 1024 * 1024;
}

template<size_t TotalSize = MEGABYTES(16)>
struct RPPicoFlashDriver {
    static constexpr FlashGeometry Geometry = {
        .pageSize   = FLASH_PAGE_SIZE,
        .sectorSize = FLASH_SECTOR_SIZE,
        .blockSize  = FLASH_BLOCK_SIZE,
        .totalSize  = TotalSize
    };

    bool isWithinMemoryBounds(size_t address, size_t size) {
        return address + size <= Geometry.totalSize;
    }

    Status read(size_t address, uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        const uint8_t* src = (const uint8_t*) (XIP_BASE + address);
        std::memcpy(data, src, size);

        return Status::Success;
    }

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

        WITHOUT_INTERRUPTS(
            flash_range_program((uint32_t) address, data, size);
        )

        return Status::Success;
    }

    Status eraseSector(size_t address) {
        size_t sectorSize = Geometry.sectorSize;
        size_t sectorIdx = address / sectorSize;

        if (sectorIdx * sectorSize + sectorSize > Geometry.totalSize) {
            return Status::OutOfBounds;
        }

        WITHOUT_INTERRUPTS(
            flash_range_erase((uint32_t) address, sectorSize);
        )

        return Status::Success;
    }
};

using PicoBoardFlashDriver = RPPicoFlashDriver<MEGABYTES(2)>;
using Pico2BoardFlashDriver = RPPicoFlashDriver<MEGABYTES(4)>;
using RP2354FlashDriver = RPPicoFlashDriver<MEGABYTES(2)>;
