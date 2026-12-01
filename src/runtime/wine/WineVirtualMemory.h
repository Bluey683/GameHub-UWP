#pragma once

#include <cstddef>
#include <cstdint>

namespace gamehub::wine {

enum class VirtualMemoryStatus : std::uint8_t {
    Success,
    InvalidSize,
    InvalidAddress,
    BackendUnavailable,
    AllocationFailed,
    ReleaseFailed
};

// Owns no allocations: callers must release every successful allocation.
// This first backend intentionally supports read/write data pages only.
// Executable permissions and protection changes are deliberately absent.
class WineVirtualMemory final {
public:
    [[nodiscard]] static void* AllocateReadWrite(std::size_t size,
                                                 VirtualMemoryStatus& status) noexcept;
    [[nodiscard]] static VirtualMemoryStatus Release(void* address) noexcept;
};

[[nodiscard]] const char* GetVirtualMemoryStatusName(VirtualMemoryStatus status) noexcept;

} // namespace gamehub::wine
