#pragma once

#include <cstdint>
#include <cstddef>
#include "leveled-storage.hpp"
#include "partition.hpp"

/**
 * @brief Wear leveling using erase-count-aware sector selection.
 *
 * Intended for data that changes frequently, such as UI state and logs.
 * Picks the sector with the lowest erase count, breaking ties by
 * choosing the oldest data (lowest sequence number). Distributes
 * writes evenly across all sectors.
 */
template<typename TFlashDriver>
class EraseCountingStorage : public LeveledStorage<TFlashDriver> {
public:
    Status write(const uint8_t* data, size_t size) {
        if (size == 0 || size > this->maxDataSize) {
            return Status::InvalidArgument;
        }

        uint32_t target = selectSector();

        return this->writeToSector(target, data, size);
    }

    Status read(uint8_t* data, size_t maxSize, size_t* bytesRead) {
        return this->readAndVerify(this->state.activeSector, data, maxSize, bytesRead);
    }

    uint32_t selectSector() const {
        uint32_t best = this->partition.region.startSector;
        uint16_t lowestErase = 0xFFFF;
        uint32_t oldestSeq = 0xFFFFFFFF;
        bool first = true;

        for (uint32_t i = this->partition.region.startSector;
             i < this->partition.region.startSector + this->partition.region.numSectors; i++) {
            SectorHeader header;

            if (this->readHeader(i, &header) == Status::Success) {
                uint16_t ec = header.eraseCount;
                uint32_t seq = header.sequenceNum;

                if (header.isEmpty()) {
                    ec = 0;
                    seq = 0;
                }

                if (first) {
                    lowestErase = ec;
                    oldestSeq = seq;
                    best = i;
                    first = false;
                } else {
                    bool better = (ec < lowestErase) ||
                        (ec == lowestErase && seq < oldestSeq);
                    if (better) {
                        lowestErase = ec;
                        oldestSeq = seq;
                        best = i;
                    }
                }
            }
        }

        return best;
    }
};
