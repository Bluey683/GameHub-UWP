#pragma once

#include <string>
#include <string_view>

namespace gamehub::platform::winrt {

enum class WinRtStatus {
    Success,
    AlreadyInitialized,
    NotInitialized,
    BackendUnavailable,
    InitializationFailed,
    InvalidArgument
};

struct WinRtResult {
    WinRtStatus status{WinRtStatus::BackendUnavailable};
    std::wstring value;
    std::wstring message;

    [[nodiscard]] bool Succeeded() const noexcept {
        return status == WinRtStatus::Success;
    }
};

// Apartment operations must be performed on the same thread.
class WinRtPlatform final {
public:
    WinRtPlatform() = default;
    ~WinRtPlatform();

    WinRtPlatform(const WinRtPlatform&) = delete;
    WinRtPlatform& operator=(const WinRtPlatform&) = delete;

    [[nodiscard]] WinRtResult Initialize() noexcept;
    [[nodiscard]] WinRtResult Shutdown() noexcept;
    [[nodiscard]] bool IsInitialized() const noexcept;

    // Creates a Windows.Foundation.Uri and returns its canonical AbsoluteUri.
    [[nodiscard]] WinRtResult NormalizeUri(std::wstring_view uri) const noexcept;

private:
    bool initialized_{false};
};

} // namespace gamehub::platform::winrt
