#pragma once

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
    DispatchFailed
};

struct WinRtResult {
    WinRtStatus status{WinRtStatus::BackendUnavailable};
    std::wstring value;
    std::wstring message;

    [[nodiscard]] bool Succeeded() const noexcept {
        return status == WinRtStatus::Success;
    }
};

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

    // Captures the current CoreWindow dispatcher. Call from the UI/CoreWindow thread.
    [[nodiscard]] WinRtResult CaptureCurrentThreadDispatcher() noexcept;

    // Schedules work on the captured UI dispatcher; it never blocks waiting for it.
    [[nodiscard]] WinRtResult DispatchToUi(std::function<void()> callback) const noexcept;

    // Creates a Windows.Foundation.Uri and returns its canonical AbsoluteUri.
    [[nodiscard]] WinRtResult NormalizeUri(std::wstring_view uri) const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool initialized_{false};
    std::thread::id owner_thread_{};
};

} // namespace gamehub::platform::winrt
