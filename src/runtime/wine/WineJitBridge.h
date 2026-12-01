#pragma once

#include "runtime/jit/JitEngine.h"
#include "runtime/wine/WineCpuContext.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace gamehub::wine {

enum class WineJitBridgeStatus : std::uint8_t {
    Success, InvalidContext, ArchitectureMismatch, InvalidCodeRange, JitRejected
};

struct WineJitBlock {
    jit::JitResult result;
    std::uint64_t guest_address{};
    std::size_t guest_size{};
};

// Connects a validated guest CPU context to the existing JIT block API.
// Returned host bytes are inert data; this bridge never invokes them.
class WineJitBridge final {
public:
    explicit WineJitBridge(jit::JitEngine& engine) noexcept : engine_(engine) {}

    [[nodiscard]] WineJitBridgeStatus CompileBlock(
        const GuestCpuContext& context, std::uint64_t guest_code_address,
        std::span<const std::uint8_t> guest_code, WineJitBlock& output);

private:
    jit::JitEngine& engine_;
};

[[nodiscard]] const char* GetWineJitBridgeStatusName(WineJitBridgeStatus status) noexcept;

} // namespace gamehub::wine
