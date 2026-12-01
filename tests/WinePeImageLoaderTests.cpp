#include "runtime/wine/WinePeImageLoader.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
template<class T>
void Put(std::uint8_t* p, std::size_t offset, T value) {
    std::memcpy(p + offset, &value, sizeof(value));
}
bool ResolveTestImport(void*, const gamehub::wine::PeImportSymbol& symbol,
                       std::uint64_t& address) noexcept {
    if (symbol.dll_name != "sample.dll" || symbol.by_ordinal ||
        symbol.symbol_name != "ImportedFunction")
        return false;
    address = 0x12345678;
    return true;
}
}

int main() {
    using namespace gamehub;
    using namespace gamehub::wine;
    pe::ImageInfo metadata{};
    metadata.format = pe::Format::Pe32;
    metadata.machine = 0x014c;
    metadata.section_count = 1;
    metadata.headers_size = 0x200;
    metadata.image_size = 0x3000;
    metadata.image_base = 0x400000;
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

    // Exercise x86 HIGHLOW relocation against an explicit guest virtual address.
    std::array<std::uint8_t, 0x400> relocation_image{};
    Put<std::uint32_t>(relocation_image.data(), 0x204, 0x401234);
    Put<std::uint32_t>(relocation_image.data(), 0x100, 0x200);
    Put<std::uint32_t>(relocation_image.data(), 0x104, 10);
    Put<std::uint16_t>(relocation_image.data(), 0x108, 0x3004);
    LoadedPeImage reloc{};
    reloc.base = relocation_image.data();
    reloc.size = relocation_image.size();
    reloc.format = pe::Format::Pe32;
    reloc.preferred_image_base = 0x400000;
    reloc.relocation_rva = 0x100;
    reloc.relocation_size = 10;
    assert(WinePeImageLoader::ApplyRelocations(reloc, 0x500000) == PeLoadStatus::Success);
    std::uint32_t relocated{};
    std::memcpy(&relocated, relocation_image.data() + 0x204, sizeof(relocated));
    assert(relocated == 0x501234);

    // Exercise a named PE32 import and IAT patching through a caller-supplied resolver.
    std::array<std::uint8_t, 0x400> import_image{};
    Put<std::uint32_t>(import_image.data(), 0x100, 0x1A0); // OriginalFirstThunk
    Put<std::uint32_t>(import_image.data(), 0x10C, 0x180); // DLL name
    Put<std::uint32_t>(import_image.data(), 0x110, 0x1C0); // FirstThunk
    std::memcpy(import_image.data() + 0x180, "sample.dll", 11);
    Put<std::uint32_t>(import_image.data(), 0x1A0, 0x1E0);
    Put<std::uint32_t>(import_image.data(), 0x1A4, 0);
    Put<std::uint16_t>(import_image.data(), 0x1E0, 0); // hint
    std::memcpy(import_image.data() + 0x1E2, "ImportedFunction", 17);
    Put<std::uint32_t>(import_image.data(), 0x1C0, 0);
    LoadedPeImage imports{};
    imports.base = import_image.data();
    imports.size = import_image.size();
    imports.format = pe::Format::Pe32;
    imports.import_rva = 0x100;
    imports.import_size = 40; // descriptor plus all-zero terminator
    assert(WinePeImageLoader::ResolveImports(imports, ResolveTestImport, nullptr) ==
           PeLoadStatus::Success);
    std::uint32_t iat{};
    std::memcpy(&iat, import_image.data() + 0x1C0, sizeof(iat));
    assert(iat == 0x12345678);

    // RVA-based PE delay-import descriptor and thunk resolution.
    std::array<std::uint8_t, 0x500> delay_image{};
    Put<std::uint32_t>(delay_image.data(), 0x100, 1);       // dlattrRva
    Put<std::uint32_t>(delay_image.data(), 0x104, 0x180);   // DLL name RVA
    Put<std::uint32_t>(delay_image.data(), 0x10C, 0x1C0);   // IAT RVA
    Put<std::uint32_t>(delay_image.data(), 0x110, 0x1A0);   // INT RVA
    std::memcpy(delay_image.data() + 0x180, "sample.dll", 11);
    Put<std::uint32_t>(delay_image.data(), 0x1A0, 0x1E0);
    Put<std::uint32_t>(delay_image.data(), 0x1A4, 0);
    Put<std::uint16_t>(delay_image.data(), 0x1E0, 0);
    std::memcpy(delay_image.data() + 0x1E2, "ImportedFunction", 17);
    LoadedPeImage delay{};
    delay.base = delay_image.data();
    delay.size = delay_image.size();
    delay.format = pe::Format::Pe32;
    delay.delay_import_rva = 0x100;
    delay.delay_import_size = 64; // descriptor plus zero terminator
    assert(WinePeImageLoader::ResolveDelayImports(delay, ResolveTestImport, nullptr) ==
           PeLoadStatus::Success);
    std::uint32_t delay_iat{};
    std::memcpy(&delay_iat, delay_image.data() + 0x1C0, sizeof(delay_iat));
    assert(delay_iat == 0x12345678);

    // PE export directory: named, ordinal-only and forwarded entries.
    std::array<std::uint8_t, 0x500> export_image{};
    Put<std::uint32_t>(export_image.data(), 0x100 + 16, 1); // ordinal base
    Put<std::uint32_t>(export_image.data(), 0x100 + 20, 3); // function count
    Put<std::uint32_t>(export_image.data(), 0x100 + 24, 1); // name count
    Put<std::uint32_t>(export_image.data(), 0x100 + 28, 0x180);
    Put<std::uint32_t>(export_image.data(), 0x100 + 32, 0x190);
    Put<std::uint32_t>(export_image.data(), 0x100 + 36, 0x1A0);
    Put<std::uint32_t>(export_image.data(), 0x180, 0x220);
    Put<std::uint32_t>(export_image.data(), 0x184, 0x230);
    Put<std::uint32_t>(export_image.data(), 0x188, 0x140); // Forwarder string inside export directory
    Put<std::uint32_t>(export_image.data(), 0x190, 0x1B0);
    Put<std::uint16_t>(export_image.data(), 0x1A0, 0);
    std::memcpy(export_image.data() + 0x1B0, "NamedExport", 12);
    std::memcpy(export_image.data() + 0x140, "OTHER.Func", 11);
    LoadedPeImage export_loaded{};
    export_loaded.base = export_image.data(); export_loaded.size = export_image.size();
    export_loaded.export_rva = 0x100; export_loaded.export_size = 0x80;
    std::vector<PeExportSymbol> exports;
    assert(WinePeImageLoader::InspectExports(export_loaded, exports) == PeLoadStatus::Success);
    assert(exports.size() == 3);
    assert(exports[0].name == "NamedExport" && exports[0].ordinal == 1 && !exports[0].forwarded);
    assert(exports[1].name.empty() && exports[1].ordinal == 2);
    assert(exports[2].forwarded && exports[2].forwarder == "OTHER.Func");

    // TLS metadata inspection is bounded and never invokes guest callbacks.
    std::array<std::uint8_t, 0x400> tls_image{};
    Put<std::uint32_t>(tls_image.data(), 0x80 + 12, 0x400120);
    Put<std::uint32_t>(tls_image.data(), 0x120, 0x401000);
    Put<std::uint32_t>(tls_image.data(), 0x124, 0);
    LoadedPeImage tls{};
    tls.base = tls_image.data();
    tls.size = tls_image.size();
    tls.format = pe::Format::Pe32;
    tls.tls_rva = 0x80;
    tls.tls_size = 24;
    std::vector<std::uint64_t> tls_callbacks;
    assert(WinePeImageLoader::InspectTlsCallbacks(tls, 0x400000, tls_callbacks) ==
           PeLoadStatus::Success);
    assert(tls_callbacks.size() == 1 && tls_callbacks[0] == 0x401000);

    LoadedPeImage no_reloc{};
    no_reloc.base = relocation_image.data();
    no_reloc.size = relocation_image.size();
    no_reloc.format = pe::Format::Pe32Plus;
    no_reloc.preferred_image_base = 0x140000000ULL;
    assert(WinePeImageLoader::ApplyRelocations(no_reloc, 0x140001000ULL) ==
           PeLoadStatus::RelocationRequired);
    return 0;
}
