#include "runtime/wine/WineGuestImportResolver.h"

#include <cassert>
#include <cstdint>

int main() {
    using namespace gamehub::wine;

    WineGuestModuleRegistry registry;
    assert(registry.RegisterModule("game.dll", GuestModuleRoute::Guest) ==
           GuestModuleStatus::Success);
    assert(registry.RegisterExportByName("game.dll", "StartGame", 0x180012340ULL) ==
           GuestModuleStatus::Success);
    assert(registry.RegisterExportByOrdinal("game.dll", 7, 0x180056780ULL) ==
           GuestModuleStatus::Success);

    WineGuestImportResolver resolver(registry);
    PeImportSymbol named{"game.dll", "StartGame", 0, false};
    std::uint64_t address = 0;
    assert(WineGuestImportResolver::Resolve(&resolver, named, address));
    assert(address == 0x180012340ULL);

    PeImportSymbol ordinal{"game.dll", {}, 7, true};
    address = 0;
    assert(WineGuestImportResolver::Resolve(&resolver, ordinal, address));
    assert(address == 0x180056780ULL);

    PeImportSymbol missing{"game.dll", "Missing", 0, false};
    address = 0xFFFFFFFFULL;
    assert(!WineGuestImportResolver::Resolve(&resolver, missing, address));
    assert(address == 0);

    PeImportSymbol unknown_module{"missing.dll", "StartGame", 0, false};
    assert(!WineGuestImportResolver::Resolve(&resolver, unknown_module, address));

    assert(!WineGuestImportResolver::Resolve(nullptr, named, address));
    assert(!WineGuestImportResolver::Resolve(&resolver, PeImportSymbol{}, address));
    return 0;
}
