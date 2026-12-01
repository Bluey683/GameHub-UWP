#include "runtime/wine/WineThreading.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <thread>

int main() {
    using namespace gamehub::wine;
    using namespace std::chrono_literals;

    WineThread thread;
    std::atomic_bool entered{false};

    assert(thread.Start([&entered](const std::atomic_bool& stop) {
        entered.store(true, std::memory_order_release);
        while (!stop.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }) == ThreadStatus::Success);

    for (int i = 0; i < 100 && !entered.load(std::memory_order_acquire); ++i) {
        std::this_thread::sleep_for(1ms);
    }
    assert(entered.load(std::memory_order_acquire));
    assert(thread.IsJoinable());
    thread.RequestStop();
    assert(thread.Join() == ThreadStatus::Success);
    assert(!thread.IsJoinable());
    assert(thread.Join() == ThreadStatus::NotJoinable);

    WineSynchronization sync;
    bool ready = false;
    auto lock = sync.Acquire();
    std::thread notifier([&] {
        std::this_thread::sleep_for(2ms);
        auto notifyLock = sync.Acquire();
        ready = true;
        sync.NotifyAll();
    });
    const bool woke = sync.WaitFor(lock, 1s, [&ready] { return ready; });
    lock.unlock();
    notifier.join();
    assert(woke);

    assert(GetThreadStatusName(ThreadStatus::Success) != nullptr);
    return 0;
}
