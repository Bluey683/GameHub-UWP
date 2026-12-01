#include "runtime/wine/WineSignalRouter.h"

#include <cassert>
#include <cstddef>

int main() {
    using namespace gamehub::wine;

    WineSignalRouter router;
    std::size_t handled = 0;
    assert(router.SetHandler(WineSignal::Interrupt,
        [&handled](WineSignal signal) {
            assert(signal == WineSignal::Interrupt);
            ++handled;
        }) == WineSignalStatus::Success);

    assert(router.Queue(WineSignal::Interrupt) == WineSignalStatus::Success);
    std::size_t dispatched = 0;
    assert(router.DispatchPending(dispatched) == WineSignalStatus::Success);
    assert(dispatched == 1);
    assert(handled == 1);

    assert(router.DispatchPending(dispatched) ==
           WineSignalStatus::NoPendingSignals);
    assert(dispatched == 0);

    for (std::size_t i = 0; i < WineSignalRouter::QueueCapacity; ++i) {
        assert(router.Queue(WineSignal::User1) == WineSignalStatus::Success);
    }
    assert(router.Queue(WineSignal::User1) == WineSignalStatus::QueueFull);
    router.ClearPending();

    assert(router.SetHandler(WineSignal::Terminate, {}) ==
           WineSignalStatus::InvalidHandler);
    assert(GetWineSignalStatusName(WineSignalStatus::Success) != nullptr);
    return 0;
}
