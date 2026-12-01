#include "runtime/wine/WineGuestImportResolver.h"

namespace gamehub::wine {

bool WineGuestImportResolver::Resolve(
    void* context, const PeImportSymbol& symbol,
    std::uint64_t& guest_address) noexcept {
    guest_address = 0;
    if (context == nullptr || symbol.dll_name.empty()) return false;

    const auto* self = static_cast<const WineGuestImportResolver*>(context);
    if (self->registry_ == nullptr) return false;

    GuestModuleInfo module;
    if (!self->registry_->FindModule(symbol.dll_name, module) ||
        module.route == GuestModuleRoute::Unavailable ||
        module.route == GuestModuleRoute::System ||
        module.route == GuestModuleRoute::Builtin) {
        // System/Builtin routes need their own audited host-bridge resolvers.
        // This adapter only resolves addresses registered for Guest PE images.
        return false;
    }

    const auto status = symbol.by_ordinal
        ? self->registry_->ResolveExportByOrdinal(
              symbol.dll_name, symbol.ordinal, guest_address)
        : self->registry_->ResolveExportByName(
              symbol.dll_name, symbol.symbol_name, guest_address);
    if (status != GuestModuleStatus::Success || guest_address == 0) {
        guest_address = 0;
        return false;
    }
    return true;
}

} // namespace gamehub::wine
