#include "runtime/wine/WineVirtualMemory.h"

#include <cassert>
#include <cstdint>

int main() {
    using namespace gamehub::wine;

    VirtualMemoryStatus status = VirtualMemoryStatus::Success;
    assert(WineVirtualMemory::AllocateReadWrite(0, status) == nullptr);
    assert(status == VirtualMemoryStatus::InvalidSize);
    assert(WineVirtualMemory::Release(nullptr) == VirtualMemoryStatus::InvalidAddress);

#if defined(_WIN32)
    void* memory = WineVirtualMemory::AllocateReadWrite(4096, status);
    assert(memory != nullptr);
    assert(status == VirtualMemoryStatus::Success);

    auto* bytes = static_cast<std::uint8_t*>(memory);
    bytes[0] = 0x5A;
    assert(bytes[0] == 0x5A);
    assert(WineVirtualMemory::Release(memory) == VirtualMemoryStatus::Success);
#else
    assert(WineVirtualMemory::AllocateReadWrite(4096, status) == nullptr);
    assert(status == VirtualMemoryStatus::BackendUnavailable);
#endif

    assert(GetVirtualMemoryStatusName(VirtualMemoryStatus::Success) != nullptr);
    return 0;
}
