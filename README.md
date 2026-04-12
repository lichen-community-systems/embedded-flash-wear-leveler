# Treading Lightly

A portable header-only C++ library for wear leveling NOR-based flash devices, designed for embedded platforms. This library is an experiment by Colin Clark and was created with extensive use of GLM-5.1.

Currently, the library supports two different strategies for wear leveling:

1. Round-robin leveling, which optimizes for relatively infrequent changes, such as calibration data
2. Erase-counting leveling, for frequent changes to data such as logs and user interface state

## Design Constraints

* The maximum data size that can be stored is equal to the sector size of the flash memory minus 16 bytes for the leveling header. For flash memory that has 4KB sectors, this means the size of stored data can be no larger than 4080 bytes.
* By extension, this means that data cannot span multiple sectors.
* Power loss prevention and bad block management is not implemented.

## Quick Start

### Including in Your Project

The library is available as a single header file. Copy it into your project alongside the driver for your platform. For example:

```cpp
#include "tread.hpp"
#include "rp-pico-flash-driver.hpp"  // or daisy-flash-driver.hpp, or your own

using namespace Tread;
```

### Building with CMake

The library can also be linked with CMake-based projects. To do so, specify the platform-specific driver in your firmware's CMake build file:

```cmake
add_subdirectory(lib/tread/rp-pico)
target_link_libraries(your-app PRIVATE tread)
```

## Choosing a Flash Driver

There are currently two drivers supported: one for the [RP2040, RP2350, and RP2354 microcontrollers](https://www.raspberrypi.com/documentation/pico-sdk/), and another that runs on the [Daisy platform](https://github.com/electro-smith/libDaisy).

### RP2xxx

The ```RPPicoFlashDriver``` class is initialized with the total size of flash storage via its ```init()``` method:

```cpp
RPPicoFlashDriver flash;
flash.init(MEGABYTES(8));
```

### Daisy (Electro-Smith)

The ```DaisyFlashDriver``` wraps libDaisy's ```QSPIHandle``` for the on-board IS25LP080D flash. The QSPI handle is managed by libDaisy's board initialization, so it is passed to the driver's ```init()``` method:

```cpp
#include "daisy-flash-driver.hpp"
#include "daisy_seed.h"

DaisySeed hw;
hw.Init();

DaisyFlashDriver flash;
flash.init(&hw.qspi, MEGABYTES(1));
```

## Defining a Partition

The ```Partition``` class defines a section of flash memory to be used by a storage strategy. It takes the driver's ```FlashGeometry``` and a ```StorageRegion``` specification, which defines the index of the sector that the partition should start at and the number of sectors it should span.

```cpp
Partition p = Partition::forRegion(MyFlashDriver::Geometry, {
    .startSector = 2,
    .numSectors = 8
});
```

## Creating a Leveled Storage Instance

### Round Robin Storage

The round robin leveling stragegy writes data consecutively across the specified Partition's sectors. It's intended for calibration values, settings, or any data that changes rarely, where you generally might only allocate a few sectors to level a small amount of wear.

```cpp
#include "tread.hpp"

using namespace Tread;

MyFlashDriver flash;
flash.init();
auto p = Partition::forRegion(MyFlashDriver::Geometry, {
    .startSector = 0,
    .numSectors = 2
});

RoundRobinStorage<MyFlashDriver> calibrationStorage;
calibrationStorage.init(&flash, p);
```

### Erase-Counting Storage

The erase-counting leveling strategy takes into account the erase count of each sector, choosing the sector with the lowest erase count. It breaks ties between sectors that have the same number of erases by overwriting the oldest data. EraseCountingStorage distributes wear more evenly across all sectors. It is intended to be used for user interface state, logs, or other data that changes frequently.

```cpp
#include "tread.hpp"

using namespace Tread;

MyFlashDriver flash;
flash.init();
auto p = Partition::forRegion(MyFlashDriver::Geometry, {
    .startSector = 2,
    .numSectors = 8
});

EraseCountingStorage<MyFlashDriver> stateStorage;
stateStorage.init(&flash, p);
```

## Reading and Writing to Leveled Storage

All LeveledStorage classes provide a standard API for writing to, reading from, and erasing flash memory:

```cpp
Status read(size_t address, uint8_t* data, size_t size);
Status write(size_t address, const uint8_t* data, size_t size);
Status eraseSector(size_t address);
Status format();
```

### Example

```cpp
// Write data to flash storage.
uint8_t calData[100] = { ... };
calibrationStorage.write(calData, sizeof(calData));

// Read the last saved data from flash storage.
uint8_t buffer[100];
size_t bytesRead = 0;
calibrationStorage.read(buffer, sizeof(buffer), &bytesRead);

// Erase all data from the flash storage partition.
calibrationStorage.format();
```

## Defining a Custom Flash Driver

It is relatively straightforward to define a new flash driver. Implementers need to specify the appropriate size information for the flash storage in a ```FlashGeometry``` struct, including:

1. Page size (the smallest write unit), in bytes
2. Sector size (the smallest erase unit), in bytes
3. Block size, in bytes

The total size of the flash storage is passed to the driver's ```init()``` method at runtime, rather than being part of the geometry.

Any struct with the following interface will work:

```cpp
struct MyFlashDriver {
    static constexpr Tread::FlashGeometry Geometry = {
        .pageSize   = 256,
        .sectorSize = 4096,
        .blockSize  = 65536
    };

    size_t totalSize = 0;

    void init(size_t totalSize = 16777216) {
        this->totalSize = totalSize;
    }

    Tread::Status read(size_t address, uint8_t* data, size_t size);
    Tread::Status write(size_t address, const uint8_t* data, size_t size);
    Tread::Status eraseSector(size_t address);
};
```

## API Reference

### Geometry & Partitions

A Flash storage device is described by the `FlashGeometry` structure, which specifies the essential information about the size and layout of the device.

```cpp
struct FlashGeometry {
    size_t pageSize;
    size_t sectorSize;
    size_t blockSize;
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

    static Partition forRegion(FlashGeometry geometry, StorageRegion region);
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

| Offset | Size               | Field       |
|--------|--------------------|-------------|
| 0-3    | 4B                 | magic       |
| 4-5    | 2B                 | eraseCount  |
| 6-7    | 2B                 | dataLength  |
| 8-11   | 4B                 | sequenceNum |
| 12-15  | 4B                 | checksum    |
| 16+    | <= SectorSize - 16 | Your data   |

## Contributing

### Responsibilities

When you write software using AI, you are still responsible for the code you create with it. We expect all contributors to fully understand and be able to explain the code you've developed, and to articulate the rationale for decisions you've made. If you aren't familiar with your code, please don't submit a pull request.

This project will not accept code submitted by non-human agents.

### Compiling the library

```bash
./compile.sh
```

### Running the unit tests

```bash
./run-tests.sh
```
