#pragma once

enum class Status {
    Success = 0,
    InvalidArgument,
    ReadError,
    WriteError,
    EraseError,
    InvalidHeader,
    ChecksumMismatch,
    NoData,
    DataSizeOutOfBounds,
    DriverNotSpecified,
    RegionTooSmall,
    PageSizeTooSmall,
    SectorSizeNotPageAligned,
    WriteAddressNotPageAligned,
    WriteSizeNotPageAligned,
    OutOfBounds
};
