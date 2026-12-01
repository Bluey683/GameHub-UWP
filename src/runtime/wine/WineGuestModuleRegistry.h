#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace gamehub::wine {

// Routing class for a guest-imported Windows DLL. A route describes where
// the implementation must come from; it does not imply that the route works.
enum class GuestModuleRoute {
    System,       // A documented, package-available host system DLL.
    Builtin,      // A GameHub-owned Win32 API bridge.
    Guest,        // A PE DLL shipped with the game.
    Unavailable   // No implementation; resolution must fail visibly.
};

enum class GuestModuleStatus {
    Success,
    InvalidArgument,
    InvalidModuleName,
    ModuleAlreadyRegistered,
    ModuleNotFound,
    ExportAlreadyRegistered,
    ExportNotFound
};

struct GuestModuleInfo {
    std::string name;
    GuestModuleRoute route{GuestModuleRoute::Unavailable};
    std::size_t export_count{0};
};

// Metadata registry inspired by Tiramisu's SYSTEM/BUILTIN/STUB routing model.
// It deliberately does not load DLLs, execute guest code, or fabricate exports.
class WineGuestModuleRegistry final {
public:
    [[nodiscard]] GuestModuleStatus RegisterModule(
        std::string_view module_name, GuestModuleRoute route);

    [[nodiscard]] GuestModuleStatus RegisterExportByName(
        std::string_view module_name, std::string_view export_name,
        std::uint64_t address);

    [[nodiscard]] GuestModuleStatus RegisterExportByOrdinal(
        std::string_view module_name, std::uint16_t ordinal,
        std::uint64_t address);

    [[nodiscard]] bool FindModule(
        std::string_view module_name, GuestModuleInfo& output) const;

    [[nodiscard]] GuestModuleStatus ResolveExportByName(
        std::string_view module_name, std::string_view export_name,
        std::uint64_t& address) const;

    [[nodiscard]] GuestModuleStatus ResolveExportByOrdinal(
        std::string_view module_name, std::uint16_t ordinal,
        std::uint64_t& address) const;

    void Clear() noexcept;
    [[nodiscard]] std::size_t ModuleCount() const noexcept { return modules_.size(); }

private:
    struct ExportEntry {
        std::string name;
        std::uint16_t ordinal{0};
        bool by_ordinal{false};
        std::uint64_t address{0};
    };

    struct ModuleEntry {
        std::string name;
        GuestModuleRoute route{GuestModuleRoute::Unavailable};
        std::vector<ExportEntry> exports;
    };

    [[nodiscard]] static bool NormalizeModuleName(
        std::string_view input, std::string& normalized);
    [[nodiscard]] static bool IsValidExportName(std::string_view name) noexcept;
    [[nodiscard]] ModuleEntry* FindMutable(std::string_view normalized) noexcept;
    [[nodiscard]] const ModuleEntry* Find(std::string_view normalized) const noexcept;

    std::vector<ModuleEntry> modules_;
};

} // namespace gamehub::wine
