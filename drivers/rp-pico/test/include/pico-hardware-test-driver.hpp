#pragma once

#include <cstddef>
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "partition.hpp"
#include "status.hpp"
#include "rp-pico-flash-driver.hpp"

// Pico 2 W has 4 MB flash. Use the last 16 sectors (64 KB) for testing.
static constexpr size_t PicoTestFlashSize = MEGABYTES(4);
static constexpr size_t PicoTestNumSectors = 16;
static constexpr size_t PicoTestStartSector = (PicoTestFlashSize / FLASH_SECTOR_SIZE) - PicoTestNumSectors;
static constexpr size_t PicoTestAddressOffset = PicoTestStartSector * FLASH_SECTOR_SIZE;

struct PicoHardwareTestDriverWrapper {
    using RealDriver = RPPicoFlashDriver<PicoTestFlashSize>;
    RealDriver impl {};

    static constexpr FlashGeometry Geometry = RealDriver::Geometry;

    void init() {
        format();
    }

    bool isWithinMemoryBounds(size_t address, size_t size) {
        return impl.isWithinMemoryBounds(address + PicoTestAddressOffset, size);
    }

    Status read(size_t address, uint8_t* data, size_t size) {
        return impl.read(address + PicoTestAddressOffset, data, size);
    }

    Status write(size_t address, const uint8_t* data, size_t size) {
        return impl.write(address + PicoTestAddressOffset, data, size);
    }

    Status eraseSector(size_t address) {
        Status s = impl.eraseSector(address + PicoTestAddressOffset);
        stdio_flush();

        return s;
    }

    Status format() {
        for (size_t i = 0; i < PicoTestNumSectors; i++) {
            Status s = impl.eraseSector(PicoTestAddressOffset + i * Geometry.sectorSize);
            if (s != Status::Success) {
                return s;
            }
            stdio_flush();
        }

        return Status::Success;
    }
};
