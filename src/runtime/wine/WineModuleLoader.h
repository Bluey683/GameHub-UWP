#pragma once

#include <cstdint>
#include <mutex>
#include <string_view>
#include <vector>

namespace gamehub::wine {

using WineModuleHandle = std::uint64_t;

enum class WineModuleStatus : std::uint8_t {
    Success,
    InvalidName,
    InvalidHandle,
    InvalidSymbol,
    BackendUnavailable,
    LoadFailed,
    SymbolNotFound,
    UnloadFailed
};

// Loads DLLs that are part of the application's trusted package graph.
// It deliberately does not load arbitrary DLLs from user-writable folders.
class WineModuleLoader final {
public:
    WineModuleLoader() = default;
    ~WineModuleLoader();

    WineModuleLoader(const WineModuleLoader&) = delete;
    WineModuleLoader& operator=(const WineModuleLoader&) = delete;

    [[nodiscard]] WineModuleHandle LoadPackaged(std::wstring_view dll_name,
                                                WineModuleStatus& status) noexcept;
    [[nodiscard]] void* GetSymbol(WineModuleHandle module,
                                  const char* symbol_name,
                                  WineModuleStatus& status) noexcept;
    [[nodiscard]] WineModuleStatus Unload(WineModuleHandle module) noexcept;
    void UnloadAll() noexcept;

    [[nodiscard]] static bool IsValidDllName(std::wstring_view dll_name) noexcept;
    [[nodiscard]] static bool IsValidSymbolName(const char* symbol_name) noexcept;
    [[nodiscard]] static bool IsBackendAvailable() noexcept;

private:
    struct Entry {
        WineModuleHandle id{};
        void* native_module{};
        bool in_use{false};
    };

    [[nodiscard]] Entry* Find(WineModuleHandle module) noexcept;

    std::vector<Entry> modules_;
    std::mutex mutex_;
    WineModuleHandle next_id_{1};
};

[[nodiscard]] const char* GetWineModuleStatusName(WineModuleStatus status) noexcept;

} // namespace gamehub::wine
