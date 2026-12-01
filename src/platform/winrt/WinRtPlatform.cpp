#include "platform/winrt/WinRtPlatform.h"

#if defined(GAMEHUB_HAS_CPPWINRT)
#include <winrt/Windows.Foundation.h>
#include <winrt/base.h>
#endif

namespace gamehub::platform::winrt {

WinRtPlatform::~WinRtPlatform() {
    // Do not silently uninitialize on a different thread. The owner should call
    // Shutdown() explicitly on the thread that called Initialize().
}

WinRtResult WinRtPlatform::Initialize() noexcept {
    if (initialized_) {
        return {WinRtStatus::AlreadyInitialized, {}, L"WinRT is already initialized."};
    }

#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        initialized_ = true;
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& error) {
        return {WinRtStatus::InitializationFailed, {}, error.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InitializationFailed, {}, L"Unknown WinRT initialization error."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT headers are unavailable in this build."};
#endif
}

WinRtResult WinRtPlatform::Shutdown() noexcept {
    if (!initialized_) {
        return {WinRtStatus::NotInitialized, {}, L"WinRT is not initialized."};
    }

#if defined(GAMEHUB_HAS_CPPWINRT)
    winrt::uninit_apartment();
    initialized_ = false;
    return {WinRtStatus::Success, {}, {}};
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT backend is unavailable."};
#endif
}

bool WinRtPlatform::IsInitialized() const noexcept {
    return initialized_;
}

WinRtResult WinRtPlatform::NormalizeUri(std::wstring_view uri) const noexcept {
    if (!initialized_) {
        return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT before using Foundation APIs."};
    }
    if (uri.empty()) {
        return {WinRtStatus::InvalidArgument, {}, L"URI cannot be empty."};
    }

#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        const winrt::Windows::Foundation::Uri parsed{winrt::hstring{uri}};
        const auto absolute = parsed.AbsoluteUri();
        return {WinRtStatus::Success, std::wstring{absolute.c_str(), absolute.size()}, {}};
    } catch (const winrt::hresult_error& error) {
        return {WinRtStatus::InvalidArgument, {}, error.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InvalidArgument, {}, L"Unable to parse URI."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT backend is unavailable."};
#endif
}

} // namespace gamehub::platform::winrt
