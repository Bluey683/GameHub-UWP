#include "runtime/wine/WineJitBridge.h"
#include "runtime/jit/X64Emitter.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <memory>

int main() {
    using namespace gamehub;
    wine::GuestCpuContext context{};
    assert(wine::PrepareInitialCpuContext(wine::GuestArchitecture::X64,
        0x140000000ULL, 0x2000, 0x1000, 0x70000000, 0x10000, context) ==
        wine::CpuContextStatus::Success);

    jit::JitPolicy policy{}; // Dynamic code deliberately remains disabled.
    jit::JitEngine engine(policy);
    wine::WineJitBridge bridge(engine);
    const std::array<std::uint8_t, 1> code{0x90};
    wine::WineJitBlock output{};
    assert(bridge.CompileBlock(context, context.instruction_pointer, code, output) ==
        wine::WineJitBridgeStatus::JitRejected);
    assert(output.result.status == jit::JitStatus::DisabledByPolicy);

    // Validate decoder/emitter/JitEngine integration without executing host bytes.
    jit::JitPolicy compile_policy{};
    compile_policy.allow_dynamic_code = true;
    auto backend = std::make_shared<jit::BasicX64JitBackend>();
    jit::JitEngine compile_engine(compile_policy, backend);
    wine::WineJitBridge compile_bridge(compile_engine);
    assert(compile_bridge.CompileBlock(context, context.instruction_pointer,
        code, output) == wine::WineJitBridgeStatus::Success);
    assert(output.result.block && output.result.block->host_code.size() == 1);
    assert(output.result.block->host_code[0] == 0x90);
    // Emitted bytes remain inert data: no executable allocation or invocation.
    return 0;
}
