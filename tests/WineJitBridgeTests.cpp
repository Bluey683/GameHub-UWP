#include "runtime/wine/WineJitBridge.h"

#include <array>
#include <cassert>
#include <cstdint>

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
    return 0;
}
