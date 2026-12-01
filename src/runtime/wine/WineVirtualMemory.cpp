#include "runtime/wine/WineVirtualMemory.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#endif

namespace gamehub::wine {

void* WineVirtualMemory::AllocateReadWrite(std::size_t size,
                                          VirtualMemoryStatus& status) noexcept {
    if (size == 0) {
        status = VirtualMemoryStatus::InvalidSize;
        return nullptr;
    }

#if defined(_WIN32)
    void* memory = ::VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (memory == nullptr) {
        status = VirtualMemoryStatus::AllocationFailed;
        return nullptr;
    }

    status = VirtualMemoryStatus::Success;
    return memory;
#else
    status = VirtualMemoryStatus::BackendUnavailable;
    return nullptr;
#endif
}

VirtualMemoryStatus WineVirtualMemory::Release(void* address) noexcept {
    if (address == nullptr) {
        return VirtualMemoryStatus::InvalidAddress;
    }

#if defined(_WIN32)
    return ::VirtualFree(address, 0, MEM_RELEASE)
        ? VirtualMemoryStatus::Success
        : VirtualMemoryStatus::ReleaseFailed;
#else
    (void)address;
    return VirtualMemoryStatus::BackendUnavailable;
#endif
}

const char* GetVirtualMemoryStatusName(VirtualMemoryStatus status) noexcept {
    switch (status) {
    case VirtualMemoryStatus::Success: return "Success";
    case VirtualMemoryStatus::InvalidSize: return "InvalidSize";
    case VirtualMemoryStatus::InvalidAddress: return "InvalidAddress";
    case VirtualMemoryStatus::BackendUnavailable: return "BackendUnavailable";
    case VirtualMemoryStatus::AllocationFailed: return "AllocationFailed";
    case VirtualMemoryStatus::ReleaseFailed: return "ReleaseFailed";
    }
    return "Unknown";
}

} // namespace gamehub::wine
