#include "runtime/wine/WineExceptionBoundary.h"

#include <exception>
#include <utility>

namespace gamehub::wine {

WineExceptionStatus WineExceptionBoundary::Run(
    const Callback& callback, WineExceptionInfo& exception) noexcept {
    exception = {};
    if (!callback) {
        exception.kind = WineExceptionKind::CallbackMissing;
        exception.message = "Callback is empty";
        return WineExceptionStatus::InvalidCallback;
    }

    try {
        callback();
        return WineExceptionStatus::Success;
    } catch (const std::exception& error) {
        exception.kind = WineExceptionKind::CppStandard;
        try {
            exception.message = error.what();
        } catch (...) {
            exception.message = "C++ exception (message unavailable)";
        }
        return WineExceptionStatus::ExceptionCaught;
    } catch (...) {
        exception.kind = WineExceptionKind::CppUnknown;
        exception.message = "Unknown C++ exception";
        return WineExceptionStatus::ExceptionCaught;
    }
}

WineExceptionInfo WineExceptionBoundary::FromWin32Error(
    std::uint32_t error_code) {
    WineExceptionInfo info;
    info.kind = WineExceptionKind::Win32Error;
    info.native_code = error_code;
    info.message = "Win32 error";
    return info;
}

WineExceptionInfo WineExceptionBoundary::FromHResult(std::int32_t hresult) {
    WineExceptionInfo info;
    info.kind = WineExceptionKind::HResult;
    info.native_code = static_cast<std::uint32_t>(hresult);
    info.message = "HRESULT failure";
    return info;
}

const char* GetWineExceptionKindName(WineExceptionKind kind) noexcept {
    switch (kind) {
    case WineExceptionKind::None: return "None";
    case WineExceptionKind::CppStandard: return "CppStandard";
    case WineExceptionKind::CppUnknown: return "CppUnknown";
    case WineExceptionKind::Win32Error: return "Win32Error";
    case WineExceptionKind::HResult: return "HResult";
    case WineExceptionKind::CallbackMissing: return "CallbackMissing";
    }
    return "Unknown";
}

const char* GetWineExceptionStatusName(WineExceptionStatus status) noexcept {
    switch (status) {
    case WineExceptionStatus::Success: return "Success";
    case WineExceptionStatus::ExceptionCaught: return "ExceptionCaught";
    case WineExceptionStatus::InvalidCallback: return "InvalidCallback";
    }
    return "Unknown";
}

} // namespace gamehub::wine
