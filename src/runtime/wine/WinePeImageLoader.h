#pragma once

#include "pe/PeImage.h"
#include "runtime/wine/WineVirtualMemory.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gamehub::wine {

enum class PeLoadStatus : std::uint8_t {
    Success, InvalidArgument, ImageTooLarge, InvalidEntryPoint,
    InvalidSection, OverlappingSections, AllocationFailed, BackendUnavailable
};

struct LoadedPeImage {
    void* base{};
    std::size_t size{};
    std::uint32_t entry_point_rva{};
    pe::Format format{pe::Format::Pe32};
    std::uint16_t machine{};
};

class WinePeImageLoader final {
public:
    static constexpr std::size_t MaximumImageSize = 256U * 1024U * 1024U;

    // Maps section raw data into a zero-initialized RW image allocation.
    // This does not apply final page protections, relocate, resolve imports, or execute.
    [[nodiscard]] static PeLoadStatus Load(
        const pe::ImageInfo& metadata,
        const std::vector<std::uint8_t>& file_bytes,
        LoadedPeImage& output) noexcept;
    [[nodiscard]] static VirtualMemoryStatus Unload(LoadedPeImage& image) noexcept;
};

[[nodiscard]] const char* GetPeLoadStatusName(PeLoadStatus status) noexcept;

} // namespace gamehub::wine
