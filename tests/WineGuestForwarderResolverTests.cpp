#include "runtime/wine/WineGuestForwarderResolver.h"

#include <cassert>
#include <cstdint>
#include <string_view>

namespace {
bool Lookup(void*, std::string_view module, std::string_view symbol,
            std::uint32_t ordinal, bool by_ordinal,
            gamehub::wine::PeExportSymbol& result,
            std::uint64_t& base) noexcept {
    using namespace gamehub::wine;
    if (module == "KERNELBASE.dll" && !by_ordinal && symbol == "Sleep") {
        result = {}; result.function_rva = 0x1200; base = 0x180000000ULL; return true;
    }
    if (module == "API-MS-WIN-CORE.dll" && !by_ordinal && symbol == "Sleep") {
        result = {}; result.forwarded = true;
        result.forwarder = "KERNELBASE.Sleep"; base = 0x181000000ULL; return true;
    }
    if (module == "NTDLL.dll" && by_ordinal && ordinal == 42) {
        result = {}; result.function_rva = 0x2200; base = 0x7ff000000000ULL; return true;
    }
    if (module == "CYCLE.dll" && !by_ordinal && symbol == "Loop") {
        result = {}; result.forwarded = true;
        result.forwarder = "CYCLE.Loop"; base = 0x182000000ULL; return true;
    }
    return false;
}
}

int main() {
    using namespace gamehub::wine;
    std::uint64_t address = 99;
    assert(WineGuestForwarderResolver::Resolve(
        "app.dll", "API-MS-WIN-CORE.Sleep", Lookup, nullptr, address) ==
        ForwarderResolveStatus::Success);
    assert(address == 0x180001200ULL);

    assert(WineGuestForwarderResolver::Resolve(
        "app.dll", "NTDLL.#42", Lookup, nullptr, address) ==
        ForwarderResolveStatus::Success);
    assert(address == 0x7ff000002200ULL);

    assert(WineGuestForwarderResolver::Resolve(
        "app.dll", "CYCLE.Loop", Lookup, nullptr, address) ==
        ForwarderResolveStatus::ForwarderCycle);
    assert(address == 0);

    assert(WineGuestForwarderResolver::Resolve(
        "app.dll", "bad-forwarder", Lookup, nullptr, address) ==
        ForwarderResolveStatus::InvalidForwarder);
    assert(WineGuestForwarderResolver::Resolve(
        "app.dll", "KERNELBASE.Sleep", nullptr, nullptr, address) ==
        ForwarderResolveStatus::InvalidArgument);
    return 0;
}
