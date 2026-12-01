#include "runtime/wine/WineGuestProcess.h"

#include <cassert>

int main() {
    using namespace gamehub;
    wine::WineGuestProcessManager manager;
    pe::ImageInfo x86{};
    x86.format = pe::Format::Pe32;
    x86.machine = 0x014c;
    x86.entry_point_rva = 0x1000;
    x86.image_size = 0x4000;

    std::uint64_t id = 0;
    assert(manager.Prepare(x86, "sample-x86.exe", id) == wine::GuestProcessStatus::Success);
    assert(id != 0);
    wine::GuestProcessInfo info{};
    assert(manager.Query(id, info) == wine::GuestProcessStatus::Success);
    assert(info.architecture == wine::GuestArchitecture::X86);
    assert(info.state == wine::GuestProcessState::Prepared);
    assert(manager.Start(id) == wine::GuestProcessStatus::ProcessBackendUnavailable);
    assert(manager.Query(id, info) == wine::GuestProcessStatus::Success);
    assert(info.state == wine::GuestProcessState::Prepared);

    pe::ImageInfo x64{};
    x64.format = pe::Format::Pe32Plus;
    x64.machine = 0x8664;
    x64.entry_point_rva = 0x200;
    x64.image_size = 0x2000;
    assert(manager.Prepare(x64, "sample-x64.exe", id) == wine::GuestProcessStatus::Success);
    assert(manager.Query(id, info) == wine::GuestProcessStatus::Success);
    assert(info.architecture == wine::GuestArchitecture::X64);

    x64.machine = 0x014c;
    assert(manager.Prepare(x64, "mismatch.exe", id) == wine::GuestProcessStatus::UnsupportedMachine);
    x64.machine = 0x8664;
    x64.entry_point_rva = x64.image_size;
    assert(manager.Prepare(x64, "bad-entry.exe", id) == wine::GuestProcessStatus::InvalidArgument);

    assert(manager.MarkFailed(info.id) == wine::GuestProcessStatus::Success);
    assert(manager.Query(info.id, info) == wine::GuestProcessStatus::Success);
    assert(info.state == wine::GuestProcessState::Failed);
    assert(manager.List().size() == 2);
    manager.Clear();
    assert(manager.List().empty());
    return 0;
}
