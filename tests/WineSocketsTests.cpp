#include "runtime/wine/WineSockets.h"

#include <cassert>

int main() {
    using namespace gamehub::wine;

    assert(!WineSockets::IsValidIpv4(nullptr));
    assert(!WineSockets::IsValidIpv4(""));
    assert(!WineSockets::IsValidIpv4("not-an-ip"));
    assert(WineSockets::IsValidIpv4("127.0.0.1"));
    assert(WineSockets::IsValidIpv4("192.168.1.20"));
    assert(!WineSockets::IsValidIpv4("256.0.0.1"));
    assert(!WineSockets::IsValidIpv4("127.0.0"));
    assert(!WineSockets::IsValidIpv4("127.0.0.1.2"));

    WineSockets sockets;
    WineSocketStatus status = WineSocketStatus::Success;
    assert(sockets.ConnectIpv4(999, "bad", 80) == WineSocketStatus::InvalidAddress);
    assert(sockets.ConnectIpv4(999, "127.0.0.1", 0) == WineSocketStatus::InvalidPort);
    std::size_t transferred = 0;
    assert(sockets.Send(999, nullptr, 1, transferred) ==
           WineSocketStatus::InvalidBuffer);
    assert(sockets.Receive(999, nullptr, 1, transferred) ==
           WineSocketStatus::InvalidBuffer);
    assert(sockets.Close(999) == (WineSockets::IsBackendAvailable()
        ? WineSocketStatus::InvalidHandle
        : WineSocketStatus::BackendUnavailable));
    assert(GetWineSocketStatusName(status) != nullptr);
    return 0;
}
