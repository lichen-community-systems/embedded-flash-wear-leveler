// Copyright 2026, Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include "stm32h7xx_hal.h"
#include "per/qspi.h"
#include "sys/system.h"
#include "tread.hpp"

namespace Tread {

using daisy::QSPIHandle;

/**
 * @brief Copies of the QUADSPI registers that define libDaisy's memory-mapped
 * configuration.
 */
struct QuadSpiMemoryMappedRegisters {
    // Control register (CR).
    uint32_t control;

    // Device configuration register (DCR).
    uint32_t deviceConfiguration;

    // Communication configuration register (CCR). Writing it with the
    // memory-mapped functional mode starts memory-mapped mode.
    uint32_t communicationConfiguration;

    // Alternate bytes register (ABR). It contains the mode bits that keep the
    // flash chip in continuous-read mode.
    uint32_t alternateBytes;

    // Low-power timeout register (LPTR).
    uint32_t lowPowerTimeout;
};

/**
 * @brief Flash driver for the IS25LP064A QSPI flash on Daisy boards that
 * programs and erases by commanding the QUADSPI peripheral directly.
 *
 * This driver has passed the hardware tests on a Daisy Patch SM with
 * libDaisy v5.2.0.
 *
 * libDaisy's QSPIHandle re-initializes the QUADSPI peripheral twice for every
 * Write() or EraseSector() call, and each initialization writes the flash
 * chip's non-volatile status register. This driver never calls those
 * functions and never writes the status register. To program or erase, it
 * saves libDaisy's memory-mapped register configuration, takes the chip out
 * of continuous-read mode, sends the commands, and then restores the saved
 * configuration.
 *
 * QSPIHandle must be initialized in memory-mapped mode before the driver is
 * used. While the driver programs or erases, the memory-mapped QSPI region is
 * unavailable, so interrupt handlers must not read from it, and the data to
 * program must not be stored in QSPI flash. The driver waits on HAL_GetTick(),
 * so it must not be called with interrupts disabled. The driver refuses to
 * program or erase when the program runs from QSPI flash.
 */
struct DaisyDirectFlashDriver {
    static constexpr FlashGeometry Geometry = { 256, 4096, 65536 };

    // Write Enable instruction (WREN, datasheet section 8.14).
    static constexpr uint32_t WriteEnableInstruction = 0x06;

    // Read Status Register instruction (RDSR, datasheet section 8.16).
    static constexpr uint32_t ReadStatusInstruction = 0x05;

    // Page Program instruction (PP, datasheet section 8.8).
    static constexpr uint32_t PageProgramInstruction = 0x02;

    // Sector Erase instruction (SER, datasheet section 8.11). libDaisy sends
    // the same code.
    static constexpr uint32_t SectorEraseInstruction = 0xD7;

    // Status register bit that is set while a program or erase is in progress.
    static constexpr uint32_t WriteInProgressBit = 0x01;

    // Status register bit that is set after a Write Enable instruction.
    static constexpr uint32_t WriteEnableLatchBit = 0x02;

    // Mode bits that take the chip out of continuous-read (AX) mode. Any
    // value whose upper four bits are not 1010 works (datasheet section 8.7).
    static constexpr uint32_t ContinuousReadExitModeBits = 0xFF;

    // Dummy cycles that follow the two mode-bit cycles in libDaisy's
    // memory-mapped Fast Read Quad I/O command. Together they make the 8
    // dummy cycles that datasheet table 6.10 lists for libDaisy's read
    // register setting.
    static constexpr uint32_t ContinuousReadDummyCycles = 6;

    // QSPI clock cycles between status register reads while polling.
    static constexpr uint32_t PollingInterval = 0x10;

    // Maximum time to wait for the peripheral to finish a command, in
    // milliseconds.
    static constexpr uint32_t CommandTimeout = 10;

    // Maximum time to wait for a page program, in milliseconds. The datasheet
    // maximum is 0.8 ms (section 9.9).
    static constexpr uint32_t PageProgramTimeout = 10;

    // Maximum time to wait for a sector erase, in milliseconds. The datasheet
    // maximum is 300 ms (section 9.9).
    static constexpr uint32_t SectorEraseTimeout = 1000;

    QSPIHandle* qspi = nullptr;

    // Size of the flash device, in bytes.
    size_t totalSize = 0;

    /**
     * @brief Initializes the driver.
     *
     * @param qspi libDaisy's QSPI handle, initialized in memory-mapped mode
     * @param totalSize the size of the flash device, in bytes
     */
    void init(QSPIHandle* qspi, size_t totalSize) {
        this->qspi = qspi;
        this->totalSize = totalSize;
    }

    /**
     * @brief Checks whether a range lies inside the flash device.
     *
     * @param address the offset of the range from the start of flash, in bytes
     * @param size the length of the range, in bytes
     * @return true if the whole range lies inside the flash device
     */
    bool isWithinMemoryBounds(size_t address, size_t size) const {
        return address + size <= totalSize;
    }

    /**
     * @brief Reads data from the memory-mapped QSPI region.
     *
     * @param address the offset to read from, in bytes
     * @param data the buffer to read into
     * @param size the number of bytes to read
     * @return Success, OutOfBounds, or ReadError
     */
    Status read(size_t address, uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        void* src = qspi->GetData(static_cast<uint32_t>(address));
        if (src == nullptr) {
            return Status::ReadError;
        }

        std::memcpy(data, src, size);

        return Status::Success;
    }

    /**
     * @brief Programs whole pages of flash.
     *
     * @param address the page-aligned offset to program, in bytes
     * @param data the data to program, which must not be stored in QSPI flash
     * @param size the number of bytes to program, a multiple of the page size
     * @return Success, OutOfBounds, WriteAddressNotPageAligned,
     * WriteSizeNotPageAligned, or WriteError
     */
    Status write(size_t address, const uint8_t* data, size_t size) {
        if (!isWithinMemoryBounds(address, size)) {
            return Status::OutOfBounds;
        }

        if (address % Geometry.pageSize != 0) {
            return Status::WriteAddressNotPageAligned;
        }

        if (size % Geometry.pageSize != 0) {
            return Status::WriteSizeNotPageAligned;
        }

        if (!isSafeToCommand()) {
            return Status::WriteError;
        }

        QuadSpiMemoryMappedRegisters registers = saveMemoryMappedRegisters();
        bool succeeded = enterCommandMode();

        for (size_t offset = 0; succeeded && offset < size;
            offset += Geometry.pageSize) {
            succeeded = sendPageProgram(address + offset, data + offset);
        }

        bool restored = restoreMemoryMappedMode(registers);
        invalidateDCache(address, size);

        if (!succeeded || !restored) {
            return Status::WriteError;
        }

        return Status::Success;
    }

    /**
     * @brief Erases one sector of flash.
     *
     * @param address the sector-aligned offset of the sector, in bytes
     * @return Success, EraseAddressNotSectorAligned, OutOfBounds, or
     * EraseError
     */
    Status eraseSector(size_t address) {
        size_t sectorSize = Geometry.sectorSize;

        if (address % sectorSize != 0) {
            return Status::EraseAddressNotSectorAligned;
        }

        if (!isWithinMemoryBounds(address, sectorSize)) {
            return Status::OutOfBounds;
        }

        if (!isSafeToCommand()) {
            return Status::EraseError;
        }

        QuadSpiMemoryMappedRegisters registers = saveMemoryMappedRegisters();
        bool succeeded = enterCommandMode() && sendSectorErase(address);
        bool restored = restoreMemoryMappedMode(registers);
        invalidateDCache(address, sectorSize);

        if (!succeeded || !restored) {
            return Status::EraseError;
        }

        return Status::Success;
    }

    /**
     * @brief Checks whether the driver can safely leave memory-mapped mode.
     *
     * Code that runs from QSPI flash cannot run while the chip is being
     * programmed or erased, and the driver can only restore a memory-mapped
     * configuration.
     *
     * @return true if the program does not run from QSPI flash and the
     * QUADSPI peripheral is in memory-mapped mode
     */
    static bool isSafeToCommand() {
        bool isRunningFromQspi = daisy::System::GetProgramMemoryRegion() ==
            daisy::System::MemoryRegion::QSPI;
        bool isMemoryMapped = (QUADSPI->CCR & QUADSPI_CCR_FMODE) ==
            QUADSPI_CCR_FMODE;

        return !isRunningFromQspi && isMemoryMapped;
    }

    /**
     * @brief Copies the registers that define the memory-mapped configuration.
     *
     * @return the current register values
     */
    static QuadSpiMemoryMappedRegisters saveMemoryMappedRegisters() {
        QuadSpiMemoryMappedRegisters registers = {
            QUADSPI->CR, QUADSPI->DCR, QUADSPI->CCR, QUADSPI->ABR, QUADSPI->LPTR
        };

        return registers;
    }

    /**
     * @brief Stops memory-mapped mode and takes the chip out of
     * continuous-read mode, so that it accepts instructions.
     *
     * @return true if both steps succeeded
     */
    [[nodiscard]] static bool enterCommandMode() {
        return abortTransfer() && sendContinuousReadExit();
    }

    /**
     * @brief Aborts the current QUADSPI operation and waits for the
     * peripheral to become idle.
     *
     * @return true if the abort completed before the timeout
     */
    [[nodiscard]] static bool abortTransfer() {
        SET_BIT(QUADSPI->CR, QUADSPI_CR_ABORT);

        bool aborted = waitUntil([] {
            return (QUADSPI->CR & QUADSPI_CR_ABORT) == 0;
        }, CommandTimeout);

        bool idle = aborted && waitForFlag(QUADSPI_SR_BUSY, false,
            CommandTimeout);
        clearFlags();

        return idle;
    }

    /**
     * @brief Sends a Fast Read Quad I/O sequence without an instruction and
     * with mode bits other than AXh, which ends continuous-read mode.
     *
     * The chip ends continuous-read mode when it receives mode bits other
     * than AXh (datasheet section 8.7). The command stops after the dummy
     * cycles, without a data phase. If the chip is not in continuous-read
     * mode, it decodes the first eight bits on IO0 as the Normal Read
     * instruction (03h), which the end of the command cancels.
     *
     * @return true if the command completed before the timeout
     */
    [[nodiscard]] static bool sendContinuousReadExit() {
        if (!waitForFlag(QUADSPI_SR_BUSY, false, CommandTimeout)) {
            return false;
        }

        QUADSPI->ABR = ContinuousReadExitModeBits;

        uint32_t configuration = QSPI_ALTERNATE_BYTES_8_BITS |
            QSPI_ALTERNATE_BYTES_4_LINES | QSPI_ADDRESS_24_BITS |
            QSPI_ADDRESS_4_LINES | QSPI_INSTRUCTION_NONE |
            (ContinuousReadDummyCycles << QUADSPI_CCR_DCYC_Pos);

        return sendCommand(configuration, true, 0);
    }

    /**
     * @brief Sends Write Enable and waits for the write enable latch to be set.
     *
     * @return true if the latch was set before the timeout
     */
    [[nodiscard]] static bool sendWriteEnable() {
        uint32_t configuration = QSPI_INSTRUCTION_1_LINE |
            WriteEnableInstruction;

        if (!sendCommand(configuration, false, 0)) {
            return false;
        }

        return pollStatus(WriteEnableLatchBit, WriteEnableLatchBit,
            CommandTimeout);
    }

    /**
     * @brief Programs one page and waits for the program to finish.
     *
     * @param address the page-aligned offset to program, in bytes
     * @param data the page of data to program
     * @return true if the program finished before the timeout
     */
    [[nodiscard]] static bool sendPageProgram(size_t address,
        const uint8_t* data) {
        if (!sendWriteEnable()) {
            return false;
        }

        if (!waitForFlag(QUADSPI_SR_BUSY, false, CommandTimeout)) {
            return false;
        }

        clearFlags();
        QUADSPI->DLR = static_cast<uint32_t>(Geometry.pageSize - 1);
        QUADSPI->CCR = QSPI_DATA_1_LINE | QSPI_ADDRESS_24_BITS |
            QSPI_ADDRESS_1_LINE | QSPI_INSTRUCTION_1_LINE |
            PageProgramInstruction;
        QUADSPI->AR = static_cast<uint32_t>(address);

        // In indirect write mode, the command starts when the first byte is
        // written to the data register.
        volatile uint8_t* dataRegister =
            reinterpret_cast<volatile uint8_t*>(&QUADSPI->DR);

        for (size_t i = 0; i < Geometry.pageSize; i++) {
            if (!waitForFlag(QUADSPI_SR_FTF, true, CommandTimeout)) {
                (void) abortTransfer();
                return false;
            }

            *dataRegister = data[i];
        }

        if (!waitForTransferComplete(CommandTimeout)) {
            (void) abortTransfer();
            return false;
        }

        return pollStatus(0, WriteInProgressBit, PageProgramTimeout);
    }

    /**
     * @brief Erases one sector and waits for the erase to finish.
     *
     * @param address the sector-aligned offset of the sector, in bytes
     * @return true if the erase finished before the timeout
     */
    [[nodiscard]] static bool sendSectorErase(size_t address) {
        if (!sendWriteEnable()) {
            return false;
        }

        uint32_t configuration = QSPI_ADDRESS_24_BITS | QSPI_ADDRESS_1_LINE |
            QSPI_INSTRUCTION_1_LINE | SectorEraseInstruction;

        if (!sendCommand(configuration, true,
            static_cast<uint32_t>(address))) {
            return false;
        }

        return pollStatus(0, WriteInProgressBit, SectorEraseTimeout);
    }

    /**
     * @brief Sends a command that has no data phase.
     *
     * The command starts when the configuration is written if it has no
     * address, or when the address is written if it has one.
     *
     * @param configuration the value to write to the communication
     * configuration register, with the indirect write functional mode
     * @param hasAddress true if the command has an address phase
     * @param address the address to send, if the command has one
     * @return true if the command completed before the timeout
     */
    [[nodiscard]] static bool sendCommand(uint32_t configuration,
        bool hasAddress, uint32_t address) {
        if (!waitForFlag(QUADSPI_SR_BUSY, false, CommandTimeout)) {
            return false;
        }

        clearFlags();
        QUADSPI->CCR = configuration;

        if (hasAddress) {
            QUADSPI->AR = address;
        }

        return waitForTransferComplete(CommandTimeout);
    }

    /**
     * @brief Reads the status register repeatedly until the masked bits match.
     *
     * The peripheral polls in automatic polling mode and stops when the bits
     * match.
     *
     * @param match the expected values of the masked bits
     * @param mask the status register bits to compare
     * @param timeout the maximum time to wait, in milliseconds
     * @return true if the bits matched before the timeout
     */
    [[nodiscard]] static bool pollStatus(uint32_t match, uint32_t mask,
        uint32_t timeout) {
        if (!waitForFlag(QUADSPI_SR_BUSY, false, CommandTimeout)) {
            return false;
        }

        clearFlags();
        QUADSPI->PSMAR = match;
        QUADSPI->PSMKR = mask;
        QUADSPI->PIR = PollingInterval;
        MODIFY_REG(QUADSPI->CR, QUADSPI_CR_PMM | QUADSPI_CR_APMS,
            QUADSPI_CR_APMS);
        QUADSPI->DLR = 0;
        QUADSPI->CCR = QUADSPI_CCR_FMODE_1 | QSPI_DATA_1_LINE |
            QSPI_INSTRUCTION_1_LINE | ReadStatusInstruction;

        if (!waitForFlag(QUADSPI_SR_SMF, true, timeout)) {
            (void) abortTransfer();
            return false;
        }

        QUADSPI->FCR = QUADSPI_FCR_CSMF;

        return waitForFlag(QUADSPI_SR_BUSY, false, CommandTimeout);
    }

    /**
     * @brief Restores the saved registers, which restarts memory-mapped mode.
     *
     * The communication configuration register is written last, because
     * writing it with the memory-mapped functional mode starts memory-mapped
     * mode. The next read sends libDaisy's Fast Read Quad I/O instruction with
     * mode bits AXh, which returns the chip to continuous-read mode.
     *
     * @param registers the register values saved before the operation
     * @return true if the peripheral was idle before the registers were
     * written
     */
    [[nodiscard]] static bool restoreMemoryMappedMode(
        const QuadSpiMemoryMappedRegisters& registers) {
        bool isIdle = true;

        if ((QUADSPI->SR & QUADSPI_SR_BUSY) != 0) {
            isIdle = abortTransfer();
        }

        clearFlags();
        QUADSPI->CR = registers.control;
        QUADSPI->DCR = registers.deviceConfiguration;
        QUADSPI->ABR = registers.alternateBytes;
        QUADSPI->LPTR = registers.lowPowerTimeout;
        QUADSPI->CCR = registers.communicationConfiguration;

        return isIdle;
    }

    /**
     * @brief Waits for the current transfer to complete.
     *
     * @param timeout the maximum time to wait, in milliseconds
     * @return true if the transfer completed without a transfer error before
     * the timeout
     */
    [[nodiscard]] static bool waitForTransferComplete(uint32_t timeout) {
        bool finished = waitUntil([] {
            return (QUADSPI->SR & (QUADSPI_SR_TCF | QUADSPI_SR_TEF)) != 0;
        }, timeout);

        bool failed = !finished || (QUADSPI->SR & QUADSPI_SR_TEF) != 0;
        clearFlags();

        return !failed;
    }

    /**
     * @brief Waits for a status flag to reach a state.
     *
     * @param flag the status register flag to watch
     * @param isSet true to wait for the flag to be set, false to wait for it
     * to be cleared
     * @param timeout the maximum time to wait, in milliseconds
     * @return true if the flag reached the state before the timeout
     */
    [[nodiscard]] static bool waitForFlag(uint32_t flag, bool isSet,
        uint32_t timeout) {
        return waitUntil([flag, isSet] {
            return ((QUADSPI->SR & flag) != 0) == isSet;
        }, timeout);
    }

    /**
     * @brief Waits until a condition becomes true.
     *
     * @tparam TCondition a callable that returns bool
     * @param condition the condition to wait for
     * @param timeout the maximum time to wait, in milliseconds
     * @return true if the condition became true before the timeout
     */
    template<typename TCondition>
    [[nodiscard]] static bool waitUntil(TCondition condition,
        uint32_t timeout) {
        uint32_t start = HAL_GetTick();

        while (!condition()) {
            if (HAL_GetTick() - start > timeout) {
                return false;
            }
        }

        return true;
    }

    /**
     * @brief Clears the transfer complete, transfer error, status match, and
     * timeout flags.
     */
    static void clearFlags() {
        QUADSPI->FCR = QUADSPI_FCR_CTCF | QUADSPI_FCR_CTEF | QUADSPI_FCR_CSMF |
            QUADSPI_FCR_CTOF;
    }

    /**
     * @brief Invalidates the D-cache lines that cover a range of the
     * memory-mapped QSPI region.
     *
     * @param address the offset of the range from the start of flash, in bytes
     * @param size the length of the range, in bytes
     */
    void invalidateDCache(size_t address, size_t size) {
        uint32_t* mappedAddress = static_cast<uint32_t*>(
            qspi->GetData(static_cast<uint32_t>(address)));

        SCB_InvalidateDCache_by_Addr(mappedAddress, static_cast<int32_t>(size));
    }
};

}
