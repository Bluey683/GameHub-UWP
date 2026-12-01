#include "runtime/wine/WinePeImageLoader.h"

#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    using namespace gamehub;
    pe::ImageInfo metadata{};
    metadata.format = pe::Format::Pe32;
    metadata.machine = 0x014c;
    metadata.section_count = 1;
    metadata.image_size = 0x3000;
    metadata.entry_point_rva = 0x1000;
    metadata.sections.push_back(pe::Section{".text", 4, 0x1000, 4, 0x200, 0x60000020});
    std::vector<std::uint8_t> bytes(0x204, 0);
    bytes[0x200] = 0x11; bytes[0x201] = 0x22; bytes[0x202] = 0x33; bytes[0x203] = 0x44;

    LoadedPeImage loaded{};
    const auto result = WinePeImageLoader::Load(metadata, bytes, loaded);
    assert(result == PeLoadStatus::Success || result == PeLoadStatus::BackendUnavailable);
    if (result == PeLoadStatus::Success) {
        const auto* mapped = static_cast<const std::uint8_t*>(loaded.base);
        assert(mapped[0x1000] == 0x11 && mapped[0x1003] == 0x44);
        assert(mapped[0x1004] == 0);
        assert(WinePeImageLoader::Unload(loaded) == VirtualMemoryStatus::Success);
        assert(loaded.base == nullptr);
    }

    auto bad = metadata;
    bad.entry_point_rva = bad.image_size;
    assert(WinePeImageLoader::Load(bad, bytes, loaded) == PeLoadStatus::InvalidEntryPoint);
    bad = metadata;
    bad.sections[0].raw_offset = 0xFFFF;
    assert(WinePeImageLoader::Load(bad, bytes, loaded) == PeLoadStatus::InvalidSection);
    bad = metadata;
    bad.sections.push_back(pe::Section{".data", 8, 0x1002, 8, 0x100, 0xC0000040});
    bad.section_count = 2;
    assert(WinePeImageLoader::Load(bad, bytes, loaded) == PeLoadStatus::OverlappingSections);
    bad = metadata;
    bad.image_size = static_cast<std::uint32_t>(WinePeImageLoader::MaximumImageSize + 1);
    assert(WinePeImageLoader::Load(bad, bytes, loaded) == PeLoadStatus::ImageTooLarge);
    return 0;
}
