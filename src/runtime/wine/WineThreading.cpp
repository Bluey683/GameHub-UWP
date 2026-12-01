#include "runtime/wine/WineThreading.h"

#include <utility>

namespace gamehub::wine {

WineThread::~WineThread() {
    RequestStop();
    if (thread_.joinable()) {
        thread_.join();
    }
}

ThreadStatus WineThread::Start(EntryPoint entry) noexcept {
    if (thread_.joinable()) {
        return ThreadStatus::AlreadyRunning;
    }
    if (!entry) {
        return ThreadStatus::BackendUnavailable;
    }

    stop_requested_.store(false, std::memory_order_release);
    try {
        thread_ = std::thread([this, callback = std::move(entry)]() mutable {
            callback(stop_requested_);
        });
    } catch (...) {
        return ThreadStatus::BackendUnavailable;
    }
    return ThreadStatus::Success;
}

void WineThread::RequestStop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
}

ThreadStatus WineThread::Join() noexcept {
    if (!thread_.joinable()) {
        return ThreadStatus::NotJoinable;
    }
    try {
        thread_.join();
    } catch (...) {
        return ThreadStatus::BackendUnavailable;
    }
    return ThreadStatus::Success;
}

bool WineThread::IsJoinable() const noexcept {
    return thread_.joinable();
}

bool WineThread::StopRequested() const noexcept {
    return stop_requested_.load(std::memory_order_acquire);
}

WineSynchronization::Lock WineSynchronization::Acquire() {
    return Lock(mutex_);
}

void WineSynchronization::NotifyOne() noexcept {
    condition_.notify_one();
}

void WineSynchronization::NotifyAll() noexcept {
    condition_.notify_all();
}

const char* GetThreadStatusName(ThreadStatus status) noexcept {
    switch (status) {
    case ThreadStatus::Success: return "Success";
    case ThreadStatus::AlreadyRunning: return "AlreadyRunning";
    case ThreadStatus::NotJoinable: return "NotJoinable";
    case ThreadStatus::BackendUnavailable: return "BackendUnavailable";
    }
    return "Unknown";
}

} // namespace gamehub::wine
