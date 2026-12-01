#include "runtime/wine/WineJitBridge.h"

#include <limits>

namespace gamehub::wine {

WineJitBridgeStatus WineJitBridge::CompileBlock(
    const GuestCpuContext& context, std::uint64_t guest_code_address,
    std::span<const std::uint8_t> guest_code, WineJitBlock& output) {
    output = {};
    if (!context.initialized || context.stack_base <= context.stack_limit ||
        context.stack_pointer < context.stack_limit ||
        context.stack_pointer >= context.stack_base)
        return WineJitBridgeStatus::InvalidContext;

    const auto expected = context.architecture == GuestArchitecture::X86
        ? jit::GuestArchitecture::X86 : jit::GuestArchitecture::X64;
    if (context.architecture != GuestArchitecture::X86 &&
        context.architecture != GuestArchitecture::X64)
        return WineJitBridgeStatus::ArchitectureMismatch;
    if (guest_code.empty() ||
        guest_code_address > std::numeric_limits<std::uint64_t>::max() - guest_code.size())
        return WineJitBridgeStatus::InvalidCodeRange;
    if (context.architecture == GuestArchitecture::X86 &&
        (guest_code_address > 0xFFFFFFFFULL ||
         guest_code.size() > 0x100000000ULL - guest_code_address))
        return WineJitBridgeStatus::InvalidCodeRange;

    output.result = engine_.CompileBlock(expected, guest_code);
    output.guest_address = guest_code_address;
    output.guest_size = guest_code.size();
    return output.result.status == jit::JitStatus::Success
        ? WineJitBridgeStatus::Success : WineJitBridgeStatus::JitRejected;
}

const char* GetWineJitBridgeStatusName(WineJitBridgeStatus status) noexcept {
    switch (status) {
    case WineJitBridgeStatus::Success: return "success";
    case WineJitBridgeStatus::InvalidContext: return "invalid-context";
    case WineJitBridgeStatus::ArchitectureMismatch: return "architecture-mismatch";
    case WineJitBridgeStatus::InvalidCodeRange: return "invalid-code-range";
    case WineJitBridgeStatus::JitRejected: return "jit-rejected";
    }
    return "unknown";
}

} // namespace gamehub::wine
