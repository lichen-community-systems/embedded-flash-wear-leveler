#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Tread {

constexpr size_t MEGABYTES(size_t n) {
    return n * 1024 * 1024;
}

enum class Status {
    Success = 0,
    InvalidArgument,
    ReadError,
    WriteError,
    EraseError,
    InvalidHeader,
    ChecksumMismatch,
    NoData,
    DataSizeOutOfBounds,
    DriverNotSpecified,
    RegionTooSmall,
    PageSizeTooSmall,
    SectorSizeNotPageAligned,
    WriteAddressNotPageAligned,
    WriteSizeNotPageAligned,
    OutOfBounds
};

struct FlashGeometry {
    size_t pageSize;
    size_t sectorSize;
    size_t blockSize;
};

struct StorageRegion {
    size_t startSector;
    size_t numSectors;
};

struct Partition {
    FlashGeometry geometry;
    StorageRegion region;

    size_t totalSize;
    size_t sectorsPerBlock;
    size_t pagesPerSector;

    static Partition forRegion(FlashGeometry geometry, StorageRegion region) {
        Partition p = {
            .geometry = geometry,
            .region = region,
            .totalSize = region.numSectors * geometry.sectorSize,
            .sectorsPerBlock = geometry.blockSize / geometry.sectorSize,
            .pagesPerSector = geometry.sectorSize / geometry.pageSize
        };

        return p;
    }
};

/**
 * @brief Magic number to identify valid sector data
 *
 * An erased sector has all bits set to 1 (0xFF), so a non-0xFF magic
 * value indicates the sector has been programmed.
 */
constexpr uint32_t SECTOR_MAGIC = 0x574C4653;  // "WLFS"

/**
 * @brief Header structure stored at the beginning of each used sector
 *
 * This structure is written once per sector-write operation and contains
 * all metadata needed for wear leveling and data integrity.
 *
 * Memory layout (16 bytes total):
 *   Offset 0-3: Magic number
 *   Offset 4-5: Erase count (wraps at 65535)
 *   Offset 6-7: Data length (max = sector_size - 16)
 *   Offset 8-11: Sequence number (for finding newest data)
 *   Offset 12-15: CRC32 checksum of data
 */
struct SectorHeader {
    uint32_t magic;
    uint16_t eraseCount;
    uint16_t dataLength;
    uint32_t sequenceNum;
    uint32_t checksum;

    /**
     * @brief Checks if this header contains valid data
     * @return true if the magic number matches and dataLength is reasonable
     */
    bool isValid(size_t maxDataSize) const {
        return magic == SECTOR_MAGIC && dataLength <= maxDataSize;
    }

    /**
     * @brief Checks if this sector has been erased and is empty.
     * @return true if the magic number is 0xFFFFFFFF (erased flash)
     */
    bool isEmpty() const {
        return magic == 0xFFFFFFFF;
    }
};

// Ensure header size is as expected
static_assert(sizeof(SectorHeader) == 16,
    "SectorHeader must be exactly 16 bytes");

struct LevelingState {
    uint32_t activeSector = 0;
    uint32_t currentSequence = 0;
    uint32_t writeCount = 0;
    uint32_t eraseCount = 0;
};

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

}  // namespace Tread
