#include "platform/winrt/WinRtPlatform.h"

#include <utility>

#if defined(GAMEHUB_HAS_CPPWINRT)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/base.h>
#endif

namespace gamehub::platform::winrt {

struct WinRtPlatform::Impl {
#if defined(GAMEHUB_HAS_CPPWINRT)
    winrt::Windows::UI::Core::CoreDispatcher dispatcher{nullptr};
#endif
};

WinRtPlatform::~WinRtPlatform() {
    // The owner must call Shutdown() on the initializing thread. A destructor
    // cannot safely uninitialize an apartment when destruction may occur elsewhere.
}

WinRtResult WinRtPlatform::Initialize() noexcept {
    if (initialized_) {
        return {WinRtStatus::AlreadyInitialized, {}, L"WinRT is already initialized."};
    }

#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        owner_thread_ = std::this_thread::get_id();
        impl_ = std::make_unique<Impl>();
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
    if (std::this_thread::get_id() != owner_thread_) {
        return {WinRtStatus::WrongThread, {}, L"Shutdown must run on the thread that initialized WinRT."};
    }

#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (impl_) {
            impl_->dispatcher = nullptr;
        }
        impl_.reset();
        winrt::uninit_apartment();
        initialized_ = false;
        owner_thread_ = {};
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& error) {
        return {WinRtStatus::InitializationFailed, {}, error.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InitializationFailed, {}, L"Unknown WinRT shutdown error."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT backend is unavailable."};
#endif
}

bool WinRtPlatform::IsInitialized() const noexcept {
    return initialized_;
}

WinRtResult WinRtPlatform::CaptureCurrentThreadDispatcher() noexcept {
    if (!initialized_) {
        return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT before capturing a dispatcher."};
    }
    if (std::this_thread::get_id() != owner_thread_) {
        return {WinRtStatus::WrongThread, {}, L"Capture the CoreWindow dispatcher on the WinRT owner thread."};
    }

#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        const auto window = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
        if (!window) {
            return {WinRtStatus::DispatcherUnavailable, {}, L"No CoreWindow exists on the current thread."};
        }
        impl_->dispatcher = window.Dispatcher();
        if (!impl_->dispatcher) {
            return {WinRtStatus::DispatcherUnavailable, {}, L"The current CoreWindow has no dispatcher."};
        }
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& error) {
        return {WinRtStatus::DispatcherUnavailable, {}, error.message().c_str()};
    } catch (...) {
        return {WinRtStatus::DispatcherUnavailable, {}, L"Unable to capture CoreDispatcher."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT CoreDispatcher backend is unavailable."};
#endif
}

WinRtResult WinRtPlatform::DispatchToUi(std::function<void()> callback) const noexcept {
    if (!initialized_) {
        return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT before dispatching UI work."};
    }
    if (!callback) {
        return {WinRtStatus::InvalidArgument, {}, L"Dispatcher callback cannot be empty."};
    }
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (!impl_ || !impl_->dispatcher) {
            return {WinRtStatus::DispatcherUnavailable, {}, L"Capture a CoreWindow dispatcher before dispatching."};
        }
        impl_->dispatcher.RunAsync(
            winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
            winrt::Windows::UI::Core::DispatchedHandler{[work = std::move(callback)]() mutable {
                try {
                    work();
                } catch (...) {
                    // Exceptions must not escape the WinRT dispatcher callback.
                }
            }});
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& error) {
        return {WinRtStatus::DispatchFailed, {}, error.message().c_str()};
    } catch (...) {
        return {WinRtStatus::DispatchFailed, {}, L"Unable to schedule UI callback."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT CoreDispatcher backend is unavailable."};
#endif
}

WinRtResult WinRtPlatform::NormalizeUri(std::wstring_view uri) const noexcept {
    if (!initialized_) {
        return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT before using Foundation APIs."};
    }
    if (std::this_thread::get_id() != owner_thread_) {
        return {WinRtStatus::WrongThread, {}, L"Use the WinRT object on its initializing thread."};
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
