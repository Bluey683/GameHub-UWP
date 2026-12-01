#pragma once

#include "runtime/wine/WineGuestProcess.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace gamehub::wine {

enum class CpuContextStatus : std::uint8_t {
    Success, InvalidArgument, UnsupportedArchitecture, AddressOutOfRange,
    InvalidStack, InvalidEntryPoint, ArchitectureMismatch
};

struct GuestCpuContext {
    GuestArchitecture architecture{GuestArchitecture::X86};
    std::array<std::uint64_t, 16> general_registers{};
    std::uint64_t instruction_pointer{};
    std::uint64_t stack_pointer{};
    std::uint64_t flags{2};
    std::uint64_t stack_limit{};
    std::uint64_t stack_base{};
    bool initialized{false};
};

// Prepares metadata for a guest's initial register state. Stack memory is
// supplied by the caller and remains data-only; this function executes nothing.
[[nodiscard]] CpuContextStatus PrepareInitialCpuContext(
    GuestArchitecture architecture, std::uint64_t guest_image_base,
    std::uint32_t image_size, std::uint32_t entry_point_rva,
    std::uint64_t guest_stack_base, std::size_t guest_stack_size,
    GuestCpuContext& output) noexcept;

[[nodiscard]] const char* GetCpuContextStatusName(CpuContextStatus status) noexcept;

} // namespace gamehub::wine
