#include "runtime/wine/WineSockets.h"

#include <climits>
#include <limits>
#include <string_view>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#endif

namespace gamehub::wine {

WineSockets::~WineSockets() {
    CloseAll();
}

bool WineSockets::IsBackendAvailable() noexcept {
#if defined(_WIN32)
    return true;
#else
    return false;
#endif
}

bool WineSockets::IsValidIpv4(const char* address) noexcept {
    if (address == nullptr || address[0] == '\\0') {
        return false;
    }
    const std::string_view input(address);
    std::size_t position = 0;
    unsigned int octets = 0;
    for (int part = 0; part < 4; ++part) {
        if (position >= input.size()) return false;
        unsigned int value = 0;
        std::size_t digits = 0;
        while (position < input.size() && input[position] >= '0' &&
               input[position] <= '9') {
            value = value * 10U +
                static_cast<unsigned int>(input[position] - '0');
            if (value > 255U || ++digits > 3U) return false;
            ++position;
        }
        if (digits == 0) return false;
        ++octets;
        if (part < 3) {
            if (position >= input.size() || input[position] != '.') return false;
            ++position;
        }
    }
    return octets == 4U && position == input.size();
}

WineSockets::Entry* WineSockets::Find(WineSocketHandle socket) noexcept {
    for (auto& entry : sockets_) {
        if (entry.in_use && entry.id == socket) {
            return &entry;
        }
    }
    return nullptr;
}

bool WineSockets::EnsureStartup() noexcept {
#if defined(_WIN32)
    if (winsock_started_) {
        return true;
    }
    WSADATA data{};
    if (::WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return false;
    }
    winsock_started_ = true;
    return true;
#else
    return false;
#endif
}

WineSocketHandle WineSockets::Register(std::uintptr_t native_socket,
                                       WineSocketStatus& status) noexcept {
#if defined(_WIN32)
    if (next_id_ == 0 || next_id_ == std::numeric_limits<WineSocketHandle>::max()) {
        ::closesocket(static_cast<SOCKET>(native_socket));
        status = WineSocketStatus::CreateFailed;
        return 0;
    }
    const WineSocketHandle id = next_id_;
    try {
        sockets_.push_back(Entry{id, native_socket, true});
    } catch (...) {
        ::closesocket(static_cast<SOCKET>(native_socket));
        status = WineSocketStatus::CreateFailed;
        return 0;
    }
    ++next_id_;
    status = WineSocketStatus::Success;
    return id;
#else
    (void)native_socket;
    status = WineSocketStatus::BackendUnavailable;
    return 0;
#endif
}

WineSocketHandle WineSockets::CreateTcp(WineSocketStatus& status) noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    if (!EnsureStartup()) {
        status = WineSocketStatus::StartupFailed;
        return 0;
    }
    const SOCKET native = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (native == INVALID_SOCKET) {
        status = WineSocketStatus::CreateFailed;
        return 0;
    }
    return Register(static_cast<std::uintptr_t>(native), status);
#else
    status = WineSocketStatus::BackendUnavailable;
    return 0;
#endif
}

WineSocketStatus WineSockets::ConnectIpv4(WineSocketHandle socket,
                                           const char* address,
                                           std::uint16_t port) noexcept {
    if (!IsValidIpv4(address)) return WineSocketStatus::InvalidAddress;
    if (port == 0) return WineSocketStatus::InvalidPort;
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(socket);
    if (entry == nullptr) return WineSocketStatus::InvalidHandle;
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(port);
    if (::InetPtonA(AF_INET, address, &endpoint.sin_addr) != 1)
        return WineSocketStatus::InvalidAddress;
    return ::connect(static_cast<SOCKET>(entry->native_socket),
                     reinterpret_cast<const sockaddr*>(&endpoint),
                     sizeof(endpoint)) == 0
        ? WineSocketStatus::Success : WineSocketStatus::ConnectFailed;
#else
    (void)socket;
    return WineSocketStatus::BackendUnavailable;
#endif
}

WineSocketStatus WineSockets::BindListenIpv4(WineSocketHandle socket,
                                              const char* address,
                                              std::uint16_t port,
                                              int backlog) noexcept {
    if (!IsValidIpv4(address)) return WineSocketStatus::InvalidAddress;
    if (port == 0) return WineSocketStatus::InvalidPort;
    if (backlog < 1) return WineSocketStatus::ListenFailed;
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(socket);
    if (entry == nullptr) return WineSocketStatus::InvalidHandle;
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(port);
    if (::InetPtonA(AF_INET, address, &endpoint.sin_addr) != 1)
        return WineSocketStatus::InvalidAddress;
    if (::bind(static_cast<SOCKET>(entry->native_socket),
               reinterpret_cast<const sockaddr*>(&endpoint),
               sizeof(endpoint)) == SOCKET_ERROR) {
        return WineSocketStatus::BindFailed;
    }
    return ::listen(static_cast<SOCKET>(entry->native_socket), backlog) == 0
        ? WineSocketStatus::Success : WineSocketStatus::ListenFailed;
#else
    (void)socket;
    return WineSocketStatus::BackendUnavailable;
#endif
}

WineSocketHandle WineSockets::Accept(WineSocketHandle socket,
                                      WineSocketStatus& status) noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(socket);
    if (entry == nullptr) {
        status = WineSocketStatus::InvalidHandle;
        return 0;
    }
    const SOCKET accepted = ::accept(
        static_cast<SOCKET>(entry->native_socket), nullptr, nullptr);
    if (accepted == INVALID_SOCKET) {
        status = WineSocketStatus::AcceptFailed;
        return 0;
    }
    return Register(static_cast<std::uintptr_t>(accepted), status);
#else
    (void)socket;
    status = WineSocketStatus::BackendUnavailable;
    return 0;
#endif
}

WineSocketStatus WineSockets::Send(WineSocketHandle socket,
                                    const void* data,
                                    std::size_t size,
                                    std::size_t& sent) noexcept {
    sent = 0;
    if (size != 0 && data == nullptr) return WineSocketStatus::InvalidBuffer;
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(socket);
    if (entry == nullptr) return WineSocketStatus::InvalidHandle;
    const int request = static_cast<int>(size > static_cast<std::size_t>(INT_MAX)
        ? INT_MAX : size);
    const int result = ::send(static_cast<SOCKET>(entry->native_socket),
                              static_cast<const char*>(data), request, 0);
    if (result == SOCKET_ERROR) return WineSocketStatus::SendFailed;
    sent = static_cast<std::size_t>(result);
    return WineSocketStatus::Success;
#else
    (void)socket; (void)data; (void)size;
    return WineSocketStatus::BackendUnavailable;
#endif
}

WineSocketStatus WineSockets::Receive(WineSocketHandle socket,
                                       void* data,
                                       std::size_t capacity,
                                       std::size_t& received) noexcept {
    received = 0;
    if (capacity != 0 && data == nullptr) return WineSocketStatus::InvalidBuffer;
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(socket);
    if (entry == nullptr) return WineSocketStatus::InvalidHandle;
    const int request = static_cast<int>(capacity > static_cast<std::size_t>(INT_MAX)
        ? INT_MAX : capacity);
    const int result = ::recv(static_cast<SOCKET>(entry->native_socket),
                              static_cast<char*>(data), request, 0);
    if (result == SOCKET_ERROR) return WineSocketStatus::ReceiveFailed;
    received = static_cast<std::size_t>(result);
    return WineSocketStatus::Success;
#else
    (void)socket; (void)data; (void)capacity;
    return WineSocketStatus::BackendUnavailable;
#endif
}

WineSocketStatus WineSockets::Close(WineSocketHandle socket) noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(socket);
    if (entry == nullptr) return WineSocketStatus::InvalidHandle;
    const int result = ::closesocket(static_cast<SOCKET>(entry->native_socket));
    entry->native_socket = 0;
    entry->in_use = false;
    return result == 0 ? WineSocketStatus::Success : WineSocketStatus::CloseFailed;
#else
    (void)socket;
    return WineSocketStatus::BackendUnavailable;
#endif
}

void WineSockets::CloseAll() noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& entry : sockets_) {
        if (entry.in_use) {
            ::closesocket(static_cast<SOCKET>(entry.native_socket));
            entry.native_socket = 0;
            entry.in_use = false;
        }
    }
    if (winsock_started_) {
        ::WSACleanup();
        winsock_started_ = false;
    }
#endif
}

const char* GetWineSocketStatusName(WineSocketStatus status) noexcept {
    switch (status) {
    case WineSocketStatus::Success: return "Success";
    case WineSocketStatus::InvalidAddress: return "InvalidAddress";
    case WineSocketStatus::InvalidPort: return "InvalidPort";
    case WineSocketStatus::InvalidHandle: return "InvalidHandle";
    case WineSocketStatus::InvalidBuffer: return "InvalidBuffer";
    case WineSocketStatus::BackendUnavailable: return "BackendUnavailable";
    case WineSocketStatus::StartupFailed: return "StartupFailed";
    case WineSocketStatus::CreateFailed: return "CreateFailed";
    case WineSocketStatus::ConnectFailed: return "ConnectFailed";
    case WineSocketStatus::BindFailed: return "BindFailed";
    case WineSocketStatus::ListenFailed: return "ListenFailed";
    case WineSocketStatus::AcceptFailed: return "AcceptFailed";
    case WineSocketStatus::SendFailed: return "SendFailed";
    case WineSocketStatus::ReceiveFailed: return "ReceiveFailed";
    case WineSocketStatus::CloseFailed: return "CloseFailed";
    }
    return "Unknown";
}

} // namespace gamehub::wine
