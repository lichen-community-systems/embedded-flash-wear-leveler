#pragma once

#include <cstddef>
#include <cstdint>

struct FlashGeometry {
    size_t pageSize;
    size_t sectorSize;
    size_t blockSize;
    size_t totalSize;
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

    template<typename TDriver>
    static Partition forRegion(StorageRegion region) {
        Partition p;
        p.geometry = TDriver::Geometry;
        p.region = region;
        p.totalSize = region.numSectors * p.geometry.sectorSize;
        p.sectorsPerBlock = p.geometry.blockSize / p.geometry.sectorSize;
        p.pagesPerSector = p.geometry.sectorSize / p.geometry.pageSize;

        return p;
    }
};
