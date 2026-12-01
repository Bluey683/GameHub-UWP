#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>

namespace gamehub::wine {

enum class WineSignal : std::uint8_t {
    Interrupt,
    Terminate,
    User1,
    User2,
    Count
};

enum class WineSignalStatus : std::uint8_t {
    Success,
    InvalidSignal,
    InvalidHandler,
    QueueFull,
    NoPendingSignals
};

// Cooperative, application-defined signal queue. Signals are dispatched only
// when the host explicitly calls DispatchPending; this is not POSIX signal
// delivery and does not intercept operating-system or hardware exceptions.
class WineSignalRouter final {
public:
    using Handler = std::function<void(WineSignal)>;

    [[nodiscard]] WineSignalStatus SetHandler(WineSignal signal,
                                              Handler handler) noexcept;
    [[nodiscard]] WineSignalStatus Queue(WineSignal signal) noexcept;
    [[nodiscard]] WineSignalStatus DispatchPending(
        std::size_t& dispatched) noexcept;
    void ClearPending() noexcept;

    static constexpr std::size_t QueueCapacity = 32;

private:
    struct Pending {
        WineSignal signal{};
    };

    [[nodiscard]] static bool IsValid(WineSignal signal) noexcept;

    std::array<Handler, static_cast<std::size_t>(WineSignal::Count)> handlers_{};
    std::array<Pending, QueueCapacity> queue_{};
    std::size_t head_{0};
    std::size_t count_{0};
    std::mutex mutex_;
};

[[nodiscard]] const char* GetWineSignalStatusName(
    WineSignalStatus status) noexcept;

} // namespace gamehub::wine
