// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Tread {

/**
 * @brief Converts a size in megabytes to bytes.
 *
 * @param n the size in megabytes
 * @return the size in bytes
 */
constexpr size_t MEGABYTES(size_t n) {
    return n * 1024 * 1024;
}

/**
 * @brief Lookup table for a byte-at-a-time CRC32.
 */
struct CRC32Table {
    uint32_t entries[256];
};

/**
 * @brief Builds the CRC32 lookup table for polynomial 0xEDB88320 (reversed representation).
 *
 * @return the lookup table for updateCRC32()
 */
constexpr CRC32Table makeCRC32Table() {
    CRC32Table table = {};

    for (uint32_t i = 0; i < 256; i++) {
        uint32_t crc = i;

        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1) ? (0xEDB88320 ^ (crc >> 1)) : (crc >> 1);
        }

        table.entries[i] = crc;
    }

    return table;
}

/**
 * @brief CRC32 lookup table.
 *
 * Generated at compile time.
 */
inline constexpr CRC32Table crcTable = makeCRC32Table();

/**
 * @brief Continues a CRC32 checksum over more bytes.
 *
 * @param crc the CRC32 of the bytes so far, or 0 to start
 * @param data the next bytes
 * @param length the number of bytes in data
 * @return the CRC32 of the bytes so far followed by data
 */
inline uint32_t updateCRC32(uint32_t crc, const uint8_t* data, size_t length) {
    crc ^= 0xFFFFFFFF;

    for (size_t i = 0; i < length; i++) {
        crc = crcTable.entries[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    }

    return crc ^ 0xFFFFFFFF;
}

/**
 * @brief Calculates the CRC32 checksum of a buffer.
 *
 * @param data the bytes to check
 * @param length the number of bytes to check
 * @return the CRC32 checksum
 */
inline uint32_t calculateCRC32(const uint8_t* data, size_t length) {
    return updateCRC32(0, data, length);
}

/**
 * @brief The result of a storage or driver operation.
 */
enum class Status {
    Success = 0,
    InvalidArgument,
    ReadError,
    WriteError,
    EraseError,
    ChecksumMismatch,
    NoData,
    DataSizeOutOfBounds,
    BufferTooSmall,
    VerifyFailed,
    NotInitialized,
    DriverNotSpecified,
    WriteAddressNotPageAligned,
    WriteSizeNotPageAligned,
    EraseAddressNotSectorAligned,
    OutOfBounds
};

/**
 * @brief Describes the layout of a flash device.
 */
struct FlashGeometry {
    /**
     * @brief The size of the smallest writeable unit in bytes.
     */
    size_t pageSize;

    /**
     * @brief The size of the smallest erasable unit in bytes.
     */
    size_t sectorSize;

    /**
     * @brief The size of a block in bytes.
     */
    size_t blockSize;
};

/**
 * @brief Magic number at the start of a record header.
 *
 * These bytes read as "TRD1" in a hex dump.
 *
 * An erased sector has all bits set to 1 (0xFF), so a non-0xFF magic
 * value indicates that the sector has been programmed.
 */
constexpr uint32_t RecordMagic = 0x31445254;

/**
 * @brief Header stored at the start of each record.
 *
 * Each record starts on a page boundary. Its payload follows the header immediately.
 */
struct RecordHeader {
    uint32_t magic;

    /**
     * @brief The sequence number of this record.
     */
    uint32_t sequence;

    /**
     * @brief Data length in bytes.
     */
    uint32_t length;

    /**
     * @brief CRC32 of the data.
     */
    uint32_t dataChecksum;

    /**
     * @brief CRC32 of the header fields.
     */
    uint32_t headerChecksum;

    /**
     * @brief Calculates the checksum of the header fields that precede headerChecksum.
     *
     * @return the CRC32 of magic, sequence, length, and dataChecksum
     */
    uint32_t calculateHeaderChecksum() const {
        return calculateCRC32((const uint8_t*) this,
            offsetof(RecordHeader, headerChecksum));
    }

    /**
     * @brief Checks whether this header has never been programmed.
     *
     * @return true if every byte of the header is 0xFF
     */
    bool isErased() const {
        return magic == 0xFFFFFFFF && sequence == 0xFFFFFFFF
            && length == 0xFFFFFFFF && dataChecksum == 0xFFFFFFFF
            && headerChecksum == 0xFFFFFFFF;
    }

    /**
     * @brief Checks whether the magic number and header checksum are correct.
     *
     * @return true if the header was programmed completely and has not been corrupted
     */
    bool isIntact() const {
        return magic == RecordMagic
            && headerChecksum == calculateHeaderChecksum();
    }
};

static_assert(sizeof(RecordHeader) == 20,
    "RecordHeader must be exactly 20 bytes");

/**
 * @brief Checks whether the first sequence number is newer than the second.
 *
 * Sequence numbers wrap around after 0xFFFFFFFF.
 * The result is correct if fewer than 2^31 writes separate the two values.
 *
 * @param a the sequence number to test
 * @param b the sequence number to compare it with
 * @return true if a is newer than b
 */
inline bool isNewerSequence(uint32_t a, uint32_t b) {
    return (int32_t) (a - b) > 0;
}

/**
 * @brief Describes a contiguous region of flash memory sectors.
 */
struct Partition {
    FlashGeometry geometry;

    /**
     * @brief The index of the partition's first sector.
     *
     * Counted from the start of flash.
     */
    size_t startSector;

    /**
     * @brief The number of sectors in the partition.
     */
    size_t numSectors;

    /**
     * @brief The size of the partition in bytes.
     */
    size_t totalSize;

    /**
     * @brief The number of sectors in a block.
     */
    size_t sectorsPerBlock;

    /**
     * @brief The number of pages in a sector.
     */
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
 * @brief A record found by a search.
 */
struct FoundRecord {
    size_t sector;

    /**
     * @brief The index of the page within the sector where the record starts.
     */
    size_t page;

    /**
     * @brief The record's header.
     */
    RecordHeader header;
};

/**
 * @brief Describes the records in a sector.
 */
struct SectorSummary {
    /**
     * @brief Whether the sector contains a record with an intact header.
     */
    bool hasRecords = false;

    /**
     * @brief The sequence number of the newest record.
     *
     * Only meaningful if hasRecords is true. Sequence numbers wrap around, so use isNewerSequence() to compare them.
     */
    uint32_t newestSequence = 0;

    /**
     * @brief The index of the first page after the last record in the sector.
     */
    size_t nextFreePage = 0;
};

/**
 * @brief Runtime state of a leveled storage partition.
 */
struct LevelingState {
    /**
     * @brief Whether the partition contains a record with correct checksums.
     */
    bool hasActiveRecord = false;

    /**
     * @brief Whether a newer record was stored but is corrupted.
     */
    bool hasDamagedNewerRecord = false;

    /**
     * @brief The sector containing the active record.
     */
    size_t activeSector = 0;

    /**
     * @brief The page within activeSector where the active record starts.
     */
    size_t activePage = 0;

    /**
     * @brief The header of the active record.
     *
     * Meaningful only if hasActiveRecord is true.
     */
    RecordHeader activeRecord = {};

    /**
     * @brief The sequence number to be used by the next write.
     */
    uint32_t nextSequence = 1;

    /**
     * @brief The number of records written by this instance.
     */
    uint32_t writeCount = 0;

    /**
     * @brief The number of sectors erased by this instance.
     */
    uint32_t eraseCount = 0;
};

/**
 * @brief Round-robin sector selector.
 */
struct RoundRobinSelector {
    /**
     * @brief Selects the next sector to use.
     *
     * Wraps around at the end of the partition.
     *
     * @param storage the storage instance
     * @return the index of the next sector to use
     */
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
 * @tparam TFlashDriver the flash driver
 * @tparam startSector the partition's first sector
 * @tparam numSectors the number of sectors in the partition, at least 2
 * @tparam TSelector the strategy for choosing a sector to erase when the active sector is full, such as RoundRobinSelector
 */
template<typename TFlashDriver, size_t startSector, size_t numSectors,
    typename TSelector = RoundRobinSelector>
struct LeveledStorage {
    static_assert(numSectors >= 2,
        "A partition must span at least 2 sectors");

    static constexpr size_t headerSize = sizeof(RecordHeader);
    static constexpr size_t pageSize = TFlashDriver::Geometry.pageSize;
    static constexpr size_t sectorSize = TFlashDriver::Geometry.sectorSize;
    static constexpr size_t pagesPerSector = sectorSize / pageSize;
    static constexpr size_t maxDataSize = sectorSize - headerSize;

    static_assert(pageSize >= headerSize,
        "A page must be large enough to contain a record header");
    static_assert(sectorSize % pageSize == 0,
        "The sector size must be a multiple of the page size");

    TFlashDriver* driver = nullptr;
    Partition partition = {};
    LevelingState state = {};

    /**
     * @brief Summaries for all sectors in the partition.
     */
    SectorSummary sectors[numSectors] = {};

    /**
     * @brief Scans the partition and finds the newest record.
     *
     * If the scan fails, the storage stays uninitialized, and read() and write() return NotInitialized.
     *
     * @param driver the flash driver to read and write with
     * @return Success, or the reason initialization failed
     */
    [[nodiscard]] Status init(TFlashDriver* driver) {
        if (!driver) {
            return Status::DriverNotSpecified;
        }

        this->driver = driver;
        this->partition.init(TFlashDriver::Geometry, startSector, numSectors);
        this->resetState();

        Status status = this->scanPartition();
        if (status == Status::Success) {
            status = this->findActiveRecord();
        }

        if (status != Status::Success) {
            this->driver = nullptr;
            this->resetState();
        }

        return status;
    }

    /**
     * @brief Stores data as a new record.
     *
     * If identical data has already been written to the active record,
     * nothing is written.
     *
     * @param data the bytes to store
     * @param size the number of bytes to store, from 1 to maxDataSize
     * @return Success, or the reason the write failed
     */
    [[nodiscard]] Status write(const uint8_t* data, size_t size) {
        if (!this->driver) {
            return Status::NotInitialized;
        }

        if (size == 0 || size > maxDataSize) {
            return Status::DataSizeOutOfBounds;
        }

        uint32_t checksum = calculateCRC32(data, size);
        bool unchanged = false;
        Status status = this->isUnchanged(data, size, checksum, &unchanged);
        if (status != Status::Success || unchanged) {
            return status;
        }

        size_t sector = 0;
        size_t page = 0;
        status = this->chooseRecordLocation(pagesForRecord(size), &sector, &page);
        if (status != Status::Success) {
            return status;
        }

        return this->writeRecord(sector, page, data, size, checksum);
    }

    /**
     * @brief Reads the data stored in the active record.
     *
     * The buffer must be at least as large as the stored data,
     * which is state.activeRecord.length.
     *
     * @param data the buffer to read into
     * @param maxSize the size of the buffer, in bytes
     * @param bytesRead set to the number of bytes read, or 0 if the read fails. May be null.
     * @return Success, or the reason the read failed
     */
    [[nodiscard]] Status read(uint8_t* data, size_t maxSize, size_t* bytesRead) {
        setBytesRead(bytesRead, 0);

        if (!this->driver) {
            return Status::NotInitialized;
        }

        if (!this->state.hasActiveRecord) {
            return Status::NoData;
        }

        size_t length = this->state.activeRecord.length;
        if (length > maxSize) {
            return Status::BufferTooSmall;
        }

        size_t address = this->dataAddress(this->state.activeSector,
            this->state.activePage);

        Status status = this->driver->read(address, data, length);
        if (status != Status::Success) {
            return status;
        }

        if (calculateCRC32(data, length) != this->state.activeRecord.dataChecksum) {
            return Status::ChecksumMismatch;
        }

        setBytesRead(bytesRead, length);

        return Status::Success;
    }

    /**
     * @brief Calculates the number of pages occupied by a record.
     *
     * @param size the length of the record's payload in bytes
     * @return the number of pages needed for the header and payload
     */
    static constexpr size_t pagesForRecord(size_t size) {
        return (headerSize + size + pageSize - 1) / pageSize;
    }

    /**
     * @brief Stores a count in an optional output parameter.
     *
     * @param bytesRead the output parameter, which may be null
     * @param count the value to store
     */
    static void setBytesRead(size_t* bytesRead, size_t count) {
        if (bytesRead) {
            *bytesRead = count;
        }
    }

    /**
     * @brief Calculates the address of the start of a sector.
     *
     * @param sector the index of the sector
     * @return the sector's address on the flash device
     */
    size_t sectorToAddress(size_t sector) const {
        return sector * sectorSize;
    }

    /**
     * @brief Calculates the address of a page within a sector.
     *
     * @param sector the index of the sector
     * @param page the index of the page within the sector
     * @return the page's address on the flash device
     */
    size_t recordAddress(size_t sector, size_t page) const {
        return this->sectorToAddress(sector) + page * pageSize;
    }

    /**
     * @brief Calculates the address of a record's data.
     *
     * @param sector the index of the sector that contains the record
     * @param page the index of the page where the record starts
     * @return the address on the flash device of the first byte after the record's header
     */
    size_t dataAddress(size_t sector, size_t page) const {
        return this->recordAddress(sector, page) + headerSize;
    }

    /**
     * @brief Checks whether a sector belongs to the partition.
     *
     * @param sector the index of the sector
     * @return true if the sector is within the partition
     */
    bool isInPartition(size_t sector) const {
        return sector >= startSector && sector < startSector + numSectors;
    }

    /**
     * @brief Checks whether the selector may choose a sector to erase.
     *
     * @param sector the index of the sector
     * @return true if the sector is within the partition and does not contain the active record
     */
    bool isSelectable(size_t sector) const {
        if (!this->isInPartition(sector)) {
            return false;
        }

        return !this->state.hasActiveRecord || sector != this->state.activeSector;
    }

    /**
     * @brief Looks up the summary for a sector.
     *
     * @param sector the index of the sector, which must be within the partition
     * @return the sector's summary
     */
    SectorSummary& summaryOf(size_t sector) {
        return this->sectors[sector - startSector];
    }

    /**
     * @brief Looks up the summary for a sector.
     *
     * @param sector the index of the sector, which must be within the partition
     * @return the sector's summary
     */
    const SectorSummary& summaryOf(size_t sector) const {
        return this->sectors[sector - startSector];
    }

    /**
     * @brief Clears all runtime state.
     */
    void resetState() {
        this->state = {};
        this->state.activeSector = startSector;

        for (size_t i = 0; i < numSectors; i++) {
            this->sectors[i] = {};
        }
    }

    /**
     * @brief Reads the record header at the start of a page.
     *
     * @param sector the index of the sector
     * @param page the index of the page within the sector
     * @param header the header to read into
     * @return Success, or the driver's read error
     */
    Status readRecordHeader(size_t sector, size_t page,
        RecordHeader* header) const {
        return this->driver->read(this->recordAddress(sector, page),
            (uint8_t*) header, headerSize);
    }

    /**
     * @brief Checks whether record fits in its sector.
     *
     * @param header the record header to check
     * @param page the index of the page at which the header starts
     * @return true if the header is intact and its record ends within the sector
     */
    bool isValidRecordHeader(const RecordHeader& header, size_t page) const {
        if (!header.isIntact()) {
            return false;
        }

        if (header.length == 0 || header.length > maxDataSize) {
            return false;
        }

        return page + pagesForRecord(header.length) <= pagesPerSector;
    }

    /**
     * @brief Calls a visitor for each record in a sector that has a valid header.
     *
     * The scan stops at the first erased header. A page whose header is not valid is skipped.
     *
     * @param sector the index of the sector
     * @param nextFreePage set to the index of the page after the last record, if not null
     * @param visit called with the page index and header of each record
     * @return Success, or the driver's read error
     */
    template<typename TVisitor>
    Status visitRecords(size_t sector, size_t* nextFreePage,
        TVisitor visit) const {
        size_t page = 0;

        while (page < pagesPerSector) {
            RecordHeader header;
            Status status = this->readRecordHeader(sector, page, &header);
            if (status != Status::Success) {
                return status;
            }

            if (header.isErased()) {
                break;
            }

            if (this->isValidRecordHeader(header, page)) {
                visit(page, header);
                page += pagesForRecord(header.length);
            } else {
                page++;
            }
        }

        if (nextFreePage) {
            *nextFreePage = page;
        }

        return Status::Success;
    }

    /**
     * @brief Scans the partition to build a summary of all sectors and determine the next sequence number.
     *
     * @return Success or the driver's read error
     */
    [[nodiscard]] Status scanPartition() {
        for (size_t sector = startSector; sector < startSector + numSectors;
            sector++) {
            Status status = this->scanSector(sector);
            if (status != Status::Success) {
                return status;
            }
        }

        this->updateNextSequence();

        return Status::Success;
    }

    /**
     * @brief Builds a summary of a sector.
     *
     * @param sector the index of the sector
     * @return Success, or the driver's read error
     */
    [[nodiscard]] Status scanSector(size_t sector) {
        SectorSummary& summary = this->summaryOf(sector);

        return this->visitRecords(sector, &summary.nextFreePage,
            [&summary](size_t, const RecordHeader& header) {
                if (!summary.hasRecords
                    || isNewerSequence(header.sequence, summary.newestSequence)) {
                    summary.hasRecords = true;
                    summary.newestSequence = header.sequence;
                }
            });
    }

    /**
     * @brief Sets the next sequence number.
     */
    void updateNextSequence() {
        bool found = false;
        uint32_t newest = 0;

        for (size_t i = 0; i < numSectors; i++) {
            const SectorSummary& summary = this->sectors[i];
            if (!summary.hasRecords) {
                continue;
            }

            if (!found || isNewerSequence(summary.newestSequence, newest)) {
                newest = summary.newestSequence;
                found = true;
            }
        }

        if (found) {
            this->state.nextSequence = newest + 1;
        }
    }

    /**
     * @brief Finds the active record.
     *
     * The active record is the newest record whose data checksum is valid.
     *
     * When the newest record's payload is damaged, for example by a
     * power loss during a write, the next older record is checked,
     * and so on.
     *
     * The number of attempts is limited to the number of records
     * that can be stored in the partition.
     *
     * @return Success, or the driver's read error
     */
    [[nodiscard]] Status findActiveRecord() {
        bool hasBound = false;
        uint32_t bound = 0;

        for (size_t attempt = 0; attempt < numSectors * pagesPerSector;
            attempt++) {
            FoundRecord candidate = {};
            bool found = false;
            Status status = this->findNewestRecord(hasBound, bound, &candidate,
                &found);
            if (status != Status::Success || !found) {
                return status;
            }

            uint32_t checksum = 0;
            status = this->checksumPayload(candidate.sector, candidate.page,
                candidate.header.length, &checksum);
            if (status != Status::Success) {
                return status;
            }

            if (checksum == candidate.header.dataChecksum) {
                this->setActiveRecord(candidate.sector, candidate.page,
                    candidate.header);
                return Status::Success;
            }

            this->state.hasDamagedNewerRecord = true;
            hasBound = true;
            bound = candidate.header.sequence;
        }

        return Status::Success;
    }

    /**
     * @brief Finds the newest record with a valid header, optionally older than a bound.
     *
     * @param hasBound true to consider only records older than bound
     * @param bound the sequence number that records must be older than
     * @param newest set to the newest record found
     * @param found set to true if a record was found
     * @return Success, or the driver's read error
     */
    Status findNewestRecord(bool hasBound, uint32_t bound,
        FoundRecord* newest, bool* found) const {
        *found = false;

        for (size_t sector = startSector; sector < startSector + numSectors;
            sector++) {
            Status status = this->visitRecords(sector, nullptr,
                [&](size_t page, const RecordHeader& header) {
                    if (hasBound && !isNewerSequence(bound, header.sequence)) {
                        return;
                    }

                    if (!*found || isNewerSequence(header.sequence,
                        newest->header.sequence)) {
                        *newest = {sector, page, header};
                        *found = true;
                    }
                });

            if (status != Status::Success) {
                return status;
            }
        }

        return Status::Success;
    }

    /**
     * @brief Calculates the checksum of a record's payload by reading it from flash.
     *
     * @param sector the index of the sector that contains the record
     * @param page the index of the page where the record starts
     * @param length the length of the payload, in bytes
     * @param checksum set to the CRC32 of the stored payload
     * @return Success, or the driver's read error
     */
    Status checksumPayload(size_t sector, size_t page, size_t length,
        uint32_t* checksum) const {
        size_t payloadAddress = this->dataAddress(sector, page);
        uint32_t crc = 0;

        auto addToChecksum = [&crc](const uint8_t* chunk, size_t, size_t chunkLength) {
            crc = updateCRC32(crc, chunk, chunkLength);
            return true;
        };

        Status status = this->readChunks(payloadAddress, length, addToChecksum);
        *checksum = crc;

        return status;
    }

    /**
     * @brief Records the location and header of the active record.
     *
     * @param sector the index of the sector that contains the record
     * @param page the index of the page where the record starts
     * @param header the record's header
     */
    void setActiveRecord(size_t sector, size_t page,
        const RecordHeader& header) {
        this->state.hasActiveRecord = true;
        this->state.activeSector = sector;
        this->state.activePage = page;
        this->state.activeRecord = header;
    }

    /**
     * @brief Checks if the data is different from what is stored in the active record.
     *
     * @param data the bytes to compare
     * @param size the number of bytes to compare
     * @param checksum the CRC32 of data
     * @param result set to true if the active record contains the same bytes
     * @return Success, or the driver's read error
     */
    Status isUnchanged(const uint8_t* data, size_t size, uint32_t checksum,
        bool* result) const {
        *result = false;

        const RecordHeader& active = this->state.activeRecord;
        if (!this->state.hasActiveRecord || active.length != size
            || active.dataChecksum != checksum) {
            return Status::Success;
        }

        size_t address = this->dataAddress(this->state.activeSector,
            this->state.activePage);

        return this->matchesFlash(address, data, size, result);
    }

    /**
     * @brief Chooses where to write a new record.
     *
     * The record is appended to the active sector if it fits.
     * If not, the selector chooses a sector and it is erased.
     *
     * @param pages the number of pages the record occupies
     * @param sector set to the index of the sector to write to
     * @param page set to the index of the page at which the record starts
     * @return Success, InvalidArgument if the selector chose a sector it must not erase, or the driver's error
     */
    [[nodiscard]] Status chooseRecordLocation(size_t pages, size_t* sector,
        size_t* page) {
        bool append = false;
        Status status = this->canAppend(pages, &append);
        if (status != Status::Success) {
            return status;
        }

        if (append) {
            *sector = this->state.activeSector;
            *page = this->summaryOf(*sector).nextFreePage;
            return Status::Success;
        }

        *sector = TSelector::selectSector(*this);
        *page = 0;

        if (!this->isSelectable(*sector)) {
            return Status::InvalidArgument;
        }

        return this->eraseSector(*sector);
    }

    /**
     * @brief Checks whether a record can be appended to the active sector.
     *
     * A record can be appended if the active sector contains the
     * active record and has enough erased pages after its last record.
     *
     * @param pages the number of pages the record occupies
     * @param result set to true if the record can be appended
     * @return Success, or the driver's read error
     */
    Status canAppend(size_t pages, bool* result) const {
        *result = false;

        if (!this->state.hasActiveRecord) {
            return Status::Success;
        }

        size_t sector = this->state.activeSector;
        size_t page = this->summaryOf(sector).nextFreePage;
        if (page + pages > pagesPerSector) {
            return Status::Success;
        }

        return this->isErased(this->recordAddress(sector, page),
            pages * pageSize, result);
    }

    /**
     * @brief Checks whether a range of flash is erased.
     *
     * @param address the address of the start of the range
     * @param size the length of the range, in bytes
     * @param result set to true if every byte in the range is 0xFF
     * @return Success, or the driver's read error
     */
    Status isErased(size_t address, size_t size, bool* result) const {
        bool erased = true;
        Status status = this->readChunks(address, size,
            [&erased](const uint8_t* chunk, size_t, size_t length) {
                for (size_t i = 0; i < length && erased; i++) {
                    erased = chunk[i] == 0xFF;
                }

                return erased;
            });

        *result = status == Status::Success && erased;

        return status;
    }

    /**
     * @brief Erases a sector and clears its summary.
     *
     * @param sector the index of the sector
     * @return Success, or the driver's erase error
     */
    [[nodiscard]] Status eraseSector(size_t sector) {
        Status status = this->driver->eraseSector(this->sectorToAddress(sector));
        if (status != Status::Success) {
            return status;
        }

        this->summaryOf(sector) = {};
        this->state.eraseCount++;

        return Status::Success;
    }

    /**
     * @brief Builds the header for a new record.
     *
     * @param size the length of the payload, in bytes
     * @param checksum the CRC32 of the payload
     * @return a complete header, including its own checksum
     */
    RecordHeader makeHeader(size_t size, uint32_t checksum) const {
        RecordHeader header = {RecordMagic, this->state.nextSequence,
            (uint32_t) size, checksum, 0};
        header.headerChecksum = header.calculateHeaderChecksum();

        return header;
    }

    /**
     * @brief Writes a new record and makes it the active record.
     *
     * @param sector the index of the sector to write to
     * @param page the index of the page at which the record starts
     * @param data the record's payload
     * @param size the length of the payload, in bytes
     * @param checksum the CRC32 of the payload
     * @return Success, or the reason the write failed
     */
    [[nodiscard]] Status writeRecord(size_t sector, size_t page,
        const uint8_t* data,
        size_t size, uint32_t checksum) {
        RecordHeader header = this->makeHeader(size, checksum);

        // A failed write may still leave a header on the flash, so its sequence number and pages are never reused.
        this->state.nextSequence++;
        this->summaryOf(sector).nextFreePage = page + pagesForRecord(size);

        size_t address = this->recordAddress(sector, page);
        Status status = this->programRecord(address, header, data);
        if (status == Status::Success) {
            status = this->verifyRecord(address, header, data);
        }

        if (status != Status::Success) {
            return status;
        }

        this->commitRecord(sector, page, header);

        return Status::Success;
    }

    /**
     * @brief Reads back a record and compares it with what was written.
     *
     * @param address the address of the record's first page
     * @param header the header that was programmed
     * @param data the payload that was programmed
     * @return Success, VerifyFailed if the flash differs, or the driver's read error
     */
    Status verifyRecord(size_t address, const RecordHeader& header,
        const uint8_t* data) const {
        bool matches = false;
        Status status = this->matchesFlash(address, (const uint8_t*) &header,
            headerSize, &matches);
        if (status == Status::Success && matches) {
            status = this->matchesFlash(address + headerSize, data,
                header.length, &matches);
        }

        if (status != Status::Success) {
            return status;
        }

        return matches ? Status::Success : Status::VerifyFailed;
    }

    /**
     * @brief Checks whether a range of flash contains the expected bytes.
     *
     * @param address the address of the start of the range
     * @param expected the bytes that the range should contain
     * @param size the length of the range, in bytes
     * @param result set to true if the flash matches
     * @return Success, or the driver's read error
     */
    Status matchesFlash(size_t address, const uint8_t* expected, size_t size,
        bool* result) const {
        bool matches = true;
        Status status = this->readChunks(address, size,
            [&](const uint8_t* chunk, size_t offset, size_t length) {
                matches = memcmp(chunk, expected + offset, length) == 0;
                return matches;
            });

        *result = status == Status::Success && matches;

        return status;
    }

    /**
     * @brief Reads a range of flash in chunks of up to one page.
     *
     * @param address the address of the start of the range
     * @param size the length of the range, in bytes
     * @param visit called with each chunk, its offset within the range, and its length. Returning false stops the reading.
     * @return Success, or the driver's read error
     */
    template<typename TVisitor>
    Status readChunks(size_t address, size_t size, TVisitor visit) const {
        uint8_t buffer[pageSize];
        size_t offset = 0;

        while (offset < size) {
            size_t length = size - offset < pageSize ? size - offset : pageSize;
            Status status = this->driver->read(address + offset, buffer, length);
            if (status != Status::Success) {
                return status;
            }

            if (!visit(buffer, offset, length)) {
                break;
            }

            offset += length;
        }

        return Status::Success;
    }

    /**
     * @brief Programs a record's header and payload.
     *
     * Starts at a page boundary.
     *
     * @param address the address of the record's first page
     * @param header the record's header
     * @param data the record's payload
     * @return Success, or the driver's write error
     */
    [[nodiscard]] Status programRecord(size_t address,
        const RecordHeader& header,
        const uint8_t* data) {
        size_t size = header.length;
        size_t firstLength = size < pageSize - headerSize
            ? size : pageSize - headerSize;

        Status status = this->programPage(address, (const uint8_t*) &header,
            headerSize, data, firstLength);
        if (status != Status::Success) {
            return status;
        }

        size_t remaining = size - firstLength;
        size_t fullPagesLength = remaining - remaining % pageSize;
        size_t nextAddress = address + pageSize;

        if (fullPagesLength > 0) {
            status = this->driver->write(nextAddress, data + firstLength,
                fullPagesLength);
            if (status != Status::Success) {
                return status;
            }
        }

        size_t lastLength = remaining - fullPagesLength;
        if (lastLength == 0) {
            return Status::Success;
        }

        return this->programPage(nextAddress + fullPagesLength, nullptr, 0,
            data + firstLength + fullPagesLength, lastLength);
    }

    /**
     * @brief Writes a whole page.
     *
     * The write include the prefix (such as a record header),
     * the data, and then 0xFF in the page's remaining bytes.
     *
     * @param address the address of the page
     * @param prefix the bytes at the start of the page, which may be null if prefixLength is 0
     * @param prefixLength the number of prefix bytes
     * @param data the bytes that follow the prefix
     * @param length the number of data bytes. The prefix and data together must fit in one page.
     * @return Success, or the driver's write error
     */
    [[nodiscard]] Status programPage(size_t address, const uint8_t* prefix,
        size_t prefixLength, const uint8_t* data, size_t length) {
        uint8_t pageBuffer[pageSize];

        if (prefixLength > 0) {
            memcpy(pageBuffer, prefix, prefixLength);
        }

        memcpy(pageBuffer + prefixLength, data, length);
        memset(pageBuffer + prefixLength + length, 0xFF,
            pageSize - prefixLength - length);

        return this->driver->write(address, pageBuffer, pageSize);
    }

    /**
     * @brief Activates a newly written record.
     *
     * @param sector the index of the sector that contains the record
     * @param page the index of the page where the record starts
     * @param header the record's header
     */
    void commitRecord(size_t sector, size_t page, const RecordHeader& header) {
        SectorSummary& summary = this->summaryOf(sector);
        summary.hasRecords = true;
        summary.newestSequence = header.sequence;

        this->setActiveRecord(sector, page, header);
        this->state.hasDamagedNewerRecord = false;
        this->state.writeCount++;
    }
};

}
