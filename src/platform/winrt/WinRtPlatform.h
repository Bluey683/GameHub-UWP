#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

namespace gamehub::platform::winrt {

enum class WinRtStatus {
    Success, AlreadyInitialized, NotInitialized, BackendUnavailable,
    InitializationFailed, InvalidArgument, WrongThread,
    DispatcherUnavailable, DispatchFailed, AsyncFailed, Cancelled,
    InvalidOperation
};

struct WinRtResult {
    WinRtStatus status{WinRtStatus::BackendUnavailable};
    std::wstring value;
    std::wstring message;
    [[nodiscard]] bool Succeeded() const noexcept { return status == WinRtStatus::Success; }
};

struct WinRtPackageInfo {
    std::wstring family_name;
    std::wstring full_name;
    std::wstring display_name;
    std::wstring publisher_id;
};

struct WinRtApplicationDataPaths {
    std::wstring local_folder;
    std::wstring roaming_folder;
    std::wstring temporary_folder;
};

using AsyncOperationId = std::uint64_t;
using AsyncWork = std::function<WinRtResult(const std::function<bool()>& is_cancelled)>;
using AsyncCompletion = std::function<void(WinRtResult)>;

enum class CoreWindowEventType {
    KeyDown, KeyUp, PointerPressed, PointerReleased, PointerMoved,
    SizeChanged, Closed
};

struct CoreWindowEvent {
    CoreWindowEventType type{CoreWindowEventType::Closed};
    std::uint32_t virtual_key{0};
    std::uint32_t pointer_id{0};
    float x{0.0F};
    float y{0.0F};
    float width{0.0F};
    float height{0.0F};
    bool is_left_button_pressed{false};
};

using CoreWindowEventHandler = std::function<void(const CoreWindowEvent&)>;

class WinRtPlatform final {
public:
    WinRtPlatform() = default;
    ~WinRtPlatform();
    WinRtPlatform(const WinRtPlatform&) = delete;
    WinRtPlatform& operator=(const WinRtPlatform&) = delete;

    [[nodiscard]] WinRtResult Initialize() noexcept;
    [[nodiscard]] WinRtResult Shutdown() noexcept;
    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] WinRtResult CaptureCurrentThreadDispatcher() noexcept;
    [[nodiscard]] WinRtResult DispatchToUi(std::function<void()> callback) const noexcept;
    [[nodiscard]] AsyncOperationId StartAsync(AsyncWork work, AsyncCompletion completion) noexcept;
    [[nodiscard]] WinRtResult CancelAsync(AsyncOperationId operation_id) noexcept;
    [[nodiscard]] WinRtResult NormalizeUri(std::wstring_view uri) const noexcept;
    // Read-only package identity and sandboxed ApplicationData locations.
    [[nodiscard]] WinRtResult GetPackageInfo(WinRtPackageInfo& output) const noexcept;
    [[nodiscard]] WinRtResult GetApplicationDataPaths(WinRtApplicationDataPaths& output) const noexcept;

    [[nodiscard]] AsyncOperationId ReadLocalFileAsync(
        std::wstring file_name, AsyncCompletion completion) noexcept;
    [[nodiscard]] AsyncOperationId WriteLocalFileAsync(
        std::wstring file_name, std::wstring contents, AsyncCompletion completion) noexcept;
    [[nodiscard]] AsyncOperationId CreateLocalFolderAsync(
        std::wstring folder_name, AsyncCompletion completion) noexcept;

    // CoreWindow lifecycle and input events. Call on the UI/owner thread.
    [[nodiscard]] WinRtResult StartCoreWindowEvents(CoreWindowEventHandler handler) noexcept;
    [[nodiscard]] WinRtResult StopCoreWindowEvents() noexcept;
    [[nodiscard]] WinRtResult ActivateCoreWindow() noexcept;
    [[nodiscard]] bool HasCoreWindow() const noexcept;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    bool initialized_{false};
    std::thread::id owner_thread_{};
};

} // namespace gamehub::platform::winrt
