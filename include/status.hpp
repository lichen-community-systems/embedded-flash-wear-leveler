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
    DriverNotSpecified,
    RegionTooSmall,
    PageSizeTooSmall,
    SectorSizeNotPageAligned,
    WriteAddressNotPageAligned,
    WriteSizeNotPageAligned,
    OutOfBounds
};
