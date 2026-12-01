#include "runtime/wine/WineModuleLoader.h"

#include <limits>
#include <string>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#endif

namespace gamehub::wine {

WineModuleLoader::~WineModuleLoader() {
    UnloadAll();
}

bool WineModuleLoader::IsValidDllName(std::wstring_view name) noexcept {
    if (name.size() < 5 || name.size() > 240 ||
        name.substr(name.size() - 4) != L".dll") {
        return false;
    }
    for (const wchar_t ch : name) {
        if (ch < 0x20 || ch == L'\\' || ch == L'/' || ch == L':' ||
            ch == L'\0') {
            return false;
        }
    }
    return true;
}

bool WineModuleLoader::IsValidSymbolName(const char* name) noexcept {
    if (name == nullptr || name[0] == '\0') {
        return false;
    }
    for (const unsigned char* p =
             reinterpret_cast<const unsigned char*>(name); *p != 0; ++p) {
        if (*p < 0x20 || *p == 0x7f) {
            return false;
        }
    }
    return true;
}

bool WineModuleLoader::IsBackendAvailable() noexcept {
#if defined(_WIN32)
    return true;
#else
    return false;
#endif
}

WineModuleLoader::Entry* WineModuleLoader::Find(
    WineModuleHandle module) noexcept {
    for (auto& entry : modules_) {
        if (entry.in_use && entry.id == module) {
            return &entry;
        }
    }
    return nullptr;
}

WineModuleHandle WineModuleLoader::LoadPackaged(
    std::wstring_view dll_name, WineModuleStatus& status) noexcept {
    if (!IsValidDllName(dll_name)) {
        status = WineModuleStatus::InvalidName;
        return 0;
    }

#if defined(_WIN32)
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        if (next_id_ == 0 || next_id_ == std::numeric_limits<WineModuleHandle>::max()) {
            status = WineModuleStatus::LoadFailed;
            return 0;
        }

        const std::wstring name(dll_name);
        HMODULE native = ::LoadPackagedLibrary(name.c_str(), 0);
        if (native == nullptr) {
            status = WineModuleStatus::LoadFailed;
            return 0;
        }

        const WineModuleHandle id = next_id_;
        try {
            modules_.push_back(Entry{id, native, true});
        } catch (...) {
            ::FreeLibrary(native);
            status = WineModuleStatus::LoadFailed;
            return 0;
        }
        ++next_id_;
        status = WineModuleStatus::Success;
        return id;
    } catch (...) {
        status = WineModuleStatus::LoadFailed;
        return 0;
    }
#else
    status = WineModuleStatus::BackendUnavailable;
    return 0;
#endif
}

void* WineModuleLoader::GetSymbol(WineModuleHandle module,
                                  const char* symbol_name,
                                  WineModuleStatus& status) noexcept {
    if (!IsValidSymbolName(symbol_name)) {
        status = WineModuleStatus::InvalidSymbol;
        return nullptr;
    }

#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(module);
    if (entry == nullptr) {
        status = WineModuleStatus::InvalidHandle;
        return nullptr;
    }
    FARPROC symbol = ::GetProcAddress(
        static_cast<HMODULE>(entry->native_module), symbol_name);
    if (symbol == nullptr) {
        status = WineModuleStatus::SymbolNotFound;
        return nullptr;
    }
    status = WineModuleStatus::Success;
    return reinterpret_cast<void*>(symbol);
#else
    (void)module;
    status = WineModuleStatus::BackendUnavailable;
    return nullptr;
#endif
}

WineModuleStatus WineModuleLoader::Unload(WineModuleHandle module) noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(module);
    if (entry == nullptr) {
        return WineModuleStatus::InvalidHandle;
    }
    const BOOL result = ::FreeLibrary(static_cast<HMODULE>(entry->native_module));
    entry->native_module = nullptr;
    entry->in_use = false;
    return result ? WineModuleStatus::Success : WineModuleStatus::UnloadFailed;
#else
    (void)module;
    return WineModuleStatus::BackendUnavailable;
#endif
}

void WineModuleLoader::UnloadAll() noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& entry : modules_) {
        if (entry.in_use && entry.native_module != nullptr) {
            ::FreeLibrary(static_cast<HMODULE>(entry.native_module));
            entry.native_module = nullptr;
            entry.in_use = false;
        }
    }
#endif
}

const char* GetWineModuleStatusName(WineModuleStatus status) noexcept {
    switch (status) {
    case WineModuleStatus::Success: return "Success";
    case WineModuleStatus::InvalidName: return "InvalidName";
    case WineModuleStatus::InvalidHandle: return "InvalidHandle";
    case WineModuleStatus::InvalidSymbol: return "InvalidSymbol";
    case WineModuleStatus::BackendUnavailable: return "BackendUnavailable";
    case WineModuleStatus::LoadFailed: return "LoadFailed";
    case WineModuleStatus::SymbolNotFound: return "SymbolNotFound";
    case WineModuleStatus::UnloadFailed: return "UnloadFailed";
    }
    return "Unknown";
}

} // namespace gamehub::wine
