/**
 * @file sector-header.hpp
 * @brief Sector header structure containing wear leveling metadata
 *
 * The beginning of each sector contains a 16-byte header that
 * provides metadata for wear leveling. A sector header includes:
 *     1. erase count
 *     2. data length
 *     3. sequenceNum number
 *     4. a checksum for integrity.
 */

#pragma once

#include <cstdint>
#include <cstddef>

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
