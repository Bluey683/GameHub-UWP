#include "runtime/wine/WineGuestModuleLoadCoordinator.h"

#include <algorithm>

namespace gamehub::wine {
namespace {
constexpr std::size_t NotFound = static_cast<std::size_t>(-1);
bool IsAllowed(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
}
}

bool WineGuestModuleLoadCoordinator::NormalizeName(
    std::string_view input, std::string& output) noexcept {
    output.clear();
    if (input.empty() || input.size() > 128 || input.find('/') != input.npos ||
        input.find('\\') != input.npos || input.find(':') != input.npos ||
        input.find("..") != input.npos)
        return false;
    try {
        output.reserve(input.size() + 4);
        for (char c : input) {
            if (!IsAllowed(c)) return false;
            output.push_back(c >= 'A' && c <= 'Z'
                ? static_cast<char>(c - 'A' + 'a') : c);
        }
        if (output.size() < 4 || output.substr(output.size() - 4) != ".dll")
            output += ".dll";
        if (output.size() > 128 || output == ".dll") return false;
        return true;
    } catch (...) {
        output.clear();
        return false;
    }
}

std::size_t WineGuestModuleLoadCoordinator::FindIndex(
    std::string_view name) const noexcept {
    for (std::size_t i = 0; i < modules_.size(); ++i)
        if (modules_[i].name == name) return i;
    return NotFound;
}

GuestModuleCoordinatorStatus WineGuestModuleLoadCoordinator::BeginLoad(
    std::string_view module_name, bool authorized) noexcept {
    std::string name;
    if (!NormalizeName(module_name, name))
        return GuestModuleCoordinatorStatus::InvalidModuleName;
    if (!authorized) return GuestModuleCoordinatorStatus::UnauthorizedModule;
    const auto index = FindIndex(name);
    if (index != NotFound) {
        auto& module = modules_[index];
        if (module.state == GuestModuleLoadState::Loading)
            return GuestModuleCoordinatorStatus::DependencyCycle;
        if (module.state == GuestModuleLoadState::Loaded)
            return GuestModuleCoordinatorStatus::Success;
        if (module.state == GuestModuleLoadState::Failed)
            return GuestModuleCoordinatorStatus::InvalidState;
        module.state = GuestModuleLoadState::Loading;
        return GuestModuleCoordinatorStatus::Success;
    }
    if (modules_.size() >= MaximumModules)
        return GuestModuleCoordinatorStatus::ModuleLimitExceeded;
    try {
        modules_.push_back({std::move(name), GuestModuleLoadState::Loading, {}});
    } catch (...) {
        return GuestModuleCoordinatorStatus::ModuleLimitExceeded;
    }
    return GuestModuleCoordinatorStatus::Success;
}

bool WineGuestModuleLoadCoordinator::Reaches(
    std::string_view current, std::string_view target, std::size_t depth) const noexcept {
    if (current == target) return true;
    if (depth >= MaximumDependencyDepth) return false;
    const auto index = FindIndex(current);
    if (index == NotFound) return false;
    for (const auto& next : modules_[index].dependencies)
        if (Reaches(next, target, depth + 1)) return true;
    return false;
}

bool WineGuestModuleLoadCoordinator::WouldCreateCycle(
    std::string_view parent, std::string_view dependency) const noexcept {
    return Reaches(dependency, parent, 0);
}

GuestModuleCoordinatorStatus WineGuestModuleLoadCoordinator::AddDependency(
    std::string_view parent_name, std::string_view dependency_name,
    bool authorized) noexcept {
    std::string parent, dependency;
    if (!NormalizeName(parent_name, parent) ||
        !NormalizeName(dependency_name, dependency))
        return GuestModuleCoordinatorStatus::InvalidModuleName;
    if (!authorized) return GuestModuleCoordinatorStatus::UnauthorizedModule;
    const auto parent_index = FindIndex(parent);
    if (parent_index == NotFound)
        return GuestModuleCoordinatorStatus::ModuleNotFound;
    if (modules_[parent_index].state != GuestModuleLoadState::Loading)
        return GuestModuleCoordinatorStatus::InvalidState;
    if (parent == dependency || WouldCreateCycle(parent, dependency))
        return GuestModuleCoordinatorStatus::DependencyCycle;
    if (modules_[parent_index].dependencies.size() >= MaximumDependenciesPerModule)
        return GuestModuleCoordinatorStatus::DependencyLimitExceeded;
    if (FindIndex(dependency) == NotFound) {
        if (modules_.size() >= MaximumModules)
            return GuestModuleCoordinatorStatus::ModuleLimitExceeded;
        try {
            modules_.push_back({dependency, GuestModuleLoadState::Unloaded, {}});
        } catch (...) {
            return GuestModuleCoordinatorStatus::ModuleLimitExceeded;
        }
    }
    const auto current_parent = FindIndex(parent);
    auto& dependencies = modules_[current_parent].dependencies;
    if (std::find(dependencies.begin(), dependencies.end(), dependency) == dependencies.end()) {
        try { dependencies.push_back(std::move(dependency)); }
        catch (...) { return GuestModuleCoordinatorStatus::DependencyLimitExceeded; }
    }
    return GuestModuleCoordinatorStatus::Success;
}

GuestModuleCoordinatorStatus WineGuestModuleLoadCoordinator::CompleteLoad(
    std::string_view module_name) noexcept {
    std::string name;
    if (!NormalizeName(module_name, name))
        return GuestModuleCoordinatorStatus::InvalidModuleName;
    const auto index = FindIndex(name);
    if (index == NotFound) return GuestModuleCoordinatorStatus::ModuleNotFound;
    if (modules_[index].state != GuestModuleLoadState::Loading)
        return GuestModuleCoordinatorStatus::InvalidState;
    for (const auto& dependency : modules_[index].dependencies) {
        const auto dep_index = FindIndex(dependency);
        if (dep_index == NotFound || modules_[dep_index].state != GuestModuleLoadState::Loaded)
            return GuestModuleCoordinatorStatus::InvalidState;
    }
    modules_[index].state = GuestModuleLoadState::Loaded;
    return GuestModuleCoordinatorStatus::Success;
}

GuestModuleCoordinatorStatus WineGuestModuleLoadCoordinator::FailLoad(
    std::string_view module_name) noexcept {
    std::string name;
    if (!NormalizeName(module_name, name))
        return GuestModuleCoordinatorStatus::InvalidModuleName;
    const auto index = FindIndex(name);
    if (index == NotFound) return GuestModuleCoordinatorStatus::ModuleNotFound;
    if (modules_[index].state != GuestModuleLoadState::Loading)
        return GuestModuleCoordinatorStatus::InvalidState;
    modules_[index].state = GuestModuleLoadState::Failed;
    return GuestModuleCoordinatorStatus::Success;
}

bool WineGuestModuleLoadCoordinator::FindModule(
    std::string_view module_name, GuestModuleLoadInfo& output) const noexcept {
    std::string name;
    if (!NormalizeName(module_name, name)) return false;
    const auto index = FindIndex(name);
    if (index == NotFound) return false;
    try {
        output.name = modules_[index].name;
        output.state = modules_[index].state;
        output.dependency_count = modules_[index].dependencies.size();
        return true;
    } catch (...) {
        return false;
    }
}

void WineGuestModuleLoadCoordinator::Clear() noexcept {
    modules_.clear();
}

const char* GetGuestModuleCoordinatorStatusName(
    GuestModuleCoordinatorStatus status) noexcept {
    switch (status) {
    case GuestModuleCoordinatorStatus::Success: return "success";
    case GuestModuleCoordinatorStatus::InvalidArgument: return "invalid-argument";
    case GuestModuleCoordinatorStatus::InvalidModuleName: return "invalid-module-name";
    case GuestModuleCoordinatorStatus::UnauthorizedModule: return "unauthorized-module";
    case GuestModuleCoordinatorStatus::ModuleLimitExceeded: return "module-limit-exceeded";
    case GuestModuleCoordinatorStatus::ModuleNotFound: return "module-not-found";
    case GuestModuleCoordinatorStatus::InvalidState: return "invalid-state";
    case GuestModuleCoordinatorStatus::DependencyCycle: return "dependency-cycle";
    case GuestModuleCoordinatorStatus::DependencyDepthExceeded: return "dependency-depth-exceeded";
    case GuestModuleCoordinatorStatus::DependencyLimitExceeded: return "dependency-limit-exceeded";
    }
    return "unknown";
}

} // namespace gamehub::wine
