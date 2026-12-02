// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>
#include "tread.hpp"

namespace Tread {

struct MockFlashDriver {
    static constexpr FlashGeometry Geometry = { 256, 4096, 65536 };

    size_t totalSize = 0;
    std::vector<uint8_t> buffer;

    void init(size_t totalSize = 262144) {
        this->totalSize = totalSize;
        buffer.assign(totalSize, 0xFF);
    }

    bool isWithinMemoryBounds(size_t address, size_t size) {
        return address + size <= totalSize;
    }

    Status read(size_t address, uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        std::memcpy(data, buffer.data() + address, size);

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

        // Flash can only program 1s to 0s
        for (size_t i = 0; i < size; i++) {
            buffer[address + i] &= data[i];
        }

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

        std::memset(buffer.data() + address, 0xFF, sectorSize);

        return Status::Success;
    }

    Status format() {
        std::fill(buffer.begin(), buffer.end(), 0xFF);

        return Status::Success;
    }
};

}
