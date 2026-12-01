#include "runtime/wine/WineHost.h"

namespace gamehub::wine {

const FeatureStatus& WineHostCapabilities::Get(WineHostFeature feature) const noexcept {
    const auto index = static_cast<std::size_t>(feature);
    if (index >= features.size()) {
        return features[0];
    }
    return features[index];
}

bool WineHostCapabilities::HasValidatedMinimum() const noexcept {
    // No Xbox UWP host primitive is marked available until it has been
    // implemented and validated on the target console.
    return false;
}

WineHost::WineHost() noexcept
    : initialized_(false) {
}

WineHostStatus WineHost::Initialize() noexcept {
    initialized_ = false;
    // This is a fail-closed feasibility scaffold, not a POSIX compatibility
    // layer. A Windows build alone does not prove Xbox UWP API availability.
    return WineHostStatus::FeasibilityNotValidated;
}

void WineHost::Shutdown() noexcept {
    initialized_ = false;
}

bool WineHost::IsInitialized() const noexcept {
    return initialized_;
}

WineHostCapabilities WineHost::QueryCapabilities() const noexcept {
    WineHostCapabilities capabilities{};
    for (std::size_t i = 0; i < capabilities.features.size(); ++i) {
        capabilities.features[i].feature = static_cast<WineHostFeature>(i);
        capabilities.features[i].support = SupportLevel::Unknown;
    }
    return capabilities;
}

const char* GetFeatureName(WineHostFeature feature) noexcept {
    switch (feature) {
    case WineHostFeature::VirtualMemory: return "VirtualMemory";
    case WineHostFeature::Threads: return "Threads";
    case WineHostFeature::Synchronization: return "Synchronization";
    case WineHostFeature::FileDescriptors: return "FileDescriptors";
    case WineHostFeature::DynamicLibraryLoading: return "DynamicLibraryLoading";
    case WineHostFeature::Sockets: return "Sockets";
    case WineHostFeature::SignalsAndExceptions: return "SignalsAndExceptions";
    case WineHostFeature::ProcessCreation: return "ProcessCreation";
    case WineHostFeature::FilesystemAccess: return "FilesystemAccess";
    case WineHostFeature::ExecutableMemory: return "ExecutableMemory";
    case WineHostFeature::Count: break;
    }
    return "Unknown";
}

const char* GetSupportLevelName(SupportLevel level) noexcept {
    switch (level) {
    case SupportLevel::Unknown: return "Unknown";
    case SupportLevel::Available: return "Available";
    case SupportLevel::Restricted: return "Restricted";
    case SupportLevel::Unavailable: return "Unavailable";
    }
    return "Unknown";
}

const char* GetWineHostStatusName(WineHostStatus status) noexcept {
    switch (status) {
    case WineHostStatus::Success: return "Success";
    case WineHostStatus::NotInitialized: return "NotInitialized";
    case WineHostStatus::FeasibilityNotValidated: return "FeasibilityNotValidated";
    case WineHostStatus::UnsupportedPlatform: return "UnsupportedPlatform";
    case WineHostStatus::InvalidArgument: return "InvalidArgument";
    }
    return "Unknown";
}

} // namespace gamehub::wine
