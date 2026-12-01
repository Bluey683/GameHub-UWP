#include "runtime/wine/WineGuestModuleRegistry.h"

#include <cassert>
#include <cstdint>

int main() {
    using namespace gamehub::wine;

    WineGuestModuleRegistry registry;
    assert(registry.RegisterModule("KERNEL32.DLL", GuestModuleRoute::Builtin) ==
           GuestModuleStatus::Success);
    assert(registry.RegisterModule("gameplugin.dll", GuestModuleRoute::Guest) ==
           GuestModuleStatus::Success);
    assert(registry.RegisterModule("unavailable.dll", GuestModuleRoute::Unavailable) ==
           GuestModuleStatus::Success);

    assert(registry.RegisterModule("kernel32.dll", GuestModuleRoute::System) ==
           GuestModuleStatus::ModuleAlreadyRegistered);
    assert(registry.RegisterModule("../kernel32.dll", GuestModuleRoute::System) ==
           GuestModuleStatus::InvalidModuleName);
    assert(registry.RegisterModule("kernel32.exe", GuestModuleRoute::System) ==
           GuestModuleStatus::InvalidModuleName);

    assert(registry.RegisterExportByName("kernel32.dll", "CreateFileW", 0x10001000) ==
           GuestModuleStatus::Success);
    assert(registry.RegisterExportByName("KERNEL32.DLL", "CreateFileW", 0x10002000) ==
           GuestModuleStatus::ExportAlreadyRegistered);
    assert(registry.RegisterExportByOrdinal("kernel32.dll", 17, 0x10003000) ==
           GuestModuleStatus::Success);
    assert(registry.RegisterExportByOrdinal("kernel32.dll", 0, 0x10004000) ==
           GuestModuleStatus::InvalidArgument);
    assert(registry.RegisterExportByName("missing.dll", "Foo", 0x10005000) ==
           GuestModuleStatus::ModuleNotFound);
    assert(registry.RegisterExportByName("kernel32.dll", "Bad\\Name", 0x10006000) ==
           GuestModuleStatus::Success);

    std::uint64_t address = 123;
    assert(registry.ResolveExportByName("KERNEL32.DLL", "CreateFileW", address) ==
           GuestModuleStatus::Success);
    assert(address == 0x10001000);
    assert(registry.ResolveExportByOrdinal("kernel32.dll", 17, address) ==
           GuestModuleStatus::Success);
    assert(address == 0x10003000);
    assert(registry.ResolveExportByName("kernel32.dll", "Missing", address) ==
           GuestModuleStatus::ExportNotFound);
    assert(address == 0);
    assert(registry.ResolveExportByOrdinal("not-found.dll", 2, address) ==
           GuestModuleStatus::ModuleNotFound);

    GuestModuleInfo info;
    assert(registry.FindModule("KeRnEl32.DlL", info));
    assert(info.name == "kernel32.dll");
    assert(info.route == GuestModuleRoute::Builtin);
    assert(info.export_count == 3);
    assert(registry.FindModule("unavailable.dll", info));
    assert(info.route == GuestModuleRoute::Unavailable);
    assert(!registry.FindModule("../unavailable.dll", info));

    registry.Clear();
    assert(registry.ModuleCount() == 0);
    assert(!registry.FindModule("kernel32.dll", info));
    return 0;
}
