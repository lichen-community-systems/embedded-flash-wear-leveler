#pragma once

#include <cstddef>
#include <cstdint>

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
