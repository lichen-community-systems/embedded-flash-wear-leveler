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
            return Status::DataSizeOutOfBounds;
        }

        uint32_t target = selectSector();

        return this->writeToSector(target, data, size);
    }

    Status read(uint8_t* data, size_t maxSize, size_t* bytesRead) {
        return this->readAndVerify(this->state.activeSector, data, maxSize, bytesRead);
    }

    uint32_t selectSector() const {
        uint32_t startSector = this->partition.region.startSector;
        uint32_t numSectors = this->partition.region.numSectors;
        uint32_t endSector = startSector + numSectors;

        uint32_t best = startSector;
        uint16_t lowestErase = 0xFFFF;
        uint32_t oldestSeq = 0xFFFFFFFF;
        bool first = true;

        for (uint32_t i = startSector; i < endSector; i++) {
            // Skip the active sector because erasing it
            // before the new write succeeds would destroy
            // the only valid copy of the data.
            // However, this means that the first write to an
            // empty partition always goes to the second sector,
            // not the first.
            if (i == this->state.activeSector) {
                continue;
            }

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
