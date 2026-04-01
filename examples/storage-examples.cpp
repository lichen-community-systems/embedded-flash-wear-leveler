#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "round-robin-storage.hpp"
#include "erase-counting-storage.hpp"
#include "mock-flash-driver.hpp"

struct CalibrationData {
    float adcGain[8];
    float tempCoeff;
    float tempOffset;
};

static constexpr size_t CalibrationDataSize = sizeof(CalibrationData);

struct ApplicationState {
    uint32_t timestamp;
    uint8_t activePreset;
    float knobValues[4];
};

static constexpr size_t ApplicationStateSize = sizeof(ApplicationState);

using SimulationDriver = MockFlashDriver;

bool runRoundRobinExample(SimulationDriver& flashDriver,
    RoundRobinStorage<SimulationDriver>& calibrationStorage) {
    auto calibrationPartition = Partition::forRegion(SimulationDriver::Geometry, {
        .startSector = 0,
        .numSectors = 2
    });

    Status status = calibrationStorage.init(&flashDriver, calibrationPartition);
    if (status != Status::Success) {
        printf("Failed to initialize calibration storage\n");
        return false;
    }

    CalibrationData calibrationData = {
        .adcGain = {
            1.001f, 1.0011f, 1.0012f, 1.0013f,
            1.0014f, 1.0015f, 1.0016f, 1.0017f
        },
        .tempCoeff = 0.0001f,
        .tempOffset = 25.0f
    };
    const uint8_t* rawCalibrationData = (const uint8_t*) &calibrationData;

    printf("--- Calibration Data in Round Robin Storage ---\n");
    printf("Writing calibration (%zu bytes)...\n", CalibrationDataSize);

    status = calibrationStorage.write(rawCalibrationData, CalibrationDataSize);
    if (status != Status::Success) {
        printf("Failed to write calibration data\n");

        return false;
    }
    printf("Active sector: %u\n\n", calibrationStorage.state.activeSector);

    printf("Modifying calibration data and saving...\n");
    calibrationData.adcGain[0] = 2.001f;
    status = calibrationStorage.write(rawCalibrationData, CalibrationDataSize);

    if (status != Status::Success) {
        printf("Failed to write updated calibration data\n");

        return false;
    }

    printf("Active sector: %u\n\n", calibrationStorage.state.activeSector);

    return true;
}

void runRoundRobinPowerCycleExample(SimulationDriver& flashDriver) {
    printf("--- Reading Calibration Data After a Power Cycle ---\n");

    RoundRobinStorage<SimulationDriver> restoredStorage;
    auto calibrationPartition = Partition::forRegion(SimulationDriver::Geometry, {
        .startSector = 0,
        .numSectors = 2
    });

    Status status = restoredStorage.init(&flashDriver, calibrationPartition);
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

    printf("Read back %zu bytes from sector %u (sequence %u)\n",
        bytesRead, restoredStorage.state.activeSector,
        restoredStorage.state.currentSequence);
    printf("  adcGain[0]: %f\n", lastStoredData.adcGain[0]);
    printf("  tempCoeff:  %f\n", lastStoredData.tempCoeff);
    printf("  tempOffset: %f\n\n", lastStoredData.tempOffset);
}

bool runEraseCountingExample(SimulationDriver& flashDriver,
    EraseCountingStorage<SimulationDriver>& state) {
    auto statePartition = Partition::forRegion(SimulationDriver::Geometry, {
        .startSector = 2,
        .numSectors = 8
    });

    Status status = state.init(&flashDriver, statePartition);
    if (status != Status::Success) {
        printf("Failed to initialize hot storage\n");
        return false;
    }

    ApplicationState appState;
    const uint8_t* rawAppState = (const uint8_t*) &appState;

    for (int cycle = 0; cycle < 10; cycle++) {
        appState = {
            .timestamp = static_cast<uint32_t>(cycle * 1000),
            .activePreset = static_cast<uint8_t>(cycle % 4),
            .knobValues = {
                0.1f * cycle, 0.2f * cycle, 0.3f * cycle, 0.4f * cycle
            }
        };

        status = state.write(rawAppState, ApplicationStateSize);
        if (status != Status::Success) {
            printf("Failed to write state at cycle %d\n", cycle);
            return false;
        }
    }

    printf("--- Application State in Erase-Counted Storage ---\n");
    printf("Completed 10 state writes.\n");
    printf("Active sector: %u\n", state.state.activeSector);
    printf("Current sequence: %u\n\n", state.state.currentSequence);

    appState.timestamp = 42;
    status = state.write(rawAppState, ApplicationStateSize);
    if (status != Status::Success) {
        printf("Failed to write final state\n");
        return false;
    }

    return true;
}

void runEraseCountingPowerCycleExample(SimulationDriver& flashDriver) {
    printf("--- Reading Application State After a Power Cycle ---\n");

    EraseCountingStorage<SimulationDriver> restoredStorage;
    auto statePartition = Partition::forRegion(SimulationDriver::Geometry, {
        .startSector = 2,
        .numSectors = 8
    });

    Status status = restoredStorage.init(&flashDriver, statePartition);
    if (status != Status::Success) {
        printf("Failed to init restored storage\n");
        return;
    }

    ApplicationState lastStoredData;
    uint8_t* rawLastStoredData = (uint8_t*) &lastStoredData;
    size_t bytesRead = 0;

    status = restoredStorage.read(rawLastStoredData, ApplicationStateSize,
        &bytesRead);
    if (status != Status::Success || bytesRead < ApplicationStateSize) {
        printf("Failed to read restored application state\n");
        return;
    }

    printf("Read back %zu bytes from sector %u (sequence %u)\n",
        bytesRead,
        restoredStorage.state.activeSector,
        restoredStorage.state.currentSequence);
    printf("  timestamp:    %u\n", lastStoredData.timestamp);
    printf("  activePreset: %u\n", lastStoredData.activePreset);
    printf("  knobValues:   [%.1f, %.1f, %.1f, %.1f]\n\n",
        lastStoredData.knobValues[0], lastStoredData.knobValues[1],
        lastStoredData.knobValues[2], lastStoredData.knobValues[3]);
}

void printWearDistribution(
    RoundRobinStorage<SimulationDriver>& calibrationStorage,
    EraseCountingStorage<SimulationDriver>& state) {
    printf("--- Wear Distribution ---\n");
    printf("Sector | Erases | Type\n");
    printf("-------|--------|------------\n");
    for (uint32_t i = 0; i < 2; i++) {
        uint16_t eraseCount;
        calibrationStorage.getSectorEraseCount(i, &eraseCount);
        printf("  %4u |  %5u | Calibration\n", i, eraseCount);
    }
    for (uint32_t i = 0; i < 8; i++) {
        uint16_t eraseCount;
        state.getSectorEraseCount(2 + i, &eraseCount);
        printf("  %4u |  %5u | State\n", 2 + i, eraseCount);
    }
}

int main() {
    printf("=== Wear Leveling Examples ===\n\n");

    SimulationDriver flashDriver;
    flashDriver.init();

    RoundRobinStorage<SimulationDriver> calibrationStorage;
    if (!runRoundRobinExample(flashDriver, calibrationStorage)) {
        return EXIT_FAILURE;
    }
    runRoundRobinPowerCycleExample(flashDriver);

    EraseCountingStorage<SimulationDriver> state;
    if (!runEraseCountingExample(flashDriver, state)) {
        return EXIT_FAILURE;
    }
    runEraseCountingPowerCycleExample(flashDriver);

    printWearDistribution(calibrationStorage, state);

    printf("\n=== Example Complete ===\n");

    return EXIT_SUCCESS;
}
