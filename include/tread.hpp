#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Tread {

constexpr size_t MEGABYTES(size_t n) {
    return n * 1024 * 1024;
}

/**
 * @brief CRC32 lookup table (polynomial 0xEDB88320, reversed representation).
 *
 * Generated at compile time via inline constexpr. Each entry is the CRC
 * of a single byte indexed by its value, starting from 0xFFFFFFFF.
 */
inline constexpr uint32_t crcTable[256] = {
    0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA,
    0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3,
    0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988,
    0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91,
    0x1DB71064, 0x6AB020F2, 0xF3B97148, 0x84BE41DE,
    0x1ADAD47D, 0x6DDDE4EB, 0xF4D4B551, 0x83D385C7,
    0x136C9856, 0x646BA8C0, 0xFD62F97A, 0x8A65C9EC,
    0x14015C4F, 0x63066CD9, 0xFA0F3D63, 0x8D080DF5,
    0x3B6E20C8, 0x4C69105E, 0xD56041E4, 0xA2677172,
    0x3C03E4D1, 0x4B04D447, 0xD20D85FD, 0xA50AB56B,
    0x35B5A8FA, 0x42B2986C, 0xDBBBBBD6, 0xACBCCB40,
    0x32D86CE3, 0x45DF5C75, 0xDCD60DCF, 0xABD13D59,
    0x26D930AC, 0x51DE003A, 0xC8D75180, 0xBFD06116,
    0x21B4F4B5, 0x56B3C423, 0xCFBA9599, 0xB8BDA50F,
    0x2802B89E, 0x5F058808, 0xC60CD9B2, 0xB10BE924,
    0x2F6F7C87, 0x58684C11, 0xC1611DAB, 0xB6662D3D,
    0x76DC4190, 0x01DB7106, 0x98D220BC, 0xEFD5102A,
    0x71B18589, 0x06B6B51F, 0x9FBFE4A5, 0xE8B8D433,
    0x7807C9A2, 0x0F00F934, 0x9609A88E, 0xE10E9818,
    0x7F6A0DBB, 0x086D3D2D, 0x91646C97, 0xE6635C01,
    0x6B6B51F4, 0x1C6C6162, 0x856530D8, 0xF262004E,
    0x6C0695ED, 0x1B01A57B, 0x8208F4C1, 0xF50FC457,
    0x65B0D9C6, 0x12B7E950, 0x8BBEB8EA, 0xFCB9887C,
    0x62DD1DDF, 0x15DA2D49, 0x8CD37CF3, 0xFBD44C65,
    0x4DB26158, 0x3AB551CE, 0xA3BC0074, 0xD4BB30E2,
    0x4ADFA541, 0x3DD895D7, 0xA4D1C46D, 0xD3D6F4FB,
    0x4369E96A, 0x346ED9FC, 0xAD678846, 0xDA60B8D0,
    0x44042D73, 0x33031DE5, 0xAA0A4C5F, 0xDD0D7B49,
    0x5005713C, 0x270241AA, 0xBE0B1010, 0xC90C2086,
    0x5768B525, 0x206F85B3, 0xB966D409, 0xCE61E49F,
    0x5EDEF90E, 0x29D9C998, 0xB0D09822, 0xC7D7A8B4,
    0x59B33D17, 0x2EB40D81, 0xB7BD5C3B, 0xC0BA6CAD,
    0xEDB88320, 0x9ABFB3B6, 0x03B6E20C, 0x74B1D29A,
    0xEAD54739, 0x9DD277AF, 0x04DB2615, 0x73DC1683,
    0xE3630B12, 0x94643B84, 0x0D6D6A3E, 0x7A6A5AA8,
    0xE40ECF0B, 0x9309FF9D, 0x0A00AE27, 0x7D079EB1,
    0xF00F9344, 0x8708A3D2, 0x1E01F268, 0x6906C2FE,
    0xF762575D, 0x806567CB, 0x196C3671, 0x6E6B06E7,
    0xFED41B76, 0x89D32BE0, 0x10DA7A5A, 0x67DD4ACC,
    0xF9B9DF6F, 0x8EBEEFF9, 0x17B7BE43, 0x60B08ED5,
    0xD6D6A3E8, 0xA1D1937E, 0x38D8C2C4, 0x4FDFF252,
    0xD1BB67F1, 0xA6BC5767, 0x3FB506DD, 0x48B2364B,
    0xD80D2BDA, 0xAF0A1B4C, 0x36034AF6, 0x41047A60,
    0xDF60EFC3, 0xA867DF55, 0x316E8EEF, 0x4669BE79,
    0xCB61B38C, 0xBC66831A, 0x256FD2A0, 0x5268E236,
    0xCC0C7795, 0xBB0B4703, 0x220216B9, 0x5505262F,
    0xC5BA3BBE, 0xB2BD0B28, 0x2BB45A92, 0x5CB36A04,
    0xC2D7FFA7, 0xB5D0CF31, 0x2CD99E8B, 0x5BDEAE1D,
    0x9B64C2B0, 0xEC63F226, 0x756AA39C, 0x026D930A,
    0x9C0906A9, 0xEB0E363F, 0x72076785, 0x05005713,
    0x95BF4A82, 0xE2B87A14, 0x7BB12BAE, 0x0CB61B38,
    0x92D28E9B, 0xE5D5BE0D, 0x7CDCEFB7, 0x0BDBDF21,
    0x86D3D2D4, 0xF1D4E242, 0x68DDB3F8, 0x1FDA836E,
    0x81BE16CD, 0xF6B9265B, 0x6FB077E1, 0x18B74777,
    0x88085AE6, 0xFF0F6A70, 0x66063BCA, 0x11010B5C,
    0x8F659EFF, 0xF862AE69, 0x616BFFD3, 0x166CCF45,
    0xA00AE278, 0xD70DD2EE, 0x4E048354, 0x3903B3C2,
    0xA7672661, 0xD06016F7, 0x4969474D, 0x3E6E77DB,
    0xAED16A4A, 0xD9D65ADC, 0x40DF0B66, 0x37D83BF0,
    0xA9BCAE53, 0xDEDE9EC5, 0x47D7887F, 0x30D0BEE9,
    0xBDDA8B1E, 0xCADD2D88, 0x53D49032, 0x24D380A4,
    0xBA10D67B, 0xCDB7BAED, 0x54BE0977, 0x23B95EE1,
    0xB3AF4B50, 0xC4A87EC6, 0x5DA1F44C, 0x2AA62BDA,
    0xB4C36739, 0xC3C26BAF, 0x5ACB3535, 0x2DCC38A3
};

/**
 * @brief Calculates a CRC32 checksum using a lookup table.
 *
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
        crc = crcTable[(crc ^ bytes[i]) & 0xFF] ^ (crc >> 8);
    }

    return crc ^ 0xFFFFFFFF;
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
 *   Offset 4-5: Erase count (saturates at 65535)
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
     * @brief Checks if this header contains valid data.
     *
     * @return true if the magic number matches and dataLength is reasonable
     */
    bool isValid(size_t maxDataSize) const {
        return magic == SECTOR_MAGIC && dataLength <= maxDataSize;
    }

    /**
     * @brief Checks if this sector has been erased.
     * @return true if the magic number is 0xFFFFFFFF (erased flash)
     */
    bool isEmpty() const {
        return magic == 0xFFFFFFFF;
    }
};

// Ensure header size is as expected
static_assert(sizeof(SectorHeader) == 16,
    "SectorHeader must be exactly 16 bytes");

/**
 * @brief Describes a contiguous region of flash memory sectors.
 */
struct Partition {
    FlashGeometry geometry;
    size_t startSector;
    size_t numSectors;
    size_t totalSize;
    size_t sectorsPerBlock;
    size_t pagesPerSector;

    /**
     * @brief Initializes the partition state.
     *
     * @param geometry the Flash device's geometry
     * @param startSector the sector the partition starts at
     * @param numSectors the number of sectors in the partition
     */
    void init(FlashGeometry geometry, size_t startSector, size_t numSectors) {
        this->geometry = geometry;
        this->startSector = startSector;
        this->numSectors = numSectors;
        this->totalSize = numSectors * geometry.sectorSize;
        this->sectorsPerBlock = geometry.blockSize / geometry.sectorSize;
        this->pagesPerSector = geometry.sectorSize / geometry.pageSize;
    }
};

/**
 * @brief Runtime state for wear leveling tracking.
 */
struct LevelingState {
    uint32_t activeSector = 0;
    uint32_t currentSequence = 0;
    uint32_t writeCount = 0;
    uint32_t eraseCount = 0;
};

/**
 * @brief Round-robin sector selector.
 */
struct RoundRobinSelector {
    template<typename TStorage>
    static size_t selectSector(const TStorage& storage) {
        size_t offset = storage.state.activeSector
            - storage.partition.startSector;

        return storage.partition.startSector
            + ((offset + 1) % storage.partition.numSectors);
    }
};

/**
 * @brief Wear-leveled storage over a partition of flash sectors.
 *
 * The sector chosen for each write is determined by the sector selector,
 * which must provide a static method with the signature:
 *
 *   template<typename TStorage>
 *   static size_t selectSector(const TStorage& storage);
 *
 * returning the index of the sector to write to next. The selector must
 * never return the active sector, since it holds the only valid copy of the
 * data until the new write completes.
 *
 * @tparam TFlashDriver Driver type with read(), write(), eraseSector() and a static Geometry member
 * @tparam startSector Index of the first sector in the partition
 * @tparam numSectors Number of sectors in the partition. A partition must span at least two sectors.
 * @tparam TSelector Sector selector
 */
template<typename TFlashDriver, size_t startSector, size_t numSectors,
    typename TSelector = RoundRobinSelector>
class LeveledStorage {
    static_assert(numSectors >= 2,
        "A partition must span at least 2 sectors");

public:
    static constexpr size_t headerSize = sizeof(SectorHeader);
    static constexpr size_t pageSize = TFlashDriver::Geometry.pageSize;

    TFlashDriver* driver = nullptr;
    Partition partition;
    SectorHeader sectorCache[numSectors] = {};
    size_t maxDataSize;
    LevelingState state;

    Status init(TFlashDriver* driver) {
        if (!driver) {
            return Status::DriverNotSpecified;
        }

        if (TFlashDriver::Geometry.pageSize < headerSize) {
            return Status::PageSizeTooSmall;
        }

        if (TFlashDriver::Geometry.sectorSize % TFlashDriver::Geometry.pageSize != 0) {
            return Status::SectorSizeNotPageAligned;
        }

        this->driver = driver;
        this->partition.init(TFlashDriver::Geometry, startSector, numSectors);
        this->maxDataSize = TFlashDriver::Geometry.sectorSize - headerSize;
        this->state.activeSector = startSector;

        this->findActiveSector();

        return Status::Success;
    }

    Status write(const uint8_t* data, size_t size) {
        if (size == 0 || size > this->maxDataSize) {
            return Status::DataSizeOutOfBounds;
        }

        size_t target = TSelector::selectSector(*this);

        return this->writeToSector(target, data, size);
    }

    Status read(uint8_t* data, size_t maxSize, size_t* bytesRead) {
        return this->readAndVerify(this->state.activeSector, data, maxSize,
            bytesRead);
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
        size_t cacheIdx = sectorIdx - startSector;
        SectorHeader& cached = this->sectorCache[cacheIdx];
        uint16_t newEraseCount;

        if (cached.isValid(this->maxDataSize)) {
            // Saturate rather than wrap.
            // A count of 0xFFFF means maximally worn.
            // Wrapping back to 0 would understate the wear on a
            // heavily-erased sector, so the count is instead held at
            // the maximum and any further wear goes untracked.
            bool isSaturated = (cached.eraseCount == 0xFFFF);
            newEraseCount = isSaturated ? 0xFFFF : cached.eraseCount + 1;
        } else {
            // Empty or unpopulated: first erase.
            newEraseCount = 1;
        }

        size_t addr = sectorToAddress(sectorIdx);
        Status status = driver->eraseSector(addr);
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
        uint32_t highestSeq = 0;
        bool found = false;

        for (size_t i = startSector; i < startSector + numSectors; i++) {
            SectorHeader header;
            size_t cacheIdx = i - startSector;

            if (this->readHeader(i, &header) == Status::Success) {
                if (header.isEmpty() || header.isValid(this->maxDataSize)) {
                    this->sectorCache[cacheIdx] = header;
                }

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
        size_t cacheIdx = sectorIndex - startSector;
        const SectorHeader& cached = this->sectorCache[cacheIdx];

        if (cached.isValid(this->maxDataSize)) {
            *outEraseCount = cached.eraseCount;
            return Status::Success;
        }

        return Status::InvalidHeader;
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

        // Update cache: sector now holds valid data
        size_t cacheIdx = target - startSector;
        this->sectorCache[cacheIdx] = newHeader;

        this->state.activeSector = target;
        this->state.currentSequence = newHeader.sequenceNum;
        this->state.writeCount++;
        this->state.eraseCount++;

        return Status::Success;
    }
};

}
