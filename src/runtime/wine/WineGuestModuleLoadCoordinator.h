#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gamehub::wine {

enum class GuestModuleLoadState : std::uint8_t { Unloaded, Loading, Loaded, Failed };
enum class GuestModuleCoordinatorStatus : std::uint8_t {
    Success, InvalidArgument, InvalidModuleName, UnauthorizedModule,
    ModuleLimitExceeded, ModuleNotFound, InvalidState, DependencyCycle,
    DependencyDepthExceeded, DependencyLimitExceeded
};

struct GuestModuleLoadInfo {
    std::string name;
    GuestModuleLoadState state{GuestModuleLoadState::Unloaded};
    std::size_t dependency_count{};
};

// Metadata-only coordinator. It does not open files, map PE images, or execute code.
// The caller must supply an already-authorized Guest route and perform actual I/O
// and mapping through separately audited callbacks.
class WineGuestModuleLoadCoordinator final {
public:
    static constexpr std::size_t MaximumModules = 256;
    static constexpr std::size_t MaximumDependenciesPerModule = 128;
    static constexpr std::size_t MaximumDependencyDepth = 32;

    [[nodiscard]] GuestModuleCoordinatorStatus BeginLoad(
        std::string_view module_name, bool guest_route_authorized) noexcept;
    [[nodiscard]] GuestModuleCoordinatorStatus AddDependency(
        std::string_view parent, std::string_view dependency,
        bool dependency_guest_route_authorized) noexcept;
    [[nodiscard]] GuestModuleCoordinatorStatus CompleteLoad(
        std::string_view module_name) noexcept;
    [[nodiscard]] GuestModuleCoordinatorStatus FailLoad(
        std::string_view module_name) noexcept;
    [[nodiscard]] bool FindModule(std::string_view module_name,
                                  GuestModuleLoadInfo& output) const noexcept;
    void Clear() noexcept;
    [[nodiscard]] std::size_t ModuleCount() const noexcept { return modules_.size(); }

private:
    struct Module {
        std::string name;
        GuestModuleLoadState state{GuestModuleLoadState::Unloaded};
        std::vector<std::string> dependencies;
    };

    [[nodiscard]] static bool NormalizeName(std::string_view input,
                                            std::string& output) noexcept;
    [[nodiscard]] std::size_t FindIndex(std::string_view normalized_name) const noexcept;
    [[nodiscard]] bool WouldCreateCycle(std::string_view parent,
                                        std::string_view dependency) const noexcept;
    [[nodiscard]] bool Reaches(std::string_view current, std::string_view target,
                               std::size_t depth) const noexcept;

    std::vector<Module> modules_;
};

[[nodiscard]] const char* GetGuestModuleCoordinatorStatusName(
    GuestModuleCoordinatorStatus status) noexcept;

} // namespace gamehub::wine
