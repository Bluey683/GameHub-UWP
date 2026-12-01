#include "runtime/wine/WineCpuContext.h"

#include <limits>

namespace gamehub::wine {

CpuContextStatus PrepareInitialCpuContext(
    GuestArchitecture architecture, std::uint64_t guest_image_base,
    std::uint32_t image_size, std::uint32_t entry_point_rva,
    std::uint64_t guest_stack_base, std::size_t guest_stack_size,
    GuestCpuContext& output) noexcept {
    output = {};
    if (image_size == 0 || entry_point_rva >= image_size ||
        guest_image_base > std::numeric_limits<std::uint64_t>::max() - entry_point_rva)
        return CpuContextStatus::InvalidEntryPoint;
    if (guest_stack_size < 4096 ||
        guest_stack_base > std::numeric_limits<std::uint64_t>::max() - guest_stack_size)
        return CpuContextStatus::InvalidStack;

    const std::uint64_t stack_top = guest_stack_base + guest_stack_size;
    if (architecture == GuestArchitecture::X86) {
        if (guest_image_base > 0xFFFFFFFFULL ||
            guest_image_base + entry_point_rva > 0xFFFFFFFFULL ||
            stack_top > 0x100000000ULL)
            return CpuContextStatus::AddressOutOfRange;
        output.stack_pointer = (stack_top & ~std::uint64_t{0xF}) - 4U;
        if (output.stack_pointer < guest_stack_base)
            return CpuContextStatus::InvalidStack;
    } else if (architecture == GuestArchitecture::X64) {
        // Windows x64 entry stack is 16-byte aligned before the CALL return
        // address is pushed; the initial guest entry observes RSP % 16 == 8.
        output.stack_pointer = (stack_top & ~std::uint64_t{0xF}) - 8U;
        if (output.stack_pointer < guest_stack_base)
            return CpuContextStatus::InvalidStack;
    } else {
        return CpuContextStatus::UnsupportedArchitecture;
    }

    output.architecture = architecture;
    output.instruction_pointer = guest_image_base + entry_point_rva;
    output.stack_limit = guest_stack_base;
    output.stack_base = stack_top;
    output.flags = 2; // Reserved bit 1 is always set in EFLAGS/RFLAGS.
    output.initialized = true;
    return CpuContextStatus::Success;
}

const char* GetCpuContextStatusName(CpuContextStatus status) noexcept {
    switch (status) {
    case CpuContextStatus::Success: return "success";
    case CpuContextStatus::InvalidArgument: return "invalid-argument";
    case CpuContextStatus::UnsupportedArchitecture: return "unsupported-architecture";
    case CpuContextStatus::AddressOutOfRange: return "address-out-of-range";
    case CpuContextStatus::InvalidStack: return "invalid-stack";
    case CpuContextStatus::InvalidEntryPoint: return "invalid-entry-point";
    case CpuContextStatus::ArchitectureMismatch: return "architecture-mismatch";
    }
    return "unknown";
}

} // namespace gamehub::wine
