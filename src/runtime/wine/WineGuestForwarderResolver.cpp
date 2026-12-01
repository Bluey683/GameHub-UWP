#include "runtime/wine/WineGuestForwarderResolver.h"

#include <array>
#include <charconv>
#include <limits>
#include <string>

namespace gamehub::wine {
namespace {
bool ParseForwarder(std::string_view value, std::string& module,
                    std::string& symbol, std::uint32_t& ordinal,
                    bool& by_ordinal) {
    const auto separator = value.rfind('.');
    if (separator == std::string_view::npos || separator == 0 ||
        separator + 1 >= value.size()) return false;
    const auto module_part = value.substr(0, separator);
    const auto symbol_part = value.substr(separator + 1);
    if (module_part.size() > 128 || symbol_part.size() > 512) return false;
    for (const unsigned char ch : module_part) {
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
              (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) return false;
    }
    for (const unsigned char ch : symbol_part) {
        if (ch < 0x21 || ch > 0x7e) return false;
    }
    module.assign(module_part);
    if (module.find('.') == std::string::npos) module += ".dll";
    symbol.clear();
    ordinal = 0;
    by_ordinal = false;
    if (symbol_part.front() == '#') {
        const auto digits = symbol_part.substr(1);
        if (digits.empty()) return false;
        const auto result = std::from_chars(digits.data(),
            digits.data() + digits.size(), ordinal);
        if (result.ec != std::errc{} || result.ptr != digits.data() + digits.size() ||
            ordinal == 0) return false;
        by_ordinal = true;
    } else {
        symbol.assign(symbol_part);
    }
    return true;
}
}

ForwarderResolveStatus WineGuestForwarderResolver::Resolve(
    std::string_view source_module, std::string_view forwarder,
    WineGuestExportLookup lookup, void* context,
    std::uint64_t& guest_address) noexcept {
    guest_address = 0;
    if (source_module.empty() || forwarder.empty() || lookup == nullptr)
        return ForwarderResolveStatus::InvalidArgument;

    std::array<std::string, MaximumForwarderDepth> visited{};
    std::string module;
    std::string symbol;
    std::uint32_t ordinal{};
    bool by_ordinal{};
    try {
        if (!ParseForwarder(forwarder, module, symbol, ordinal, by_ordinal))
            return ForwarderResolveStatus::InvalidForwarder;

        for (std::size_t depth = 0; depth < MaximumForwarderDepth; ++depth) {
            const std::string key = module + "!" +
                (by_ordinal ? ("#" + std::to_string(ordinal)) : symbol);
            for (std::size_t i = 0; i < depth; ++i) {
                if (visited[i] == key) return ForwarderResolveStatus::ForwarderCycle;
            }
            visited[depth] = key;

            PeExportSymbol exported{};
            std::uint64_t image_base{};
            if (!lookup(context, module, symbol, ordinal, by_ordinal,
                        exported, image_base))
                return ForwarderResolveStatus::ExportNotFound;
            if (image_base == 0) return ForwarderResolveStatus::InvalidArgument;

            if (!exported.forwarded) {
                if (exported.function_rva == 0 ||
                    image_base > std::numeric_limits<std::uint64_t>::max() -
                                     exported.function_rva)
                    return ForwarderResolveStatus::AddressOverflow;
                guest_address = image_base + exported.function_rva;
                return ForwarderResolveStatus::Success;
            }

            if (depth + 1 == MaximumForwarderDepth)
                return ForwarderResolveStatus::ForwarderDepthExceeded;
            if (!ParseForwarder(exported.forwarder, module, symbol,
                                ordinal, by_ordinal))
                return ForwarderResolveStatus::InvalidForwarder;
        }
    } catch (...) {
        guest_address = 0;
        return ForwarderResolveStatus::InvalidArgument;
    }
    return ForwarderResolveStatus::ForwarderDepthExceeded;
}

const char* GetForwarderResolveStatusName(ForwarderResolveStatus status) noexcept {
    switch (status) {
    case ForwarderResolveStatus::Success: return "success";
    case ForwarderResolveStatus::InvalidArgument: return "invalid-argument";
    case ForwarderResolveStatus::InvalidForwarder: return "invalid-forwarder";
    case ForwarderResolveStatus::ModuleNotFound: return "module-not-found";
    case ForwarderResolveStatus::ExportNotFound: return "export-not-found";
    case ForwarderResolveStatus::ForwarderCycle: return "forwarder-cycle";
    case ForwarderResolveStatus::ForwarderDepthExceeded: return "forwarder-depth-exceeded";
    case ForwarderResolveStatus::AddressOverflow: return "address-overflow";
    }
    return "unknown";
}
} // namespace gamehub::wine
