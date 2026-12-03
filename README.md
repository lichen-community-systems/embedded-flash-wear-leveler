# Treading Lightly

A portable header-only C++ library for wear leveling NOR-based flash storage on embedded devices. It was created by Colin Clark using the GLM models hosted on renewable energy by [inference.coop](https://inference.coop), and is significantly directed, code reviewed, and refactored by hand.

The library stores data as records in a partition of flash sectors. Writing data appends a new record to the active sector. When the active sector no longer has room for a record, the library erases the next sector and writes the record there. This spreads wear evenly across all of the sectors in the partition.

Sector selection is implemented as a template parameter, allowing alternative implementations to be configured at compile time.

## Design Constraints

* The maximum data size that can be stored is the sector size of the flash memory minus 20 bytes for the record header. For example, for flash memory that has 4KB sectors, the size of stored data can be no larger than 4076 bytes. To store larger data, group sectors as described in [Storing Data Larger Than a Sector](#storing-data-larger-than-a-sector).
* By extension, this means that data cannot span multiple sectors.
* A partition must span at least two sectors.
* Bad block management has not been implemented yet. If a sector wears out, write() returns VerifyFailed and the previous record remains current. Worn sectors will not be avoided in later writes.
* The code is not safe to use from more than one thread or interrupt at the same time.

## How Records Are Stored

Flash storage can only be erased a limited number of times. Data can be written to flash one page at a time, but only a whole sector can be erased. Records are stored at the beginning of a page, with a 20-byte header followed by the data. Records are rounded up to a whole number of pages.

For example, a 4 KB sector with 256-byte pages contains 16 pages. If the data is 236 bytes or smaller, the header and data fit in one page and 16 records will fit in a sector. The library will then only erase a sector once for every 16 writes. If the data is 1000 bytes, each record needs 4 pages and the library will erase a sector once every 4 writes.

If the data passed to be written is already stored in the current active record, it will not be written again.

After a record has been written, it is read back and compared with the data. If they differ, write() returns VerifyFailed and the previous record remains current.

Each record contains two checksums, one for its header and another for its data. These are calculated when the record is written. When a `LeveledStorage` instance is initialized, it scans the partition and chooses the newest record whose checksums match. If the checksums differ, the record was not written completely or was corrupted. If power is lost while a record is being written, the library uses the previous record instead. Check `state.hasDamagedNewerRecord` to determine if the library skipped a newer record because of data corruption. The library will never erase a sector that contains the current record.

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

Three drivers are currently implemented:

1. [RP2040, RP2350, and RP2354 microcontrollers](https://www.raspberrypi.com/documentation/pico-sdk/)
2. [Daisy platform](https://github.com/electro-smith/libDaisy) using libDaisy's `QSPIHandle`
3. An alternative Daisy platform driver that uses the Quad SPI peripheral directly

### Raspberry Pi Pico SDK Devices

Pass the size of the flash chip to the driver's `init()` method. If you omit the size, the driver uses the board's `PICO_FLASH_SIZE_BYTES`:

```cpp
RPPicoFlashDriver flash;
flash.init(MEGABYTES(8));
```

Place the partition in Flash after the firmware. The driver will return `OutOfBounds` if an attempt is made to erase or write to the region in flash that contains the firmware.

The driver disables interrupts and pauses the other core while it erases or writes to Flash. For projects that use `pico_multicore`, call `flash_safe_execute_core_init()` on core 1 before writing. Alternatively, set `PICO_FLASH_ASSUME_CORE1_SAFE=1` if core 1 does not run code from flash.

### Daisy Devices

```cpp
#include "daisy-flash-driver.hpp"
#include "daisy_seed.h"

DaisySeed hw;
hw.Init();

DaisyFlashDriver flash;
flash.init(&hw.qspi, MEGABYTES(8));
```

- `DaisyFlashDriver` uses libDaisy's public API. However, libDaisy erases the flash chip's status register on every write, which can wear the chip out prematurely. If that is a concern, use the direct driver instead.
- `DaisyDirectFlashDriver` depends on libDaisy internals and has only been tested with libDaisy v5.2.0. Don't call `write()` with interrupts disabled.

With both drivers:

- Call `write()` from the main loop, not from an interrupt. Erasing a flash sector can block for up to 300 ms.
- Avoid reading QSPI flash from an interrupt during a write. 
- Don't write data that is stored in QSPI flash.
- `BOOT_QSPI` applications aren't supported. In `BOOT_SRAM` applications, ensure the partition is located at the end of flash.

## Creating a Leveled Storage Instance

`LeveledStorage` takes the driver type, the partition's first sector, and the partition's number of sectors as template parameters. Sectors are numbered from the start of flash, so with 4 KB sectors, sector 2 starts at address 8192. A partition needs at least two sectors. More sectors help to spread the wear better.

```cpp
#include "tread.hpp"

using namespace Tread;

MyFlashDriver flash;
flash.init();

// Level across 4 sectors.
LeveledStorage<MyFlashDriver, 0, 4> calibrationStorage;
Status status = calibrationStorage.init(&flash);
```

If a call to `init()` fails, for example because the driver could not read the flash, attempts to read or write will return `NotInitialized` until `init()` succeeds.

The final template parameter specifies the sector selector. It defaults to `RoundRobinSelector`.

## Storing Data Larger Than a Sector

`GroupedSectorFlashDriver` wraps a driver and presents each group of sectors as one. With it, records can be up to the group's size minus 20 bytes for the header. The class' template parameters take the wrapped driver type and the number of sectors in each group. `LeveledStorage` numbers sectors in groups. With groups of eight 4 KB sectors, sector 2 starts at address 65536.

```cpp
#include "tread.hpp"
#include "grouped-sector-flash-driver.hpp"

using namespace Tread;

using GroupedFlashDriver = GroupedSectorFlashDriver<MyFlashDriver, 8>;

MyFlashDriver flash;
flash.init();
GroupedFlashDriver groupedFlash;
groupedFlash.init(&flash);

// Level across 2 groups of 32 KB. Record can contain up to 32748 bytes.
LeveledStorage<GroupedFlashDriver, 0, 2> largeStorage;
Status status = largeStorage.init(&groupedFlash);
```

Erasing a group erases all sectors within it.

## Reading and Writing to Leveled Storage

LeveledStorage provides an API for writing and reading data to flash:

```cpp
Status write(const uint8_t* data, size_t size);
Status read(uint8_t* data, size_t maxSize, size_t* bytesRead);
```

The buffer passed to `read()` must be at least as large as the stored data. If the buffer is smaller, `read()` will return `BufferTooSmall`.

### Example

#### Writing Data

```cpp
uint8_t calData[100] = { ... };
Status status = calibrationStorage.write(calData, sizeof(calData));
```

#### Reading Data

```cpp
uint8_t buffer[100];
size_t bytesRead = 0;
Status status = calibrationStorage.read(buffer, sizeof(buffer), &bytesRead);
```

## Defining a Custom Sector Selector

Sector selection is determined by a selector type passed as the final template parameter to `LeveledStorage`. A selector is any struct that provides:

```cpp
template<typename TStorage>
static size_t selectSector(const TStorage& storage);
```

The library calls `selectSector` when the active sector doesn't have room for a new record. It must return the index of a sector within the partition to erase and write into.

A selector must never return the active sector, since it contains the only valid copy of the data until the new write completes. If a selector returns the active sector or a sector outside the partition, `write()` will not erase it and will return `InvalidArgument`.

See [the oldest data selector example](examples/oldest-data-selector.hpp) for a selector that repairs empty or corrupt sectors first, and then overwrites the oldest data.

## Defining a Custom Flash Driver

To implement a custom flash driver, specify the flash chip's layout in a static `FlashGeometry` member named `Geometry`. It contains, in bytes:

1. Page size (the smallest write unit). Must be at least 20 bytes, the size of a record header.
2. Sector size (the smallest erase unit). Must be a multiple of the page size.
3. Block size.

Pass the total size of the flash storage to the driver's `init()` method. The driver should return `OutOfBounds` for addresses beyond it.

`write()` is called with page-aligned addresses and sizes that are a multiple of the page size. `eraseSector()` receives only sector-aligned addresses. A driver should return `WriteAddressNotPageAligned`, `WriteSizeNotPageAligned`, or `EraseAddressNotSectorAligned` for other arguments.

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

### Status Codes

| Status | Returned by | Definition |
|--------|-------------|------------|
| `DriverNotSpecified` | `init()` | The driver pointer was null. |
| `NotInitialized` | `write()`, `read()` | Initialization failed. |
| `DataSizeOutOfBounds` | `write()` | The data size was 0 or larger than the sector size minus 20 bytes. |
| `InvalidArgument` | `write()` | The selector chose an invalid sector. Nothing was erased. |
| `VerifyFailed` | `write()` | The written data was not read back correctly, causing verification to fail. This can occur when a sector is worn out. The previous record remains current. |
| `NoData` | `read()` | The partition does not contain a valid record. |
| `BufferTooSmall` | `read()` | The buffer is smaller than the stored data. Nothing was copied. |
| `ChecksumMismatch` | `read()` | The stored data does not match its checksum. |

In addition, any of these methods can return an error from the driver, such as `ReadError`, `WriteError`, `EraseError`, or `OutOfBounds`.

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

### Running the hardware tests

The hardware tests replace the test board's firmware and erase part of its flash. Run them from `drivers/rp-pico` or `drivers/daisy`.

```bash
./run-tests.sh --build --usb
```

Leave out `--usb` to flash with a debug probe instead. `--help` lists the other options.

By default, the Daisy firmware builds for the Daisy Seed with the `DaisyFlashDriver`. To build it for the Daisy Patch SM:

```bash
./compile.sh -DTREAD_DAISY_PATCH_SM=ON
```

Or to build with the `DaisyDirectFlashDriver`:

```bash
./compile.sh -DTREAD_DAISY_DIRECT_DRIVER=ON
```

## License

Treading Light is Copyright 2026, Lichen Community Systems Worker Cooperative Canada.
