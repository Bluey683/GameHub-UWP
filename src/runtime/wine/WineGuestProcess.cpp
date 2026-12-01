#include "runtime/wine/WineGuestProcess.h"

#include <limits>
#include <utility>

namespace gamehub::wine {
namespace {
constexpr std::uint16_t MachineI386 = 0x014c;
constexpr std::uint16_t MachineAmd64 = 0x8664;
}

GuestProcessStatus WineGuestProcessManager::Prepare(
    const pe::ImageInfo& image, std::string image_name, std::uint64_t& process_id) {
    process_id = 0;
    if (image_name.empty() || image.image_size == 0 || image.entry_point_rva >= image.image_size)
        return GuestProcessStatus::InvalidArgument;

    GuestArchitecture architecture{};
    if (image.format == pe::Format::Pe32 && image.machine == MachineI386)
        architecture = GuestArchitecture::X86;
    else if (image.format == pe::Format::Pe32Plus && image.machine == MachineAmd64)
        architecture = GuestArchitecture::X64;
    else
        return GuestProcessStatus::UnsupportedMachine;

    if (next_id_ == 0 || next_id_ == std::numeric_limits<std::uint64_t>::max())
        return GuestProcessStatus::IdentifierExhausted;

    GuestProcessInfo info;
    info.id = next_id_++;
    info.architecture = architecture;
    info.state = GuestProcessState::Prepared;
    info.image_name = std::move(image_name);
    info.entry_point_rva = image.entry_point_rva;
    info.image_size = image.image_size;
    processes_.push_back(std::move(info));
    process_id = processes_.back().id;
    return GuestProcessStatus::Success;
}

GuestProcessStatus WineGuestProcessManager::Start(std::uint64_t process_id) noexcept {
    auto* process = Find(process_id);
    if (process == nullptr) return GuestProcessStatus::NotFound;
    if (process->state != GuestProcessState::Prepared) return GuestProcessStatus::InvalidState;
    // Deliberately fail closed: this project has no guest PE loader or execution backend.
    return GuestProcessStatus::ProcessBackendUnavailable;
}

GuestProcessStatus WineGuestProcessManager::RequestStop(std::uint64_t process_id) noexcept {
    auto* process = Find(process_id);
    if (process == nullptr) return GuestProcessStatus::NotFound;
    if (process->state != GuestProcessState::Running &&
        process->state != GuestProcessState::Starting)
        return GuestProcessStatus::InvalidState;
    process->state = GuestProcessState::StopRequested;
    return GuestProcessStatus::Success;
}

GuestProcessStatus WineGuestProcessManager::MarkExited(
    std::uint64_t process_id, int exit_code) noexcept {
    auto* process = Find(process_id);
    if (process == nullptr) return GuestProcessStatus::NotFound;
    if (process->state != GuestProcessState::Running &&
        process->state != GuestProcessState::StopRequested)
        return GuestProcessStatus::InvalidState;
    process->exit_code = exit_code;
    process->state = GuestProcessState::Exited;
    return GuestProcessStatus::Success;
}

GuestProcessStatus WineGuestProcessManager::MarkFailed(std::uint64_t process_id) noexcept {
    auto* process = Find(process_id);
    if (process == nullptr) return GuestProcessStatus::NotFound;
    if (process->state == GuestProcessState::Exited ||
        process->state == GuestProcessState::Failed)
        return GuestProcessStatus::InvalidState;
    process->state = GuestProcessState::Failed;
    return GuestProcessStatus::Success;
}

GuestProcessStatus WineGuestProcessManager::Query(
    std::uint64_t process_id, GuestProcessInfo& info) const {
    const auto* process = Find(process_id);
    if (process == nullptr) return GuestProcessStatus::NotFound;
    info = *process;
    return GuestProcessStatus::Success;
}

std::vector<GuestProcessInfo> WineGuestProcessManager::List() const { return processes_; }

void WineGuestProcessManager::Clear() noexcept {
    processes_.clear();
    next_id_ = 1;
}

GuestProcessInfo* WineGuestProcessManager::Find(std::uint64_t id) noexcept {
    for (auto& process : processes_) if (process.id == id) return &process;
    return nullptr;
}
const GuestProcessInfo* WineGuestProcessManager::Find(std::uint64_t id) const noexcept {
    for (const auto& process : processes_) if (process.id == id) return &process;
    return nullptr;
}

const char* GetGuestArchitectureName(GuestArchitecture value) noexcept {
    switch (value) {
    case GuestArchitecture::X86: return "x86";
    case GuestArchitecture::X64: return "x64";
    }
    return "unknown";
}
const char* GetGuestProcessStateName(GuestProcessState value) noexcept {
    switch (value) {
    case GuestProcessState::Prepared: return "prepared";
    case GuestProcessState::Starting: return "starting";
    case GuestProcessState::Running: return "running";
    case GuestProcessState::StopRequested: return "stop-requested";
    case GuestProcessState::Exited: return "exited";
    case GuestProcessState::Failed: return "failed";
    }
    return "unknown";
}
const char* GetGuestProcessStatusName(GuestProcessStatus value) noexcept {
    switch (value) {
    case GuestProcessStatus::Success: return "success";
    case GuestProcessStatus::InvalidArgument: return "invalid-argument";
    case GuestProcessStatus::UnsupportedMachine: return "unsupported-machine";
    case GuestProcessStatus::NotFound: return "not-found";
    case GuestProcessStatus::InvalidState: return "invalid-state";
    case GuestProcessStatus::ProcessBackendUnavailable: return "process-backend-unavailable";
    case GuestProcessStatus::IdentifierExhausted: return "identifier-exhausted";
    }
    return "unknown";
}
} // namespace gamehub::wine
