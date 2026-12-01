#pragma once

#include "runtime/wine/WineGuestModuleRegistry.h"
#include "runtime/wine/WinePeImageLoader.h"

namespace gamehub::wine {

// Bridges PE import resolution to the explicit guest-module registry.
// It never loads DLLs or invents host API addresses: only previously
// registered exports can be resolved.
class WineGuestImportResolver final {
public:
    explicit WineGuestImportResolver(const WineGuestModuleRegistry& registry) noexcept
        : registry_(&registry) {}

    [[nodiscard]] static bool Resolve(
        void* context, const PeImportSymbol& symbol,
        std::uint64_t& guest_address) noexcept;

private:
    const WineGuestModuleRegistry* registry_{};
};

} // namespace gamehub::wine
