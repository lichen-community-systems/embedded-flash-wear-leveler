// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include "tread.hpp"

// A custom sector selector that repairs empty or corrupt sectors first,
// then overwrites the oldest data.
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

            if (!storage.sectors[i].hasRecords) {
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

            uint32_t sequence = storage.sectors[i].newestSequence;
            if (!found || Tread::isNewerSequence(oldestSeq, sequence)) {
                oldestSeq = sequence;
                best = sector;
                found = true;
            }
        }

        return best;
    }
};
