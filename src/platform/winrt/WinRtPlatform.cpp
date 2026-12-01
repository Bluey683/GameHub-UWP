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
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/base.h>
#endif

namespace gamehub::platform::winrt {

namespace {
bool IsSafeLeafName(std::wstring_view name) noexcept {
    if (name.empty() || name == L"." || name == L"..") return false;
    for (const wchar_t ch : name) {
        if (ch == L'/' || ch == L'\\' || ch == L':' || ch < 0x20) return false;
    }
    return true;
}
}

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
    winrt::Windows::UI::Core::CoreWindow window{nullptr};
    winrt::Windows::UI::Core::CoreDispatcher dispatcher{nullptr};
    CoreWindowEventHandler window_handler;
    winrt::event_token key_down_token{};
    winrt::event_token key_up_token{};
    winrt::event_token pointer_pressed_token{};
    winrt::event_token pointer_released_token{};
    winrt::event_token pointer_moved_token{};
    winrt::event_token size_changed_token{};
    winrt::event_token closed_token{};
    bool events_attached{false};
    std::mutex operations_mutex;
    std::unordered_map<AsyncOperationId, std::shared_ptr<AsyncState>> operations;
    std::atomic<AsyncOperationId> next_operation_id{1};
#endif
};

WinRtPlatform::~WinRtPlatform() = default;

WinRtResult WinRtPlatform::Initialize() noexcept {
    if (initialized_) return {WinRtStatus::AlreadyInitialized, {}, L"WinRT is already initialized."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        owner_thread_ = std::this_thread::get_id();
        impl_ = std::make_shared<Impl>();
        initialized_ = true;
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::InitializationFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InitializationFailed, {}, L"Unknown WinRT initialization error."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT headers are unavailable."};
#endif
}

WinRtResult WinRtPlatform::Shutdown() noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"WinRT is not initialized."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Shutdown must run on the initializing thread."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (impl_) {
            (void)StopCoreWindowEvents();
            std::lock_guard lock{impl_->operations_mutex};
            for (auto& [id, op] : impl_->operations) {
                (void)id;
                op->cancel_requested.store(true);
                if (op->action) op->action.Cancel();
            }
            impl_->dispatcher = nullptr;
            impl_->window = nullptr;
        }
        impl_.reset();
        winrt::uninit_apartment();
        initialized_ = false;
        owner_thread_ = {};
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::InitializationFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InitializationFailed, {}, L"Unknown WinRT shutdown error."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"C++/WinRT backend is unavailable."};
#endif
}

bool WinRtPlatform::IsInitialized() const noexcept { return initialized_; }

WinRtResult WinRtPlatform::CaptureCurrentThreadDispatcher() noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Capture dispatcher on the CoreWindow thread."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        const auto window = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
        if (!window) return {WinRtStatus::DispatcherUnavailable, {}, L"No CoreWindow on this thread."};
        impl_->window = window;
        impl_->dispatcher = window.Dispatcher();
        if (!impl_->dispatcher) return {WinRtStatus::DispatcherUnavailable, {}, L"CoreDispatcher unavailable."};
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::DispatcherUnavailable, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::DispatcherUnavailable, {}, L"Unable to capture CoreDispatcher."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"CoreDispatcher backend unavailable."};
#endif
}

WinRtResult WinRtPlatform::DispatchToUi(std::function<void()> callback) const noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (!callback) return {WinRtStatus::InvalidArgument, {}, L"Callback cannot be empty."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (!impl_ || !impl_->dispatcher)
            return {WinRtStatus::DispatcherUnavailable, {}, L"Capture dispatcher first."};
        impl_->dispatcher.RunAsync(winrt::Windows::UI::Core::CoreDispatcherPriority::Normal,
            winrt::Windows::UI::Core::DispatchedHandler{[work = std::move(callback)]() mutable {
                try { work(); } catch (...) {}
            }});
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::DispatchFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::DispatchFailed, {}, L"Unable to schedule UI callback."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"CoreDispatcher backend unavailable."};
#endif
}

AsyncOperationId WinRtPlatform::StartAsync(AsyncWork work, AsyncCompletion completion) noexcept {
    if (!initialized_ || !impl_ || !work || !completion) return 0;
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        auto state = std::make_shared<Impl::AsyncState>();
        state->id = impl_->next_operation_id.fetch_add(1);
        if (state->id == 0) state->id = impl_->next_operation_id.fetch_add(1);
        state->work = std::move(work);
        state->completion = std::move(completion);
        const std::weak_ptr<Impl> weak_impl{impl_};
        const auto id = state->id;
        state->action = winrt::Windows::System::Threading::ThreadPool::RunAsync(
            winrt::Windows::System::Threading::WorkItemHandler{[state](auto const&) {
                const auto cancelled = [state]() noexcept { return state->cancel_requested.load(); };
                try {
                    state->result = cancelled()
                        ? WinRtResult{WinRtStatus::Cancelled, {}, L"Cancelled before execution."}
                        : state->work(cancelled);
                    if (cancelled() && state->result.status == WinRtStatus::Success)
                        state->result = {WinRtStatus::Cancelled, {}, L"Operation cancelled."};
                } catch (const winrt::hresult_error& e) {
                    state->result = {WinRtStatus::AsyncFailed, {}, e.message().c_str()};
                } catch (const std::exception& e) {
                    std::wstring message;
                    for (const unsigned char ch : std::string{e.what()}) message.push_back(static_cast<wchar_t>(ch));
                    state->result = {WinRtStatus::AsyncFailed, {}, std::move(message)};
                } catch (...) {
                    state->result = {WinRtStatus::AsyncFailed, {}, L"Unknown asynchronous exception."};
                }
            }});
        {
            std::lock_guard lock{impl_->operations_mutex};
            impl_->operations.emplace(id, state);
        }
        state->action.Completed([state, weak_impl, id](auto const& action, auto status) noexcept {
            auto result = state->result;
            if (status == winrt::Windows::Foundation::AsyncStatus::Canceled || state->cancel_requested.load())
                result = {WinRtStatus::Cancelled, {}, L"Operation cancelled."};
            else if (status == winrt::Windows::Foundation::AsyncStatus::Error) {
                try {
                    const winrt::hresult_error e{action.ErrorCode()};
                    result = {WinRtStatus::AsyncFailed, {}, e.message().c_str()};
                } catch (...) {
                    result = {WinRtStatus::AsyncFailed, {}, L"WinRT asynchronous operation failed."};
                }
            }
            if (const auto owner = weak_impl.lock()) {
                std::lock_guard lock{owner->operations_mutex};
                owner->operations.erase(id);
            }
            try { state->completion(std::move(result)); } catch (...) {}
        });
        return id;
    } catch (...) { return 0; }
#else
    return 0;
#endif
}

WinRtResult WinRtPlatform::CancelAsync(AsyncOperationId id) noexcept {
    if (!initialized_ || !impl_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (id == 0) return {WinRtStatus::InvalidArgument, {}, L"Operation ID cannot be zero."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        std::shared_ptr<Impl::AsyncState> state;
        {
            std::lock_guard lock{impl_->operations_mutex};
            const auto it = impl_->operations.find(id);
            if (it == impl_->operations.end())
                return {WinRtStatus::InvalidOperation, {}, L"Operation not found or already completed."};
            state = it->second;
        }
        state->cancel_requested.store(true);
        if (state->action) state->action.Cancel();
        return {WinRtStatus::Success, {}, L"Cancellation requested."};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::AsyncFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::AsyncFailed, {}, L"Unable to request cancellation."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"Async backend unavailable."};
#endif
}

WinRtResult WinRtPlatform::NormalizeUri(std::wstring_view uri) const noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Use Foundation objects on the initializing thread."};
    if (uri.empty()) return {WinRtStatus::InvalidArgument, {}, L"URI cannot be empty."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        const winrt::Windows::Foundation::Uri parsed{winrt::hstring{uri}};
        const auto absolute = parsed.AbsoluteUri();
        return {WinRtStatus::Success, std::wstring{absolute.c_str(), absolute.size()}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::InvalidArgument, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InvalidArgument, {}, L"Unable to parse URI."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"Foundation backend unavailable."};
#endif
}

WinRtResult WinRtPlatform::GetPackageInfo(WinRtPackageInfo& output) const noexcept {
    output = {};
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Read package identity on the initializing thread."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        const auto package = winrt::Windows::ApplicationModel::Package::Current();
        const auto id = package.Id();
        const auto family = id.FamilyName();
        const auto full = id.FullName();
        const auto publisher = id.PublisherId();
        const auto display = package.DisplayName();
        output.family_name.assign(family.c_str(), family.size());
        output.full_name.assign(full.c_str(), full.size());
        output.publisher_id.assign(publisher.c_str(), publisher.size());
        output.display_name.assign(display.c_str(), display.size());
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::InitializationFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InitializationFailed, {}, L"Unable to read UWP package identity."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"Package identity backend unavailable."};
#endif
}

WinRtResult WinRtPlatform::GetApplicationDataPaths(WinRtApplicationDataPaths& output) const noexcept {
    output = {};
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Read ApplicationData paths on the initializing thread."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        const auto data = winrt::Windows::Storage::ApplicationData::Current();
        const auto local = data.LocalFolder().Path();
        const auto roaming = data.RoamingFolder().Path();
        const auto temporary = data.TemporaryFolder().Path();
        output.local_folder.assign(local.c_str(), local.size());
        output.roaming_folder.assign(roaming.c_str(), roaming.size());
        output.temporary_folder.assign(temporary.c_str(), temporary.size());
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::InitializationFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::InitializationFailed, {}, L"Unable to read UWP ApplicationData paths."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"ApplicationData backend unavailable."};
#endif
}

AsyncOperationId WinRtPlatform::ReadLocalFileAsync(std::wstring file_name, AsyncCompletion completion) noexcept {
    if (!IsSafeLeafName(file_name) || !completion) return 0;
    return StartAsync([name = std::move(file_name)](const auto& cancelled) {
#if defined(GAMEHUB_HAS_CPPWINRT)
        if (cancelled()) return WinRtResult{WinRtStatus::Cancelled, {}, L"Read cancelled."};
        const auto folder = winrt::Windows::Storage::ApplicationData::Current().LocalFolder();
        const auto file = folder.GetFileAsync(winrt::hstring{name}).get();
        if (cancelled()) return WinRtResult{WinRtStatus::Cancelled, {}, L"Read cancelled."};
        const auto contents = winrt::Windows::Storage::FileIO::ReadTextAsync(file).get();
        return WinRtResult{WinRtStatus::Success, std::wstring{contents.c_str(), contents.size()}, {}};
#else
        (void)cancelled;
        return WinRtResult{WinRtStatus::BackendUnavailable, {}, L"Storage backend unavailable."};
#endif
    }, std::move(completion));
}

AsyncOperationId WinRtPlatform::WriteLocalFileAsync(std::wstring file_name, std::wstring contents,
                                                     AsyncCompletion completion) noexcept {
    if (!IsSafeLeafName(file_name) || !completion) return 0;
    return StartAsync([name = std::move(file_name), data = std::move(contents)](const auto& cancelled) {
#if defined(GAMEHUB_HAS_CPPWINRT)
        if (cancelled()) return WinRtResult{WinRtStatus::Cancelled, {}, L"Write cancelled."};
        const auto folder = winrt::Windows::Storage::ApplicationData::Current().LocalFolder();
        const auto file = folder.CreateFileAsync(winrt::hstring{name},
            winrt::Windows::Storage::CreationCollisionOption::ReplaceExisting).get();
        if (cancelled()) return WinRtResult{WinRtStatus::Cancelled, {}, L"Write cancelled."};
        winrt::Windows::Storage::FileIO::WriteTextAsync(file, winrt::hstring{data}).get();
        return WinRtResult{WinRtStatus::Success, name, {}};
#else
        (void)cancelled; (void)data;
        return WinRtResult{WinRtStatus::BackendUnavailable, {}, L"Storage backend unavailable."};
#endif
    }, std::move(completion));
}

AsyncOperationId WinRtPlatform::CreateLocalFolderAsync(std::wstring folder_name,
                                                        AsyncCompletion completion) noexcept {
    if (!IsSafeLeafName(folder_name) || !completion) return 0;
    return StartAsync([name = std::move(folder_name)](const auto& cancelled) {
#if defined(GAMEHUB_HAS_CPPWINRT)
        if (cancelled()) return WinRtResult{WinRtStatus::Cancelled, {}, L"Folder creation cancelled."};
        const auto root = winrt::Windows::Storage::ApplicationData::Current().LocalFolder();
        const auto folder = root.CreateFolderAsync(winrt::hstring{name},
            winrt::Windows::Storage::CreationCollisionOption::OpenIfExists).get();
        return WinRtResult{WinRtStatus::Success, std::wstring{folder.Name().c_str()}, {}};
#else
        (void)cancelled;
        return WinRtResult{WinRtStatus::BackendUnavailable, {}, L"Storage backend unavailable."};
#endif
    }, std::move(completion));
}

WinRtResult WinRtPlatform::StartCoreWindowEvents(CoreWindowEventHandler handler) noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"Initialize WinRT first."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Attach CoreWindow events on the UI thread."};
    if (!handler) return {WinRtStatus::InvalidArgument, {}, L"Event handler cannot be empty."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (!impl_->window) {
            const auto captured = CaptureCurrentThreadDispatcher();
            if (!captured.Succeeded()) return captured;
        }
        if (impl_->events_attached)
            return {WinRtStatus::InvalidOperation, {}, L"CoreWindow events are already attached."};
        impl_->window_handler = std::move(handler);
        const auto weak_impl = std::weak_ptr<Impl>{impl_};
        impl_->key_down_token = impl_->window.KeyDown([weak_impl](auto const&, auto const& args) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                CoreWindowEvent e; e.type = CoreWindowEventType::KeyDown;
                e.virtual_key = static_cast<std::uint32_t>(args.VirtualKey());
                p->window_handler(e);
            }
        });
        impl_->key_up_token = impl_->window.KeyUp([weak_impl](auto const&, auto const& args) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                CoreWindowEvent e; e.type = CoreWindowEventType::KeyUp;
                e.virtual_key = static_cast<std::uint32_t>(args.VirtualKey());
                p->window_handler(e);
            }
        });
        impl_->pointer_pressed_token = impl_->window.PointerPressed([weak_impl](auto const&, auto const& args) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                const auto point = args.CurrentPoint();
                const auto pos = point.Position();
                CoreWindowEvent e; e.type = CoreWindowEventType::PointerPressed;
                e.pointer_id = point.PointerId(); e.x = pos.X; e.y = pos.Y;
                e.is_left_button_pressed = point.Properties().IsLeftButtonPressed();
                p->window_handler(e);
            }
        });
        impl_->pointer_released_token = impl_->window.PointerReleased([weak_impl](auto const&, auto const& args) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                const auto point = args.CurrentPoint();
                const auto pos = point.Position();
                CoreWindowEvent e; e.type = CoreWindowEventType::PointerReleased;
                e.pointer_id = point.PointerId(); e.x = pos.X; e.y = pos.Y;
                e.is_left_button_pressed = point.Properties().IsLeftButtonPressed();
                p->window_handler(e);
            }
        });
        impl_->pointer_moved_token = impl_->window.PointerMoved([weak_impl](auto const&, auto const& args) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                const auto point = args.CurrentPoint();
                const auto pos = point.Position();
                CoreWindowEvent e; e.type = CoreWindowEventType::PointerMoved;
                e.pointer_id = point.PointerId(); e.x = pos.X; e.y = pos.Y;
                e.is_left_button_pressed = point.Properties().IsLeftButtonPressed();
                p->window_handler(e);
            }
        });
        impl_->size_changed_token = impl_->window.SizeChanged([weak_impl](auto const&, auto const& args) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                const auto size = args.Size();
                CoreWindowEvent e; e.type = CoreWindowEventType::SizeChanged;
                e.width = size.Width; e.height = size.Height;
                p->window_handler(e);
            }
        });
        impl_->closed_token = impl_->window.Closed([weak_impl](auto const&, auto const&) {
            if (const auto p = weak_impl.lock(); p && p->window_handler) {
                CoreWindowEvent e; e.type = CoreWindowEventType::Closed;
                p->window_handler(e);
            }
        });
        impl_->events_attached = true;
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        (void)StopCoreWindowEvents();
        return {WinRtStatus::DispatchFailed, {}, e.message().c_str()};
    } catch (...) {
        (void)StopCoreWindowEvents();
        return {WinRtStatus::DispatchFailed, {}, L"Unable to attach CoreWindow events."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"CoreWindow event backend unavailable."};
#endif
}

WinRtResult WinRtPlatform::StopCoreWindowEvents() noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"WinRT is not initialized."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Detach CoreWindow events on the UI thread."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (!impl_ || !impl_->window || !impl_->events_attached) {
            if (impl_) impl_->window_handler = {};
            return {WinRtStatus::Success, {}, {}};
        }
        impl_->window.KeyDown(impl_->key_down_token);
        impl_->window.KeyUp(impl_->key_up_token);
        impl_->window.PointerPressed(impl_->pointer_pressed_token);
        impl_->window.PointerReleased(impl_->pointer_released_token);
        impl_->window.PointerMoved(impl_->pointer_moved_token);
        impl_->window.SizeChanged(impl_->size_changed_token);
        impl_->window.Closed(impl_->closed_token);
        impl_->events_attached = false;
        impl_->window_handler = {};
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::DispatchFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::DispatchFailed, {}, L"Unable to detach CoreWindow events."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"CoreWindow event backend unavailable."};
#endif
}

WinRtResult WinRtPlatform::ActivateCoreWindow() noexcept {
    if (!initialized_) return {WinRtStatus::NotInitialized, {}, L"WinRT is not initialized."};
    if (std::this_thread::get_id() != owner_thread_)
        return {WinRtStatus::WrongThread, {}, L"Activate CoreWindow on the UI thread."};
#if defined(GAMEHUB_HAS_CPPWINRT)
    try {
        if (!impl_->window) {
            const auto captured = CaptureCurrentThreadDispatcher();
            if (!captured.Succeeded()) return captured;
        }
        impl_->window.Activate();
        return {WinRtStatus::Success, {}, {}};
    } catch (const winrt::hresult_error& e) {
        return {WinRtStatus::DispatchFailed, {}, e.message().c_str()};
    } catch (...) {
        return {WinRtStatus::DispatchFailed, {}, L"Unable to activate CoreWindow."};
    }
#else
    return {WinRtStatus::BackendUnavailable, {}, L"CoreWindow backend unavailable."};
#endif
}

bool WinRtPlatform::HasCoreWindow() const noexcept {
#if defined(GAMEHUB_HAS_CPPWINRT)
    return initialized_ && impl_ && static_cast<bool>(impl_->window);
#else
    return false;
#endif
}

} // namespace gamehub::platform::winrt
