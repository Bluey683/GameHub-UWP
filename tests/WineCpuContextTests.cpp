#include "runtime/wine/WineCpuContext.h"

#include <cassert>
#include <cstdint>

int main() {
    using namespace gamehub::wine;
    GuestCpuContext context{};
    assert(PrepareInitialCpuContext(GuestArchitecture::X64, 0x140000000ULL,
        0x2000, 0x1000, 0x70000000, 0x10000, context) == CpuContextStatus::Success);
    assert(context.initialized && context.instruction_pointer == 0x140001000ULL);
    assert((context.stack_pointer & 0xFULL) == 8);
    assert(context.flags == 2 && context.stack_pointer >= context.stack_limit);

    assert(PrepareInitialCpuContext(GuestArchitecture::X86, 0x400000,
        0x2000, 0x1000, 0x70000000, 0x10000, context) == CpuContextStatus::Success);
    assert(context.instruction_pointer == 0x401000);
    assert(context.stack_pointer <= 0xFFFFFFFFULL);

    assert(PrepareInitialCpuContext(GuestArchitecture::X86, 0x100000000ULL,
        0x2000, 0x1000, 0x70000000, 0x10000, context) ==
        CpuContextStatus::AddressOutOfRange);
    assert(PrepareInitialCpuContext(GuestArchitecture::X64, 0x140000000ULL,
        0x2000, 0x2000, 0x70000000, 0x10000, context) ==
        CpuContextStatus::InvalidEntryPoint);
    assert(PrepareInitialCpuContext(GuestArchitecture::X64, 0x140000000ULL,
        0x2000, 0x1000, 0x70000000, 32, context) == CpuContextStatus::InvalidStack);
    return 0;
}
