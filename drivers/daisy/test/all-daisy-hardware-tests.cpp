#include "daisy_seed.h"
#include "daisy-flash-driver.hpp"

using namespace Tread;

// Semihosting output via STLink debug probe (ARM BKPT #0xAB).
// Buffers output and flushes once per line to minimize halt-resume overhead.
// Each BKPT costs ~30ms of OpenOCD polling, so buffering is essential.
static char semihostBuf[256];
static size_t semihostBufPos = 0;

inline void semihostingFlush() {
    if (semihostBufPos == 0) return;
    semihostBuf[semihostBufPos] = '\0';
    register uint32_t r0 __asm__("r0") = 0x04;  // SYS_WRITE0
    register const char* r1 __asm__("r1") = semihostBuf;
    __asm__ volatile (
        "bkpt #0xab"
        : "=r"(r0)
        : "0"(r0), "r"(r1)
        : "memory"
    );
    semihostBufPos = 0;
}

inline void semihostingWritec(char c) {
    semihostBuf[semihostBufPos++] = c;
    if (c == '\n' || semihostBufPos >= sizeof(semihostBuf) - 1) {
        semihostingFlush();
    }
}

inline void semihostingWriteStr(const char* s) {
    while (*s) {
        semihostingWritec(*s++);
    }
}

// Override putchar so unity.c (compiled separately) also uses semihosting.
// Without this, Unity's default UNITY_OUTPUT_CHAR calls putchar which is a
// no-op with --specs=nosys.specs.
extern "C" int putchar(int c) {
    semihostingWritec((char)c);
    return c;
}

// Daisy Seed has 1 MB QSPI flash (IS25LP080D).
// Use the last 16 sectors (64 KB) for testing.
static constexpr size_t DaisyTestFlashSize = 0x100000;  // 1 MB
static constexpr size_t DaisyTestNumSectors = 16;
static constexpr size_t DaisyTestStartSector =
    (DaisyTestFlashSize / DaisyFlashDriver::Geometry.sectorSize) - DaisyTestNumSectors;

static daisy::QSPIHandle* testQspiHandle = nullptr;

#define TEST_FLASH_DRIVER DaisyFlashDriver

static constexpr size_t TestRegionStartSector = DaisyTestStartSector;
static constexpr size_t TestRegionNumSectors = DaisyTestNumSectors;

inline void initTestFlashDriver(DaisyFlashDriver& driver) {
    driver.init(testQspiHandle, DaisyTestFlashSize);

    for (size_t i = 0; i < TestRegionNumSectors; i++) {
        Status s = driver.eraseSector((TestRegionStartSector + i) * DaisyFlashDriver::Geometry.sectorSize);
        if (s != Status::Success) {
            return;
        }
    }
}

#include "unity.h"
#include "test-runner.hpp"
#include "led.hpp"

using namespace daisy;

static DaisySeed hw;

void setUp() {}
void tearDown() {}

int main() {
    hw.Init();
    testQspiHandle = &hw.qspi;

    LED led;
    led.init(hw);

    UNITY_BEGIN();
    runAllTests();

    int result = UNITY_END();

    led.set(result == 0);

    while (true) {
        System::Delay(100);

        if (result != 0) {
            led.toggle();
        }
    }

    return result;
}
