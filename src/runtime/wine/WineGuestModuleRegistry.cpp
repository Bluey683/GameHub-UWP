#include "runtime/wine/WineGuestModuleRegistry.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace gamehub::wine {
namespace {

std::string LowerAscii(std::string_view value) {
    std::string result;
    result.reserve(value.size());
    for (const unsigned char ch : value) {
        result.push_back(static_cast<char>(
            (ch >= 'A' && ch <= 'Z') ? ch - 'A' + 'a' : ch));
    }
    return result;
}

} // namespace

bool WineGuestModuleRegistry::NormalizeModuleName(
    std::string_view input, std::string& normalized) {
    normalized.clear();
    if (input.empty() || input.size() > 128 ||
        input.find('/') != std::string_view::npos ||
        input.find('\\') != std::string_view::npos ||
        input.find(':') != std::string_view::npos ||
        input == "." || input == ".." ||
        input.find("..") != std::string_view::npos) {
        return false;
    }

    for (const unsigned char ch : input) {
        if (!(std::isalnum(ch) || ch == '.' || ch == '-' || ch == '_')) {
            return false;
        }
    }

    if (input.size() < 5) return false;
    const auto suffix = input.substr(input.size() - 4);
    if (LowerAscii(suffix) != ".dll") return false;

    normalized = LowerAscii(input);
    return true;
}

bool WineGuestModuleRegistry::IsValidExportName(
    std::string_view name) noexcept {
    if (name.empty() || name.size() > 512) return false;
    for (const unsigned char ch : name) {
        if (ch < 0x21 || ch > 0x7e) return false;
    }
    return true;
}

WineGuestModuleRegistry::ModuleEntry*
WineGuestModuleRegistry::FindMutable(std::string_view normalized) noexcept {
    const auto found = std::find_if(modules_.begin(), modules_.end(),
        [&](const ModuleEntry& entry) { return entry.name == normalized; });
    return found == modules_.end() ? nullptr : &*found;
}

const WineGuestModuleRegistry::ModuleEntry*
WineGuestModuleRegistry::Find(std::string_view normalized) const noexcept {
    const auto found = std::find_if(modules_.begin(), modules_.end(),
        [&](const ModuleEntry& entry) { return entry.name == normalized; });
    return found == modules_.end() ? nullptr : &*found;
}

GuestModuleStatus WineGuestModuleRegistry::RegisterModule(
    std::string_view module_name, GuestModuleRoute route) {
    std::string normalized;
    if (!NormalizeModuleName(module_name, normalized)) {
        return GuestModuleStatus::InvalidModuleName;
    }
    if (Find(normalized) != nullptr) {
        return GuestModuleStatus::ModuleAlreadyRegistered;
    }
    modules_.push_back({std::move(normalized), route, {}});
    return GuestModuleStatus::Success;
}

GuestModuleStatus WineGuestModuleRegistry::RegisterExportByName(
    std::string_view module_name, std::string_view export_name,
    std::uint64_t address) {
    std::string normalized;
    if (!NormalizeModuleName(module_name, normalized) ||
        !IsValidExportName(export_name) || address == 0) {
        return GuestModuleStatus::InvalidArgument;
    }
    auto* module = FindMutable(normalized);
    if (module == nullptr) return GuestModuleStatus::ModuleNotFound;

    const auto found = std::find_if(module->exports.begin(), module->exports.end(),
        [&](const ExportEntry& entry) {
            return !entry.by_ordinal && entry.name == export_name;
        });
    if (found != module->exports.end()) {
        return GuestModuleStatus::ExportAlreadyRegistered;
    }
    module->exports.push_back(
        {std::string(export_name), 0, false, address});
    return GuestModuleStatus::Success;
}

GuestModuleStatus WineGuestModuleRegistry::RegisterExportByOrdinal(
    std::string_view module_name, std::uint16_t ordinal,
    std::uint64_t address) {
    std::string normalized;
    if (!NormalizeModuleName(module_name, normalized) || ordinal == 0 ||
        address == 0) {
        return GuestModuleStatus::InvalidArgument;
    }
    auto* module = FindMutable(normalized);
    if (module == nullptr) return GuestModuleStatus::ModuleNotFound;

    const auto found = std::find_if(module->exports.begin(), module->exports.end(),
        [&](const ExportEntry& entry) {
            return entry.by_ordinal && entry.ordinal == ordinal;
        });
    if (found != module->exports.end()) {
        return GuestModuleStatus::ExportAlreadyRegistered;
    }
    module->exports.push_back({{}, ordinal, true, address});
    return GuestModuleStatus::Success;
}

bool WineGuestModuleRegistry::FindModule(
    std::string_view module_name, GuestModuleInfo& output) const {
    output = {};
    std::string normalized;
    if (!NormalizeModuleName(module_name, normalized)) return false;
    const auto* module = Find(normalized);
    if (module == nullptr) return false;
    output.name = module->name;
    output.route = module->route;
    output.export_count = module->exports.size();
    return true;
}

GuestModuleStatus WineGuestModuleRegistry::ResolveExportByName(
    std::string_view module_name, std::string_view export_name,
    std::uint64_t& address) const {
    address = 0;
    std::string normalized;
    if (!NormalizeModuleName(module_name, normalized) ||
        !IsValidExportName(export_name)) {
        return GuestModuleStatus::InvalidArgument;
    }
    const auto* module = Find(normalized);
    if (module == nullptr) return GuestModuleStatus::ModuleNotFound;
    const auto found = std::find_if(module->exports.begin(), module->exports.end(),
        [&](const ExportEntry& entry) {
            return !entry.by_ordinal && entry.name == export_name;
        });
    if (found == module->exports.end()) return GuestModuleStatus::ExportNotFound;
    address = found->address;
    return GuestModuleStatus::Success;
}

GuestModuleStatus WineGuestModuleRegistry::ResolveExportByOrdinal(
    std::string_view module_name, std::uint16_t ordinal,
    std::uint64_t& address) const {
    address = 0;
    std::string normalized;
    if (!NormalizeModuleName(module_name, normalized) || ordinal == 0) {
        return GuestModuleStatus::InvalidArgument;
    }
    const auto* module = Find(normalized);
    if (module == nullptr) return GuestModuleStatus::ModuleNotFound;
    const auto found = std::find_if(module->exports.begin(), module->exports.end(),
        [&](const ExportEntry& entry) {
            return entry.by_ordinal && entry.ordinal == ordinal;
        });
    if (found == module->exports.end()) return GuestModuleStatus::ExportNotFound;
    address = found->address;
    return GuestModuleStatus::Success;
}

void WineGuestModuleRegistry::Clear() noexcept {
    modules_.clear();
}

} // namespace gamehub::wine
