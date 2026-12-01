#pragma once

#include "pe/PeImage.h"

#include <cstdint>
#include <string>
#include <vector>

namespace gamehub::wine {

enum class GuestArchitecture : std::uint8_t { X86, X64 };
enum class GuestProcessState : std::uint8_t {
    Prepared, Starting, Running, StopRequested, Exited, Failed
};
enum class GuestProcessStatus : std::uint8_t {
    Success, InvalidArgument, UnsupportedMachine, NotFound,
    InvalidState, ProcessBackendUnavailable, IdentifierExhausted
};

struct GuestProcessInfo {
    std::uint64_t id{};
    GuestArchitecture architecture{GuestArchitecture::X86};
    GuestProcessState state{GuestProcessState::Prepared};
    std::string image_name;
    std::uint32_t entry_point_rva{};
    std::uint32_t image_size{};
    int exit_code{};
};

class WineGuestProcessManager final {
public:
    [[nodiscard]] GuestProcessStatus Prepare(
        const pe::ImageInfo& image, std::string image_name, std::uint64_t& process_id);
    [[nodiscard]] GuestProcessStatus Start(std::uint64_t process_id) noexcept;
    [[nodiscard]] GuestProcessStatus RequestStop(std::uint64_t process_id) noexcept;
    [[nodiscard]] GuestProcessStatus MarkExited(std::uint64_t process_id, int exit_code) noexcept;
    [[nodiscard]] GuestProcessStatus MarkFailed(std::uint64_t process_id) noexcept;
    [[nodiscard]] GuestProcessStatus Query(std::uint64_t process_id, GuestProcessInfo& info) const;
    [[nodiscard]] std::vector<GuestProcessInfo> List() const;
    void Clear() noexcept;

private:
    [[nodiscard]] GuestProcessInfo* Find(std::uint64_t process_id) noexcept;
    [[nodiscard]] const GuestProcessInfo* Find(std::uint64_t process_id) const noexcept;
    std::vector<GuestProcessInfo> processes_;
    std::uint64_t next_id_{1};
};

[[nodiscard]] const char* GetGuestArchitectureName(GuestArchitecture architecture) noexcept;
[[nodiscard]] const char* GetGuestProcessStateName(GuestProcessState state) noexcept;
[[nodiscard]] const char* GetGuestProcessStatusName(GuestProcessStatus status) noexcept;

} // namespace gamehub::wine
