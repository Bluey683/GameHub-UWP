#pragma once

#include "runtime/wine/WineCpuContext.h"
#include "runtime/wine/WinePeImageLoader.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace gamehub::wine {

enum class GuestBootstrapStatus : std::uint8_t {
    Success, PeLoadFailed, RelocationFailed, ImportResolutionFailed,
    DelayImportResolutionFailed, TlsInspectionFailed, CpuContextFailed,
    InvalidArchitecture
};

struct GuestBootstrapOptions {
    std::uint64_t guest_image_base{};
    std::uint64_t guest_stack_base{};
    std::size_t guest_stack_size{};
    PeImportResolver import_resolver{};
    void* import_resolver_context{};
};

struct PreparedGuestImage {
    LoadedPeImage image{};
    GuestCpuContext cpu_context{};
    std::vector<std::uint64_t> tls_callbacks;
    std::uint64_t guest_image_base{};
    bool ready{false};
};

// Coordinates PE mapping, relocations, imports, TLS metadata and initial CPU
// context creation. TLS callbacks and guest entry code are never invoked.
class WineGuestBootstrap final {
public:
    [[nodiscard]] static GuestBootstrapStatus Prepare(
        const pe::ImageInfo& metadata,
        const std::vector<std::uint8_t>& file_bytes,
        const GuestBootstrapOptions& options,
        PreparedGuestImage& output) noexcept;
    [[nodiscard]] static VirtualMemoryStatus Unload(PreparedGuestImage& image) noexcept;
};

[[nodiscard]] const char* GetGuestBootstrapStatusName(GuestBootstrapStatus status) noexcept;

} // namespace gamehub::wine
