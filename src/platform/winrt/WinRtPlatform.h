#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

namespace gamehub::platform::winrt {

enum class WinRtStatus {
    Success,
    AlreadyInitialized,
    NotInitialized,
    BackendUnavailable,
    InitializationFailed,
    InvalidArgument,
    WrongThread,
    DispatcherUnavailable,
    DispatchFailed,
    AsyncFailed,
    Cancelled,
    InvalidOperation
};

struct WinRtResult {
    WinRtStatus status{WinRtStatus::BackendUnavailable};
    std::wstring value;
    std::wstring message;

    [[nodiscard]] bool Succeeded() const noexcept {
        return status == WinRtStatus::Success;
    }
};

using AsyncOperationId = std::uint64_t;
using AsyncWork = std::function<WinRtResult(const std::function<bool()>& is_cancelled)>;
using AsyncCompletion = std::function<void(WinRtResult)>;

// Apartment and dispatcher operations must respect their owning thread.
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

    // Starts work on the WinRT thread pool. The work function must periodically
    // call is_cancelled() and return WinRtStatus::Cancelled when appropriate.
    // Completion is called on a worker/completion thread, not the UI thread.
    [[nodiscard]] AsyncOperationId StartAsync(AsyncWork work, AsyncCompletion completion) noexcept;
    [[nodiscard]] WinRtResult CancelAsync(AsyncOperationId operation_id) noexcept;

    [[nodiscard]] WinRtResult NormalizeUri(std::wstring_view uri) const noexcept;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    bool initialized_{false};
    std::thread::id owner_thread_{};
};

} // namespace gamehub::platform::winrt
