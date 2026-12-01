#pragma once

#include "runtime/wine/WinePeImageLoader.h"

#include <cstdint>
#include <string_view>

namespace gamehub::wine {

// Looks up an export in a mapped guest module. The callback must only return
// already-loaded, policy-approved guest modules; it must not load arbitrary paths.
using WineGuestExportLookup = bool (*)(
    void* context, std::string_view module_name,
    std::string_view symbol_name, std::uint32_t ordinal, bool by_ordinal,
    PeExportSymbol& exported, std::uint64_t& module_base) noexcept;

enum class ForwarderResolveStatus : std::uint8_t {
    Success,
    InvalidArgument,
    InvalidForwarder,
    ModuleNotFound,
    ExportNotFound,
    ForwarderCycle,
    ForwarderDepthExceeded,
    AddressOverflow
};

class WineGuestForwarderResolver final {
public:
    static constexpr std::size_t MaximumForwarderDepth = 16;

    // Resolves chains such as "KERNELBASE.Sleep" and "NTDLL.#123".
    // The callback controls module policy and supplies mapped guest image bases.
    [[nodiscard]] static ForwarderResolveStatus Resolve(
        std::string_view source_module, std::string_view forwarder,
        WineGuestExportLookup lookup, void* context,
        std::uint64_t& guest_address) noexcept;
};

[[nodiscard]] const char* GetForwarderResolveStatusName(
    ForwarderResolveStatus status) noexcept;

} // namespace gamehub::wine
