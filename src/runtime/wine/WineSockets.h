#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace gamehub::wine {

using WineSocketHandle = std::uint64_t;

enum class WineSocketStatus : std::uint8_t {
    Success,
    InvalidAddress,
    InvalidPort,
    InvalidHandle,
    InvalidBuffer,
    BackendUnavailable,
    StartupFailed,
    CreateFailed,
    ConnectFailed,
    BindFailed,
    ListenFailed,
    AcceptFailed,
    SendFailed,
    ReceiveFailed,
    CloseFailed
};

// IPv4 TCP adapter. Network access remains subject to the package's declared
// UWP capabilities and Xbox platform policy.
class WineSockets final {
public:
    WineSockets() = default;
    ~WineSockets();

    WineSockets(const WineSockets&) = delete;
    WineSockets& operator=(const WineSockets&) = delete;

    [[nodiscard]] WineSocketHandle CreateTcp(WineSocketStatus& status) noexcept;
    [[nodiscard]] WineSocketStatus ConnectIpv4(WineSocketHandle socket,
                                               const char* address,
                                               std::uint16_t port) noexcept;
    [[nodiscard]] WineSocketStatus BindListenIpv4(WineSocketHandle socket,
                                                  const char* address,
                                                  std::uint16_t port,
                                                  int backlog) noexcept;
    [[nodiscard]] WineSocketHandle Accept(WineSocketHandle socket,
                                          WineSocketStatus& status) noexcept;
    [[nodiscard]] WineSocketStatus Send(WineSocketHandle socket,
                                        const void* data,
                                        std::size_t size,
                                        std::size_t& sent) noexcept;
    [[nodiscard]] WineSocketStatus Receive(WineSocketHandle socket,
                                           void* data,
                                           std::size_t capacity,
                                           std::size_t& received) noexcept;
    [[nodiscard]] WineSocketStatus Close(WineSocketHandle socket) noexcept;
    void CloseAll() noexcept;

    [[nodiscard]] static bool IsValidIpv4(const char* address) noexcept;
    [[nodiscard]] static bool IsBackendAvailable() noexcept;

private:
    struct Entry {
        WineSocketHandle id{};
        std::uintptr_t native_socket{};
        bool in_use{false};
    };

    [[nodiscard]] Entry* Find(WineSocketHandle socket) noexcept;
    [[nodiscard]] bool EnsureStartup() noexcept;
    [[nodiscard]] WineSocketHandle Register(std::uintptr_t native_socket,
                                            WineSocketStatus& status) noexcept;

    std::vector<Entry> sockets_;
    std::mutex mutex_;
    WineSocketHandle next_id_{1};
    bool winsock_started_{false};
};

[[nodiscard]] const char* GetWineSocketStatusName(WineSocketStatus status) noexcept;

} // namespace gamehub::wine
