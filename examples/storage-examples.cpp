// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#include <cstdio>
#include <cstdlib>
#include "tread.hpp"
#include "mock-flash-driver.hpp"

using namespace Tread;

struct CalibrationData {
    float adcGain[8];
    float tempCoeff;
    float tempOffset;
};

static constexpr size_t CalibrationDataSize = sizeof(CalibrationData);

using SimulationDriver = MockFlashDriver;

static constexpr size_t StartSector = 0;
static constexpr size_t NumSectors = 4;

using CalibrationStorage = LeveledStorage<SimulationDriver, StartSector,
    NumSectors>;

bool runWriteExample(SimulationDriver& flashDriver,
    CalibrationStorage& storage) {
    Status status = storage.init(&flashDriver);
    if (status != Status::Success) {
        printf("Failed to initialize calibration storage\n");
        return false;
    }

    CalibrationData calibrationData = {
        { 1.001f, 1.0011f, 1.0012f, 1.0013f,
          1.0014f, 1.0015f, 1.0016f, 1.0017f },
        0.0001f,
        25.0f
    };
    const uint8_t* rawCalibrationData = (const uint8_t*) &calibrationData;

    printf("--- Writing Calibration Data ---\n");
    printf("Writing calibration (%zu bytes)...\n", CalibrationDataSize);

    for (int update = 0; update < 10; update++) {
        calibrationData.tempOffset = 25.0f + update;
        status = storage.write(rawCalibrationData, CalibrationDataSize);
        if (status != Status::Success) {
            printf("Failed to write calibration at update %d\n", update);
            return false;
        }
    }

    printf("Completed 10 updates.\n");
    printf("Active sector: %zu, page %zu\n", storage.state.activeSector,
        storage.state.activePage);
    printf("Current sequence: %u\n", storage.state.activeRecord.sequence);
    printf("Sectors erased: %u\n\n", storage.state.eraseCount);

    return true;
}

void runPowerCycleExample(SimulationDriver& flashDriver) {
    printf("--- Reading Calibration Data After a Power Cycle ---\n");

    CalibrationStorage restoredStorage;
    Status status = restoredStorage.init(&flashDriver);
    if (status != Status::Success) {
        printf("Failed to init restored storage\n");
        return;
    }

    CalibrationData lastStoredData;
    uint8_t* rawStoredData = (uint8_t*) &lastStoredData;
    size_t bytesRead = 0;
    status = restoredStorage.read(rawStoredData, CalibrationDataSize,
        &bytesRead);
    if (status != Status::Success || bytesRead < CalibrationDataSize) {
        printf("Failed to read restored calibration\n");
        return;
    }

    printf("Read back %zu bytes from sector %zu (sequence %u)\n",
        bytesRead, restoredStorage.state.activeSector,
        restoredStorage.state.activeRecord.sequence);
    printf("  adcGain[0]: %f\n", lastStoredData.adcGain[0]);
    printf("  tempCoeff:  %f\n", lastStoredData.tempCoeff);
    printf("  tempOffset: %f\n\n", lastStoredData.tempOffset);
}

void printSectorSummaries(CalibrationStorage& storage) {
    printf("--- Sector Summaries ---\n");
    printf("Sector | Newest sequence | Next free page\n");
    printf("-------|-----------------|---------------\n");
    for (size_t i = 0; i < NumSectors; i++) {
        const SectorSummary& summary = storage.sectors[i];
        if (summary.hasRecords) {
            printf("  %4zu | %15u | %14zu\n", StartSector + i,
                summary.newestSequence, summary.nextFreePage);
        } else {
            printf("  %4zu | %15s | %14zu\n", StartSector + i, "none",
                summary.nextFreePage);
        }
    }
}

int main() {
    printf("=== Wear Leveling Example ===\n\n");

    SimulationDriver flashDriver;
    flashDriver.init();

    CalibrationStorage storage;
    if (!runWriteExample(flashDriver, storage)) {
        return EXIT_FAILURE;
    }
    runPowerCycleExample(flashDriver);
    printSectorSummaries(storage);

    printf("\n=== Example Complete ===\n");

    return EXIT_SUCCESS;
}
