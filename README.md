# Flash Wear Leveler

A portable header-only wear leveling library for NOR-based flash devices, designed for embedded platforms. This library is currently an experiment by Colin Clark and was created with extensive use of GLM-5.1.

Currently, the library supports two different strategies for wear leveling:

1. Round-robin leveling, which optimizes for relatively infrequent changes, such as calibration data
2. Erase-counting leveling, for frequent changes to data such as logs and user interface state

## Quick Start

### Compiling the library

```bash
./compile.sh
```

### Running the unit tests

```bash
./run-tests.sh
```

## Flash Leveling Strategies

### 1. Round Robin Leveler

For calibration values, settings, or any data that changes rarely:

```cpp
#include "round-robin-storage.hpp"

MyFlashDriver flash;
auto p = Partition::forRegion<MyFlashDriver>({
    .startSector = 0,
    .numSectors = 2
});

RoundRobinStorage<MyFlashDriver> calibrationStorage;
calibrationStorage.init(&flash, p);

// Write
uint8_t calData[100] = { ... };
calibrationStorage.write(calData, sizeof(calData));

// Read
uint8_t buffer[100];
size_t bytesRead = 0;
calibrationStorage.read(buffer, sizeof(buffer), &bytesRead);
```

This strategy writes data consecutively across configured sectors. Each write targets the next sector in sequence, keeping erase counts balanced.

### 3. Erase-Counting Leveler

For UI state, logs, or any data that changes often:

```cpp
#include "erase-counting-storage.hpp"

MyFlashDriver flash;
auto p = Partition::forRegion<MyFlashDriver>({
    .startSector = 2,
    .numSectors = 8
});

EraseCountingStorage<MyFlashDriver> stateStorage;
stateStorage.init(&flash, p);

// Write
uint8_t stateData[50] = { ... };
stateStorage.write(stateData, sizeof(stateData));

// Read back
uint8_t buffer[50];
size_t bytesRead = 0;
stateStorage.read(buffer, sizeof(buffer), &bytesRead);
```

This strategy takes into account the erase count of each sector, choosing the sector with the lowest erase count. It break ties between sectors that have the same number of erases by overwriting the oldest data. EraseCountingStorage distributes wear more evenly across all sectors.

## Defining a Custom Flash Driver

Any struct with the following interface works:

```cpp
struct MyFlashDriver {
    static constexpr FlashGeometry Geometry = {
        .pageSize   = 256,
        .sectorSize = 4096,
        .blockSize  = 65536,
        .totalSize  = 16777216  // 16MB
    };

    Status read(size_t address, void* data, size_t size);
    Status write(size_t address, const void* data, size_t size);
    Status eraseSector(size_t sector_address);
};
```

See `drivers/mock/` for a simulated driver, which is used in the unit tests.

## API Reference

### Geometry & Partitions

A Flash storage device is described by the `FlashGeometry` structure, which specifies the essential information about the size and layout of the device.

```cpp
struct FlashGeometry {
    size_t pageSize;
    size_t sectorSize;
    size_t blockSize;
    size_t totalSize;
};
```

The `StorageRegion` structure defines a region within the overall Flash device to use for storage. `Partition` combines a particular `FlashGeometry` with a `Storage` region, providing the calculations required to read to and write from a region of the flash device.

```cpp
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
    static Partition forRegion(StorageRegion region);
};
```

### Leveling State

Both leveling strategies expose their state publicly:

```cpp
struct LevelingState {
    uint32_t activeSector = 0;
    uint32_t currentSequence = 0;
    uint32_t writeCount = 0;
    uint32_t eraseCount = 0;
};
```

### Sector Structure

Each sector contains a 16-byte header followed by data:

```
| Header (16B)    | Data Area (4080 bytes max) |
|-----------------|----------------------------|
| magic (4B)      | Your data                  |
| eraseCount (2B) |                            |
| dataLength (2B) |                            |
| sequenceNum (4B)|                            |
| checksum (4B)   |                            |
```


## Limitations

- Maximum data size per write: `sectorSize - 16` bytes (4080 for 4KB sectors)
- No support for data spanning multiple sectors
- No power-loss protection (not required for this use case)
- No bad block management (NOR flash typically doesn't need it)
