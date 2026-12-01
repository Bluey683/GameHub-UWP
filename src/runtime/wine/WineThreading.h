#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

namespace gamehub::wine {

enum class ThreadStatus : std::uint8_t {
    Success,
    AlreadyRunning,
    NotJoinable,
    BackendUnavailable
};

// Cooperative thread wrapper. The callback must periodically inspect the
// stop flag; cancellation never forcibly terminates a guest or host thread.
class WineThread final {
public:
    using EntryPoint = std::function<void(const std::atomic_bool& stop_requested)>;

    WineThread() noexcept = default;
    ~WineThread();

    WineThread(const WineThread&) = delete;
    WineThread& operator=(const WineThread&) = delete;

    [[nodiscard]] ThreadStatus Start(EntryPoint entry) noexcept;
    void RequestStop() noexcept;
    [[nodiscard]] ThreadStatus Join() noexcept;
    [[nodiscard]] bool IsJoinable() const noexcept;
    [[nodiscard]] bool StopRequested() const noexcept;

private:
    std::atomic_bool stop_requested_{false};
    std::thread thread_;
};

class WineSynchronization final {
public:
    using Lock = std::unique_lock<std::mutex>;

    [[nodiscard]] Lock Acquire();
    void NotifyOne() noexcept;
    void NotifyAll() noexcept;

    template <typename Predicate>
    void Wait(Lock& lock, Predicate predicate) {
        condition_.wait(lock, predicate);
    }

    template <typename Rep, typename Period, typename Predicate>
    [[nodiscard]] bool WaitFor(
        Lock& lock,
        const std::chrono::duration<Rep, Period>& timeout,
        Predicate predicate) {
        return condition_.wait_for(lock, timeout, predicate);
    }

private:
    std::mutex mutex_;
    std::condition_variable condition_;
};

[[nodiscard]] const char* GetThreadStatusName(ThreadStatus status) noexcept;

} // namespace gamehub::wine
