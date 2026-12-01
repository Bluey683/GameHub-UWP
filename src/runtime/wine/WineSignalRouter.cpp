#include "runtime/wine/WineSignalRouter.h"

#include "runtime/wine/WineExceptionBoundary.h"

#include <utility>

namespace gamehub::wine {

bool WineSignalRouter::IsValid(WineSignal signal) noexcept {
    return static_cast<std::size_t>(signal) <
        static_cast<std::size_t>(WineSignal::Count);
}

WineSignalStatus WineSignalRouter::SetHandler(WineSignal signal,
                                               Handler handler) noexcept {
    if (!IsValid(signal)) return WineSignalStatus::InvalidSignal;
    if (!handler) return WineSignalStatus::InvalidHandler;
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        handlers_[static_cast<std::size_t>(signal)] = std::move(handler);
        return WineSignalStatus::Success;
    } catch (...) {
        return WineSignalStatus::InvalidHandler;
    }
}

WineSignalStatus WineSignalRouter::Queue(WineSignal signal) noexcept {
    if (!IsValid(signal)) return WineSignalStatus::InvalidSignal;
    std::lock_guard<std::mutex> lock(mutex_);
    if (count_ == QueueCapacity) return WineSignalStatus::QueueFull;
    const std::size_t tail = (head_ + count_) % QueueCapacity;
    queue_[tail].signal = signal;
    ++count_;
    return WineSignalStatus::Success;
}

WineSignalStatus WineSignalRouter::DispatchPending(
    std::size_t& dispatched) noexcept {
    dispatched = 0;
    for (;;) {
        WineSignal signal{};
        Handler handler;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (count_ == 0) {
                return dispatched == 0
                    ? WineSignalStatus::NoPendingSignals
                    : WineSignalStatus::Success;
            }
            signal = queue_[head_].signal;
            try {
                handler = handlers_[static_cast<std::size_t>(signal)];
            } catch (...) {
                return WineSignalStatus::InvalidHandler;
            }
            head_ = (head_ + 1) % QueueCapacity;
            --count_;
        }
        if (handler) {
            try {
                WineExceptionInfo exception;
                const WineExceptionBoundary::Callback callback =
                    [&handler, signal] { handler(signal); };
                const auto result =
                    WineExceptionBoundary::Run(callback, exception);
                (void)result; // Handler failures are contained at this boundary.
            } catch (...) {
                // Allocation or unexpected host failures must not escape this noexcept API.
            }
        }
        ++dispatched;
    }
}

void WineSignalRouter::ClearPending() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    head_ = 0;
    count_ = 0;
}

const char* GetWineSignalStatusName(WineSignalStatus status) noexcept {
    switch (status) {
    case WineSignalStatus::Success: return "Success";
    case WineSignalStatus::InvalidSignal: return "InvalidSignal";
    case WineSignalStatus::InvalidHandler: return "InvalidHandler";
    case WineSignalStatus::QueueFull: return "QueueFull";
    case WineSignalStatus::NoPendingSignals: return "NoPendingSignals";
    }
    return "Unknown";
}

} // namespace gamehub::wine
