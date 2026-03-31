#pragma once

#include <cstdint>
#include <cstddef>
#include "leveled-storage.hpp"
#include "partition.hpp"

/**
 * @brief Wear leveling using round-robin sector selection.
 *
 * Intended for data that changes infrequently, such as calibration values
 * and settings. Each write targets the next sector in sequence, distributing
 * erase counts evenly with minimal overhead.
 */
template<typename TFlashDriver>
class RoundRobinStorage : public LeveledStorage<TFlashDriver> {
public:
    Status write(const uint8_t* data, size_t size) {
        if (size == 0 || size > this->maxDataSize) {
            return Status::DataSizeOutOfBounds;
        }

        uint32_t target = selectSector();

        return this->writeToSector(target, data, size);
    }

    Status read(uint8_t* data, size_t maxSize, size_t* bytesRead) {
        return this->readAndVerify(this->state.activeSector, data, maxSize,
            bytesRead);
    }

    uint32_t selectSector() const {
        uint32_t offset = this->state.activeSector -
            this->partition.region.startSector;

        return this->partition.region.startSector +
            ((offset + 1) % this->partition.region.numSectors);
    }
};
