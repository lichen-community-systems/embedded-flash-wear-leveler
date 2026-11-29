# Treading Lightly

A portable header-only C++ library for wear leveling NOR-based embedded flash devices. This was created using GLM 5.1 and 5.3, but has significantly directed, code reviewed, and hand-edited.

The library uses round-robin leveling. Each write targets the next sector in the partition, spreading wear evenly across all sectors.

Sector selection is implemented as a template parameter so that alternative implementations can be configured at compile time.

## Design Constraints

* The maximum data size that can be stored is equal to the sector size of the flash memory minus 16 bytes for the leveling header. For flash memory that has 4KB sectors, this means the size of stored data can be no larger than 4080 bytes.
* By extension, this means that data cannot span multiple sectors.
* Power loss prevention and bad block management is not implemented.

## Quick Start

### Including Library Header Files

The library is available as a single header file. Copy it into your project alongside the driver for your platform, and compile your project as C++17 or later. For example:

```cpp
#include "tread.hpp"
#include "rp-pico-flash-driver.hpp"

using namespace Tread;
```

### Building with CMake

For CMake-based projects, specify the platform-specific driver in your firmware's CMake build file:

```cmake
add_subdirectory(lib/tread/rp-pico)
target_link_libraries(your-app PRIVATE tread)
```

## Choosing a Flash Driver

Two drivers are currently implemented:

1. [RP2040, RP2350, and RP2354 microcontrollers](https://www.raspberrypi.com/documentation/pico-sdk/)
2. [Daisy platform](https://github.com/electro-smith/libDaisy).

### Raspberry Pi Pico SDK Devices

The ```RPPicoFlashDriver``` class is initialized with the total size of flash storage via its ```init()``` method:

```cpp
RPPicoFlashDriver flash;
flash.init(MEGABYTES(8));
```

### Daisy Devices

The ```DaisyFlashDriver``` uses libDaisy's ```QSPIHandle``` to access the on-board IS25LP080D flash. Pass the libDaisy hardware's qspi as a reference to the driver's ```init()``` method:

```cpp
#include "daisy-flash-driver.hpp"
#include "daisy_seed.h"

DaisySeed hw;
hw.Init();

DaisyFlashDriver flash;
flash.init(&hw.qspi, MEGABYTES(1));
```

## Defining a Partition

The partition's start sector and size are specified as template parameters on the storage class, ensuring the sector cache is sized exactly to the number of sectors with zero wasted memory. The partition geometry is computed automatically from the driver's static `FlashGeometry` during initialization.

## Creating a Leveled Storage Instance

Allocate more sectors to spread wear further:

```cpp
#include "tread.hpp"

using namespace Tread;

MyFlashDriver flash;
flash.init();

// Level across 4 sectors.
LeveledStorage<MyFlashDriver, 0, 4> calibrationStorage;
calibrationStorage.init(&flash);
```

The final template parameter specifies the sector selector. It defaults to `RoundRobinSelector`.

## Reading and Writing to Leveled Storage

LeveledStorage provides an API for writing and reading data to flash:

```cpp
Status write(const uint8_t* data, size_t size);
Status read(uint8_t* data, size_t maxSize, size_t* bytesRead);
```

### Example

Write data to flash storage:

```cpp
uint8_t calData[100] = { ... };
calibrationStorage.write(calData, sizeof(calData));
```

Read previously-written data from flash:

```cpp
uint8_t buffer[100];
size_t bytesRead = 0;
calibrationStorage.read(buffer, sizeof(buffer), &bytesRead);
```

## Defining a Custom Sector Selector

Sector selection is determined by a selector type passed as the final template parameter to `LeveledStorage`. A selector is any struct that provides:

```cpp
template<typename TStorage>
static size_t selectSector(const TStorage& storage);
```

The required `selectSector` method takes a reference to the storage instance and must return the index of the sector into which the next write should be targeted.

A selector should never return the active sector (`state.activeSector`), since it contains the only valid copy of the data until the new write completes.

### Custom Selector Example

The following custom selector overwrites the oldest data, preferring to repair empty or corrupt sectors first:

```cpp
struct OldestDataSelector {
    static constexpr size_t NoSector = SIZE_MAX;

    template<typename TStorage>
    static size_t selectSector(const TStorage& storage) {
        size_t repairable = firstRepairableSector(storage);

        if (repairable != NoSector) {
            return repairable;
        }

        return oldestDataSector(storage);
    }

    template<typename TStorage>
    static size_t firstRepairableSector(const TStorage& storage) {
        size_t start = storage.partition.startSector;

        for (size_t i = 0; i < storage.partition.numSectors; i++) {
            size_t sector = start + i;
            if (sector == storage.state.activeSector) {
                continue;
            }

            if (!storage.sectorCache[i].isValid(storage.maxDataSize)) {
                return sector;
            }
        }

        return NoSector;
    }

    template<typename TStorage>
    static size_t oldestDataSector(const TStorage& storage) {
        size_t start = storage.partition.startSector;
        size_t best = start;
        uint32_t oldestSeq = 0;
        bool found = false;

        for (size_t i = 0; i < storage.partition.numSectors; i++) {
            size_t sector = start + i;
            if (sector == storage.state.activeSector) {
                continue;
            }

            const SectorHeader& header = storage.sectorCache[i];
            // Subtraction handles sequence wraparound.
            bool isOlder = ((int32_t) (oldestSeq - header.sequenceNum)) > 0;
            if (!found || isOlder) {
                oldestSeq = header.sequenceNum;
                best = sector;
                found = true;
            }
        }

        return best;
    }
};

LeveledStorage<MyFlashDriver, 0, 4, OldestDataSelector> storage;
```

## Defining a Custom Flash Driver

To implement a custom flash driver, specify the  size of the flash storage in a ```FlashGeometry``` struct. This includes:

1. Page size (the smallest write unit)
2. Sector size (the smallest erase unit)
3. Block size

All sizes are in bytes. The total size of the flash storage is passed to the driver's ```init()``` method at runtime. It bounds the addresses the driver accepts. The total size is not part of the flash geometry because capacity often varies by board, while the geometry is fixed by the chip family.

Any struct that satisfies this interface will work:

```cpp
struct MyFlashDriver {
    static constexpr Tread::FlashGeometry Geometry = { 256, 4096, 65536 };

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

The `Partition` structure describes a contiguous region of flash memory, combining the flash geometry with location and precomputed layout values:

```cpp
struct Partition {
    FlashGeometry geometry;
    size_t startSector;
    size_t numSectors;
    size_t totalSize;
    size_t sectorsPerBlock;
    size_t pagesPerSector;

    void init(FlashGeometry geometry, size_t startSector, size_t numSectors);
};
```

### Leveling State

LeveledStorage exposes its state publicly:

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
