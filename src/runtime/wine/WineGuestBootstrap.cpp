#include "runtime/wine/WineGuestBootstrap.h"

namespace gamehub::wine {

GuestBootstrapStatus WineGuestBootstrap::Prepare(
    const pe::ImageInfo& metadata,
    const std::vector<std::uint8_t>& file_bytes,
    const GuestBootstrapOptions& options,
    PreparedGuestImage& output) noexcept {
    output = {};
    GuestArchitecture architecture{};
    if (metadata.format == pe::Format::Pe32 && metadata.machine == 0x014c) {
        architecture = GuestArchitecture::X86;
    } else if (metadata.format == pe::Format::Pe32Plus && metadata.machine == 0x8664) {
        architecture = GuestArchitecture::X64;
    } else {
        return GuestBootstrapStatus::InvalidArchitecture;
    }

    auto status = WinePeImageLoader::Load(metadata, file_bytes, output.image);
    if (status != PeLoadStatus::Success)
        return GuestBootstrapStatus::PeLoadFailed;

    output.guest_image_base = options.guest_image_base;
    status = WinePeImageLoader::ApplyRelocations(output.image, options.guest_image_base);
    if (status != PeLoadStatus::Success) {
        (void)WinePeImageLoader::Unload(output.image);
        output = {};
        return GuestBootstrapStatus::RelocationFailed;
    }

    status = WinePeImageLoader::ResolveImports(
        output.image, options.import_resolver, options.import_resolver_context);
    if (status != PeLoadStatus::Success) {
        (void)WinePeImageLoader::Unload(output.image);
        output = {};
        return GuestBootstrapStatus::ImportResolutionFailed;
    }

    status = WinePeImageLoader::ResolveDelayImports(
        output.image, options.import_resolver, options.import_resolver_context);
    if (status != PeLoadStatus::Success) {
        (void)WinePeImageLoader::Unload(output.image);
        output = {};
        return GuestBootstrapStatus::DelayImportResolutionFailed;
    }

    status = WinePeImageLoader::InspectTlsCallbacks(
        output.image, options.guest_image_base, output.tls_callbacks);
    if (status != PeLoadStatus::Success) {
        (void)WinePeImageLoader::Unload(output.image);
        output = {};
        return GuestBootstrapStatus::TlsInspectionFailed;
    }

    const auto cpu_status = PrepareInitialCpuContext(
        architecture, options.guest_image_base, metadata.image_size,
        metadata.entry_point_rva, options.guest_stack_base,
        options.guest_stack_size, output.cpu_context);
    if (cpu_status != CpuContextStatus::Success) {
        (void)WinePeImageLoader::Unload(output.image);
        output = {};
        return GuestBootstrapStatus::CpuContextFailed;
    }

    output.ready = true;
    return GuestBootstrapStatus::Success;
}

VirtualMemoryStatus WineGuestBootstrap::Unload(PreparedGuestImage& image) noexcept {
    if (image.image.base == nullptr) {
        image = {};
        return VirtualMemoryStatus::InvalidAddress;
    }
    const auto status = WinePeImageLoader::Unload(image.image);
    if (status == VirtualMemoryStatus::Success) image = {};
    return status;
}

const char* GetGuestBootstrapStatusName(GuestBootstrapStatus status) noexcept {
    switch (status) {
    case GuestBootstrapStatus::Success: return "success";
    case GuestBootstrapStatus::PeLoadFailed: return "pe-load-failed";
    case GuestBootstrapStatus::RelocationFailed: return "relocation-failed";
    case GuestBootstrapStatus::ImportResolutionFailed: return "import-resolution-failed";
    case GuestBootstrapStatus::DelayImportResolutionFailed: return "delay-import-resolution-failed";
    case GuestBootstrapStatus::TlsInspectionFailed: return "tls-inspection-failed";
    case GuestBootstrapStatus::CpuContextFailed: return "cpu-context-failed";
    case GuestBootstrapStatus::InvalidArchitecture: return "invalid-architecture";
    }
    return "unknown";
}

} // namespace gamehub::wine
