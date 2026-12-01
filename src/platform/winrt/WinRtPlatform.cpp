#include "platform/winrt/WinRtPlatform.h"

#include <atomic>
#include <exception>
#include <mutex>
#include <unordered_map>
#include <utility>

#if defined(GAMEHUB_HAS_CPPWINRT)
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.System.Threading.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/base.h>
#endif

namespace gamehub::platform::winrt {

struct WinRtPlatform::Impl {
#if defined(GAMEHUB_HAS_CPPWINRT)
    struct AsyncState {
        AsyncOperationId id{0};
        winrt::Windows::Foundation::IAsyncAction action{nullptr};
        std::atomic_bool cancel_requested{false};
        AsyncWork work;
        AsyncCompletion completion;
        WinRtResult result{WinRtStatus::AsyncFailed, {}, L"Async operation did not complete."};
    };

    winrt::Windows::UI::Core::CoreDispatcher dispatcher{nullptr};
    std::mutex operations_mutex;
    std::unordered_map<AsyncOperationId, std::shared_ptr<AsyncState>> operations;
    std::atomic<AsyncOperationId> next_operation_id{1};
#endif
};

WinRtPlatform::~WinRtPlatform() {
    // The owner must call Shutdown() on the initializing thread.
}

WinRtResult WinRtPlatform::Initialize() noexcept {
    if (initialized_) {
        return {WinRtStatus::AlreadyInitialized, {}, L"WinRT is already initialized."};
    }
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        owner_thread_ = std::this_thread::get_id();
        impl_ = std::make_shared<Impl>();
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
            std::lock_guard lock{impl_->operations_mutex};
            for (auto& [id, operation] : impl_->operations) {
                (void)id;
                operation->cancel_requested.store(true);
                if (operation->action) {
                    operation->action.Cancel();
                }
            }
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
                try { work(); } catch (...) { /* Report through the application's logger. */ }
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

AsyncOperationId WinRtPlatform::StartAsync(AsyncWork work, AsyncCompletion completion) noexcept {
    if (!initialized_ || !impl_ || !work || !completion) {
        return 0;
    }
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        auto state = std::make_shared<Impl::AsyncState>();
        state->id = impl_->next_operation_id.fetch_add(1);
        if (state->id == 0) {
            state->id = impl_->next_operation_id.fetch_add(1);
        }
        state->work = std::move(work);
        state->completion = std::move(completion);

        const std::weak_ptr<Impl> weak_impl{impl_};
        const auto id = state->id;
        state->action = winrt::Windows::System::Threading::ThreadPool::RunAsync(
            winrt::Windows::System::Threading::WorkItemHandler{
                [state](winrt::Windows::Foundation::IAsyncAction const&) {
                    const auto cancelled = [state]() noexcept {
                        return state->cancel_requested.load() ||
                            (state->action && state->action.Status() == winrt::Windows::Foundation::AsyncStatus::Canceled);
                    };
                    try {
                        if (cancelled()) {
                            state->result = {WinRtStatus::Cancelled, {}, L"Operation cancelled before execution."};
                        } else {
                            state->result = state->work(cancelled);
                            if (cancelled() && state->result.status == WinRtStatus::Success) {
                                state->result = {WinRtStatus::Cancelled, {}, L"Operation cancelled."};
                            }
                        }
                    } catch (const winrt::hresult_error& error) {
                        state->result = {WinRtStatus::AsyncFailed, {}, error.message().c_str()};
                    } catch (const std::exception& error) {
                        std::wstring message;
                        for (const unsigned char ch : std::string{error.what()}) message.push_back(static_cast<wchar_t>(ch));
                        state->result = {WinRtStatus::AsyncFailed, {}, std::move(message)};
                    } catch (...) {
                        state->result = {WinRtStatus::AsyncFailed, {}, L"Unknown exception in asynchronous work."};
                    }
                }});

        {
            std::lock_guard lock{impl_->operations_mutex};
            impl_->operations.emplace(id, state);
        }

        state->action.Completed(
            [state, weak_impl, id](winrt::Windows::Foundation::IAsyncAction const& action,
                                   winrt::Windows::Foundation::AsyncStatus status) noexcept {
                WinRtResult final_result = state->result;
                if (status == winrt::Windows::Foundation::AsyncStatus::Canceled ||
                    state->cancel_requested.load()) {
                    final_result = {WinRtStatus::Cancelled, {}, L"Operation was cancelled."};
                } else if (status == winrt::Windows::Foundation::AsyncStatus::Error) {
                    try {
                        const winrt::hresult_error error{action.ErrorCode()};
                        final_result = {WinRtStatus::AsyncFailed, {}, error.message().c_str()};
                    } catch (...) {
                        final_result = {WinRtStatus::AsyncFailed, {}, L"WinRT asynchronous operation failed."};
                    }
                }
                if (const auto owner = weak_impl.lock()) {
                    std::lock_guard lock{owner->operations_mutex};
                    owner->operations.erase(id);
                }
                try { state->completion(std::move(final_result)); } catch (...) { /* Never unwind through WinRT. */ }
            });
        return id;
    } catch (...) {
        return 0;
    }
#else
    return 0;
#endif
}

WinRtResult WinRtPlatform::CancelAsync(AsyncOperationId operation_id) noexcept {
    if (!initialized_ || !impl_) {
        return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT before cancelling operations."};
    }
    if (operation_id == 0) {
        return {WinRtStatus::InvalidArgument, {}, L"Operation ID cannot be zero."};
    }
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        std::shared_ptr<Impl::AsyncState> state;
        {
            std::lock_guard lock{impl_->operations_mutex};
            const auto found = impl_->operations.find(operation_id);
            if (found == impl_->operations.end()) {
                return {WinRtStatus::InvalidOperation, {}, L"Async operation was not found or has completed."};
            }
            state = found->second;
        }
        state->cancel_requested.store(true);
        if (state->action) {
            state->action.Cancel();
        }
        return {WinRtStatus::Success, {}, L"Cancellation requested; work must cooperate by polling is_cancelled()."};
    } catch (const winrt::hresult_error& error) {
        return {WinRtStatus::AsyncFailed, {}, error.message().c_str()};
    } catch (...) {
        return {WinRtStatus::AsyncFailed, {}, L"Unable to request cancellation."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT async backend is unavailable."};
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
