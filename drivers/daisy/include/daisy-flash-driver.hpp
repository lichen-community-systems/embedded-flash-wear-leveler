// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstring>
#include "stm32h7xx_hal.h"
#include "per/qspi.h"
#include "tread.hpp"

namespace Tread {

using daisy::QSPIHandle;

struct DaisyFlashDriver {
    static constexpr FlashGeometry Geometry = { 256, 4096, 65536 };

    QSPIHandle* qspi = nullptr;
    size_t totalSize = 0;

    void init(QSPIHandle* qspi, size_t totalSize) {
        this->qspi = qspi;
        this->totalSize = totalSize;
    }

    inline bool isWithinMemoryBounds(size_t address, size_t size) {
        return address + size <= totalSize;
    }

    Status read(size_t address, uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        void* src = qspi->GetData(static_cast<uint32_t>(address));
        if (src == nullptr) {
            return Status::ReadError;
        }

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

        QSPIHandle::Result result = qspi->Write(
            static_cast<uint32_t>(address),
            static_cast<uint32_t>(size),
            const_cast<uint8_t*>(data)
        );

        if (result != QSPIHandle::Result::OK) {
            return Status::WriteError;
        }

        invalidateDCache(address, size);

        return Status::Success;
    }

    Status eraseSector(size_t address) {
        size_t sectorSize = Geometry.sectorSize;

        if (address % sectorSize != 0) {
            return Status::EraseAddressNotSectorAligned;
        }

        if (!isWithinMemoryBounds(address, sectorSize)) {
            return Status::OutOfBounds;
        }

        QSPIHandle::Result result = qspi->EraseSector(
            static_cast<uint32_t>(address)
        );

        if (result != QSPIHandle::Result::OK) {
            return Status::EraseError;
        }

        invalidateDCache(address, sectorSize);

        return Status::Success;
    }

    inline void invalidateDCache(size_t address, size_t size) {
        uint32_t mappedAddr = (uint32_t)qspi->GetData(
            static_cast<uint32_t>(address)
        );
        SCB_InvalidateDCache_by_Addr(
            reinterpret_cast<uint32_t*>(mappedAddr), size
        );
    }
};

// Out-of-line definition for ODR-used Geometry
constexpr FlashGeometry DaisyFlashDriver::Geometry;

}
