#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace gamehub::wine {

enum class WineHostFeature : std::uint8_t {
    VirtualMemory,
    Threads,
    Synchronization,
    FileDescriptors,
    DynamicLibraryLoading,
    Sockets,
    SignalsAndExceptions,
    ProcessCreation,
    FilesystemAccess,
    ExecutableMemory,
    Count
};

enum class SupportLevel : std::uint8_t {
    Unknown,
    Available,
    Restricted,
    Unavailable
};

enum class WineHostStatus : std::uint8_t {
    Success,
    NotInitialized,
    FeasibilityNotValidated,
    UnsupportedPlatform,
    InvalidArgument
};

struct FeatureStatus {
    WineHostFeature feature{};
    SupportLevel support{SupportLevel::Unknown};
};

struct WineHostCapabilities {
    static constexpr std::size_t FeatureCount =
        static_cast<std::size_t>(WineHostFeature::Count);

    std::array<FeatureStatus, FeatureCount> features{};

    [[nodiscard]] const FeatureStatus& Get(WineHostFeature feature) const noexcept;
    [[nodiscard]] bool HasValidatedMinimum() const noexcept;
};

class IW ineHost;

class WineHost final {
public:
    WineHost() noexcept;

    [[nodiscard]] WineHostStatus Initialize() noexcept;
    void Shutdown() noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] WineHostCapabilities QueryCapabilities() const noexcept;

private:
    bool initialized_;
};

[[nodiscard]] const char* GetFeatureName(WineHostFeature feature) noexcept;
[[nodiscard]] const char* GetSupportLevelName(SupportLevel level) noexcept;
[[nodiscard]] const char* GetWineHostStatusName(WineHostStatus status) noexcept;

} // namespace gamehub::wine
