#pragma once

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <vector>
#include "partition.hpp"
#include "status.hpp"

struct MockFlashDriver {
    static constexpr FlashGeometry Geometry = {
        .pageSize   = 256,
        .sectorSize = 4096,
        .blockSize  = 65536
    };

    size_t totalSize = 0;
    std::vector<uint8_t> buffer;
    int readErrorsToInject = 0;

    void init(size_t totalSize = 262144) {
        this->totalSize = totalSize;
        buffer.assign(totalSize, 0xFF);
    }

    bool isWithinMemoryBounds(size_t address, size_t size) {
        return address + size <= totalSize;
    }

    void injectReadErrors(int count = 1) {
        readErrorsToInject = count;
    }


    Status read(size_t address, uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        if (readErrorsToInject > 0) {
            readErrorsToInject--;

            return Status::ReadError;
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
        size_t sectorIdx = address / sectorSize;

        if (sectorIdx * sectorSize + sectorSize > totalSize) {
            return Status::OutOfBounds;
        }

        std::memset(buffer.data() + sectorIdx * sectorSize, 0xFF, sectorSize);

        return Status::Success;
    }

    Status format() {
        std::fill(buffer.begin(), buffer.end(), 0xFF);

        return Status::Success;
    }
};
