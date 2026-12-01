#include "runtime/wine/WinePeImageLoader.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace gamehub::wine {
namespace {
bool RangeFits(std::size_t total, std::size_t offset, std::size_t length) noexcept {
    return offset <= total && length <= total - offset;
}
}

PeLoadStatus WinePeImageLoader::Load(
    const pe::ImageInfo& metadata,
    const std::vector<std::uint8_t>& file_bytes,
    LoadedPeImage& output) noexcept {
    output = {};
    if (metadata.image_size == 0 || metadata.sections.size() != metadata.section_count ||
        file_bytes.empty())
        return PeLoadStatus::InvalidArgument;
    if (metadata.image_size > MaximumImageSize)
        return PeLoadStatus::ImageTooLarge;
    if (metadata.entry_point_rva >= metadata.image_size)
        return PeLoadStatus::InvalidEntryPoint;

    struct Range { std::size_t begin; std::size_t end; };
    std::vector<Range> ranges;
    try {
        ranges.reserve(metadata.sections.size());
        for (const auto& section : metadata.sections) {
            const std::size_t virtual_size = section.virtual_size != 0
                ? section.virtual_size : section.raw_size;
            const std::size_t mapped_size = (std::max)(virtual_size,
                static_cast<std::size_t>(section.raw_size));
            if (mapped_size == 0) continue;
            const std::size_t begin = section.virtual_address;
            if (!RangeFits(metadata.image_size, begin, mapped_size) ||
                !RangeFits(file_bytes.size(), section.raw_offset, section.raw_size))
                return PeLoadStatus::InvalidSection;
            const std::size_t end = begin + mapped_size;
            for (const auto& previous : ranges) {
                if (begin < previous.end && previous.begin < end)
                    return PeLoadStatus::OverlappingSections;
            }
            ranges.push_back({begin, end});
        }
    } catch (...) {
        return PeLoadStatus::AllocationFailed;
    }

    VirtualMemoryStatus memory_status{};
    void* memory = WineVirtualMemory::AllocateReadWrite(metadata.image_size, memory_status);
    if (memory == nullptr) {
        return memory_status == VirtualMemoryStatus::BackendUnavailable
            ? PeLoadStatus::BackendUnavailable : PeLoadStatus::AllocationFailed;
    }
    std::memset(memory, 0, metadata.image_size);
    for (const auto& section : metadata.sections) {
        if (section.raw_size == 0) continue;
        std::memcpy(static_cast<std::uint8_t*>(memory) + section.virtual_address,
                    file_bytes.data() + section.raw_offset, section.raw_size);
    }

    output.base = memory;
    output.size = metadata.image_size;
    output.entry_point_rva = metadata.entry_point_rva;
    output.format = metadata.format;
    output.machine = metadata.machine;
    return PeLoadStatus::Success;
}

VirtualMemoryStatus WinePeImageLoader::Unload(LoadedPeImage& image) noexcept {
    if (image.base == nullptr) return VirtualMemoryStatus::InvalidAddress;
    const auto status = WineVirtualMemory::Release(image.base);
    if (status == VirtualMemoryStatus::Success) image = {};
    return status;
}

const char* GetPeLoadStatusName(PeLoadStatus status) noexcept {
    switch (status) {
    case PeLoadStatus::Success: return "success";
    case PeLoadStatus::InvalidArgument: return "invalid-argument";
    case PeLoadStatus::ImageTooLarge: return "image-too-large";
    case PeLoadStatus::InvalidEntryPoint: return "invalid-entry-point";
    case PeLoadStatus::InvalidSection: return "invalid-section";
    case PeLoadStatus::OverlappingSections: return "overlapping-sections";
    case PeLoadStatus::AllocationFailed: return "allocation-failed";
    case PeLoadStatus::BackendUnavailable: return "backend-unavailable";
    }
    return "unknown";
}
} // namespace gamehub::wine
