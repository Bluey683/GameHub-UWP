#include "runtime/wine/WineFileDescriptors.h"

#include <cassert>

int main() {
    using namespace gamehub::wine;

    assert(WineFileDescriptors::IsValidLeafName(L"game.dat"));
    assert(!WineFileDescriptors::IsValidLeafName(L""));
    assert(!WineFileDescriptors::IsValidLeafName(L".."));
    assert(!WineFileDescriptors::IsValidLeafName(L"../outside.dat"));
    assert(!WineFileDescriptors::IsValidLeafName(L"folder\\file.dat"));
    assert(!WineFileDescriptors::IsValidLeafName(L"C:outside.dat"));

    WineFileDescriptors files(L"");
    WineFileStatus status = WineFileStatus::Success;
    assert(files.Open(L"save.dat", WineFileOpenMode::Read, status) == -1);
    assert(status == WineFileStatus::InvalidPath);

    std::size_t transferred = 0;
    assert(files.Read(3, nullptr, 1, transferred) == WineFileStatus::InvalidBuffer);
    assert(files.Write(3, nullptr, 1, transferred) == WineFileStatus::InvalidBuffer);
    assert(files.Close(3) == (WineFileDescriptors::IsBackendAvailable()
        ? WineFileStatus::InvalidDescriptor
        : WineFileStatus::BackendUnavailable));

    assert(GetWineFileStatusName(WineFileStatus::Success) != nullptr);
    return 0;
}
