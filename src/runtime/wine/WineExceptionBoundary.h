#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace gamehub::wine {

enum class WineExceptionKind : std::uint8_t {
    None,
    CppStandard,
    CppUnknown,
    Win32Error,
    HResult,
    CallbackMissing
};

struct WineExceptionInfo {
    WineExceptionKind kind{WineExceptionKind::None};
    std::uint32_t native_code{0};
    std::string message;
};

enum class WineExceptionStatus : std::uint8_t {
    Success,
    ExceptionCaught,
    InvalidCallback
};

// A narrow C++ exception boundary for host callbacks. This intentionally
// does not catch access violations, install process-wide handlers, or emulate
// POSIX signals. Those behaviors require a separately validated platform port.
class WineExceptionBoundary final {
public:
    using Callback = std::function<void()>;

    [[nodiscard]] static WineExceptionStatus Run(
        const Callback& callback,
        WineExceptionInfo& exception) noexcept;

    [[nodiscard]] static WineExceptionInfo FromWin32Error(
        std::uint32_t error_code);
    [[nodiscard]] static WineExceptionInfo FromHResult(
        std::int32_t hresult);
};

[[nodiscard]] const char* GetWineExceptionKindName(
    WineExceptionKind kind) noexcept;
[[nodiscard]] const char* GetWineExceptionStatusName(
    WineExceptionStatus status) noexcept;

} // namespace gamehub::wine
