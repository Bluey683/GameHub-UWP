#pragma once

#include "pe/PeImage.h"
#include "runtime/wine/WineVirtualMemory.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace gamehub::wine {

enum class PeLoadStatus : std::uint8_t {
    Success, InvalidArgument, ImageTooLarge, InvalidEntryPoint,
    InvalidSection, OverlappingSections, AllocationFailed, BackendUnavailable,
    InvalidRelocationDirectory, UnsupportedRelocation, RelocationRequired,
    InvalidImportDirectory, InvalidExportDirectory, ImportResolutionFailed, AddressOutOfRange
};

struct LoadedPeImage {
    void* base{};
    std::size_t size{};
    std::uint32_t entry_point_rva{};
    pe::Format format{pe::Format::Pe32};
    std::uint16_t machine{};
    std::uint64_t preferred_image_base{};
    std::uint32_t relocation_rva{};
    std::uint32_t relocation_size{};
    std::uint32_t export_rva{};
    std::uint32_t export_size{};
    std::uint32_t import_rva{};
    std::uint32_t import_size{};
    std::uint32_t delay_import_rva{};
    std::uint32_t delay_import_size{};
    std::uint32_t tls_rva{};
    std::uint32_t tls_size{};
};

struct PeExportSymbol {
    std::string_view name;
    std::uint32_t ordinal{};
    std::uint32_t function_rva{};
    bool forwarded{};
    std::string_view forwarder;
};

struct PeImportSymbol {
    std::string_view dll_name;
    std::string_view symbol_name;
    std::uint16_t ordinal{};
    bool by_ordinal{};
};

using PeImportResolver = bool (*)(void* context, const PeImportSymbol& symbol,
                                  std::uint64_t& guest_address) noexcept;

class WinePeImageLoader final {
public:
    static constexpr std::size_t MaximumImageSize = 256U * 1024U * 1024U;

    // Maps headers and section raw data into a zero-initialized RW allocation.
    // Relocations and imports are explicit follow-up operations; execution is never performed.
    [[nodiscard]] static PeLoadStatus Load(
        const pe::ImageInfo& metadata,
        const std::vector<std::uint8_t>& file_bytes,
        LoadedPeImage& output) noexcept;
    [[nodiscard]] static PeLoadStatus ApplyRelocations(
        LoadedPeImage& image, std::uint64_t guest_load_address) noexcept;
    // Reads the mapped export directory only. Forwarders are reported as metadata;
    // callers must resolve them through an explicit module policy.
    [[nodiscard]] static PeLoadStatus InspectExports(
        const LoadedPeImage& image, std::vector<PeExportSymbol>& exports) noexcept;
    [[nodiscard]] static PeLoadStatus ResolveImports(
        LoadedPeImage& image, PeImportResolver resolver, void* context) noexcept;
    [[nodiscard]] static PeLoadStatus ResolveDelayImports(
        LoadedPeImage& image, PeImportResolver resolver, void* context) noexcept;
    [[nodiscard]] static PeLoadStatus InspectTlsCallbacks(
        const LoadedPeImage& image, std::uint64_t guest_image_base,
        std::vector<std::uint64_t>& callback_addresses) noexcept;
    [[nodiscard]] static VirtualMemoryStatus Unload(LoadedPeImage& image) noexcept;
};

[[nodiscard]] const char* GetPeLoadStatusName(PeLoadStatus status) noexcept;

} // namespace gamehub::wine
