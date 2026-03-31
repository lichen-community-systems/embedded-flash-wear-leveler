#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include "status.hpp"
#include "sector-header.hpp"
#include "partition.hpp"
#include "leveling-state.hpp"

/**
 * @brief Calculates a CRC32 checksum
 *
 * Simple CRC32 implementation suitable for embedded systems.
 * Uses polynomial 0xEDB88320 (reversed representation).
 *
 * @param data Pointer to data buffer
 * @param length Number of bytes to process
 * @return CRC32 checksum
 */
inline uint32_t calculateCRC32(const uint8_t* data, size_t length) {
    const uint8_t* bytes = data;
    uint32_t crc = 0xFFFFFFFF;

    for (size_t i = 0; i < length; i++) {
        crc ^= bytes[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320 : 0);
        }
    }

    return crc ^ 0xFFFFFFFF;
}

/**
 * @brief Base class for wear leveling strategies.
 *
 * Template on the driver type. Any class that implements
 * read(), write(), eraseSector() and a static Geometry will work.
 */
template<typename TFlashDriver>
class LeveledStorage {
public:
    static constexpr size_t headerSize = sizeof(SectorHeader);
    static constexpr size_t pageSize = TFlashDriver::Geometry.pageSize;

    TFlashDriver* driver = nullptr;
    Partition partition;
    size_t maxDataSize;
    LevelingState state;

    Status init(TFlashDriver* driver, const Partition& partition) {
        if (!driver) {
            return Status::DriverNotSpecified;
        }

        if (partition.region.numSectors < 2) {
            return Status::RegionTooSmall;
        }

        if (partition.geometry.pageSize < headerSize) {
            return Status::PageSizeTooSmall;
        }

        if (partition.geometry.sectorSize % partition.geometry.pageSize != 0) {
            return Status::SectorSizeNotPageAligned;
        }

        this->driver = driver;
        this->partition = partition;
        this->maxDataSize = partition.geometry.sectorSize - headerSize;
        this->state.activeSector = partition.region.startSector;

        this->findActiveSector();

        return Status::Success;
    }

    size_t sectorToAddress(size_t sectorIdx) const {
        return sectorIdx * partition.geometry.sectorSize;
    }

    Status readHeader(size_t sectorIdx, SectorHeader* header) const {
        size_t address = sectorToAddress(sectorIdx);
        Status status = driver->read(address, (uint8_t*) header,
            sizeof(SectorHeader));

        if (status != Status::Success) {
            return status;
        }

        return Status::Success;
    }

    Status writeData(size_t sectorIdx, const SectorHeader& header,
        const uint8_t* data, size_t dataSize) {
        size_t addr = sectorToAddress(sectorIdx);

        // First page: header + start of data
        uint8_t pageBuffer[pageSize];
        memcpy(pageBuffer, &header, headerSize);

        size_t dataOffset = 0;
        size_t firstChunk = pageSize - headerSize;
        if (firstChunk > dataSize) {
            firstChunk = dataSize;
        }

        memcpy(pageBuffer + headerSize, data, firstChunk);
        size_t padLen = pageSize - headerSize - firstChunk;
        if (padLen > 0) {
            memset(pageBuffer + headerSize + firstChunk, 0xFF, padLen);
        }

        Status status = driver->write(addr, pageBuffer, pageSize);
        if (status != Status::Success) {
            return status;
        }

        dataOffset = firstChunk;

        // Remaining pages
        while (dataOffset < dataSize) {
            size_t remaining = dataSize - dataOffset;
            size_t writeAddr = addr + headerSize + dataOffset;

            if (remaining >= pageSize) {
                status = driver->write(writeAddr, data + dataOffset, pageSize);
                if (status != Status::Success) {
                    return status;
                }
                dataOffset += pageSize;
            } else {
                memcpy(pageBuffer, data + dataOffset, remaining);
                memset(pageBuffer + remaining, 0xFF, pageSize - remaining);
                status = driver->write(writeAddr, pageBuffer, pageSize);
                if (status != Status::Success) {
                    return status;
                }
                dataOffset += remaining;
            }
        }

        return Status::Success;
    }

    Status eraseSectorWithCount(size_t sectorIdx, SectorHeader* outHeader) {
        SectorHeader oldHeader;
        // If the read fails, oldHeader is uninitialised;
        // treat the sector as if it were fresh rather than
        // operating on garbage data.
        uint16_t newEraseCount;

        Status status = readHeader(sectorIdx, &oldHeader);
        if (status != Status::Success) {
            newEraseCount = 1;
        } else if (oldHeader.isEmpty()) {
            newEraseCount = 1;
        } else if (oldHeader.isValid(maxDataSize)) {
            // Saturate rather than wrap.
            // A count of 0xFFFF means maximally worn.
            // Wrapping back to 0 would cause this sector to be aggressively
            // re-selected by EraseCountingStorage as if it were fresh, so we just avoid wrapping
            // and fall back to tie-breaking for selection.
            bool isSaturated = (oldHeader.eraseCount == 0xFFFF);
            newEraseCount = isSaturated ? 0xFFFF : oldHeader.eraseCount + 1;
        } else {
            newEraseCount = 1;
        }

        size_t addr = sectorToAddress(sectorIdx);
        status = driver->eraseSector(addr);
        if (status != Status::Success) {
            return status;
        }

        outHeader->magic = SECTOR_MAGIC;
        outHeader->eraseCount = newEraseCount;
        outHeader->dataLength = 0;
        outHeader->sequenceNum = 0;
        outHeader->checksum = 0;
        return Status::Success;
    }

    Status readAndVerify(size_t sectorIdx, uint8_t* data, size_t maxSize,
        size_t* bytesRead) const {
        SectorHeader header;
        Status status = readHeader(sectorIdx, &header);
        if (status != Status::Success) {
            return status;
        }

        if (!header.isValid(maxDataSize)) {
            if (bytesRead) {
                *bytesRead = 0;
            }

            return Status::InvalidHeader;
        }

        size_t toRead = header.dataLength;
        if (toRead > maxSize) {
            toRead = maxSize;
        }

        size_t addr = sectorToAddress(sectorIdx) + headerSize;
        status = driver->read(addr, data, toRead);
        if (status != Status::Success) {
            return status;
        }

        if (toRead == header.dataLength) {
            uint32_t computed = calculateCRC32(data, toRead);
            if (computed != header.checksum) {
                return Status::ChecksumMismatch;
            }
        }

        if (bytesRead) {
            *bytesRead = toRead;
        }

        return Status::Success;
    }

    void findActiveSector() {
        size_t startSector = this->partition.region.startSector;
        size_t numSectors  = this->partition.region.numSectors;

        uint32_t highestSeq = 0;
        bool found = false;
        for (size_t i = startSector; i < startSector + numSectors; i++) {
            SectorHeader header;
            if (this->readHeader(i, &header) == Status::Success) {
                if (header.isValid(this->maxDataSize)) {
                    // Use subtraction-based comparison to handle
                    // wraparound:
                    // (int32_t) (a - b) > 0 correctly identifies
                    // a as newer than b, even when the sequence number
                    // has wrapped past 0xFFFFFFFF,
                    // assuming fewer than 2^31 writes separate the
                    // two values.
                    bool isNewer = (int32_t) (header.sequenceNum - highestSeq) > 0;
                    if (!found || isNewer) {
                        this->state.activeSector = i;
                        highestSeq = header.sequenceNum;
                        found = true;
                    }
                }
            }
        }

        if (found) {
            this->state.currentSequence = highestSeq;
        }
    }

    Status getSectorEraseCount(uint32_t sectorIndex, uint16_t* outEraseCount) const {
        SectorHeader header;
        Status status = this->readHeader(sectorIndex, &header);
        if (status != Status::Success) {
            return status;
        }

        if (!header.isValid(this->maxDataSize)) {
            return Status::InvalidHeader;
        }

        *outEraseCount = header.eraseCount;
        return Status::Success;
    }

    Status writeToSector(size_t target, const uint8_t* data, size_t size) {
        SectorHeader newHeader;
        Status status = this->eraseSectorWithCount(target, &newHeader);
        if (status != Status::Success) {
            return status;
        }

        newHeader.magic = SECTOR_MAGIC;
        newHeader.dataLength = (uint16_t) size;
        newHeader.sequenceNum = this->state.currentSequence + 1;
        newHeader.checksum = calculateCRC32(data, size);

        status = this->writeData(target, newHeader, data, size);
        if (status != Status::Success) {
            return status;
        }

        this->state.activeSector = target;
        this->state.currentSequence = newHeader.sequenceNum;
        this->state.writeCount++;
        this->state.eraseCount++;

        return Status::Success;
    }
};
