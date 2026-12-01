#include "runtime/wine/WineFileDescriptors.h"

#include <algorithm>
#include <limits>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#endif

namespace gamehub::wine {

WineFileDescriptors::WineFileDescriptors(std::wstring app_data_directory)
    : app_data_directory_(std::move(app_data_directory)) {
    if (!app_data_directory_.empty() &&
        app_data_directory_.back() != L'\\' &&
        app_data_directory_.back() != L'/') {
        app_data_directory_.push_back(L'\\');
    }
}

WineFileDescriptors::~WineFileDescriptors() {
    CloseAll();
}

bool WineFileDescriptors::IsValidLeafName(std::wstring_view name) noexcept {
    if (name.empty() || name.size() > 240 || name == L"." || name == L"..") {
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

bool WineFileDescriptors::IsBackendAvailable() noexcept {
#if defined(_WIN32)
    return true;
#else
    return false;
#endif
}

WineFileDescriptors::Entry* WineFileDescriptors::Find(
    WineFileDescriptor descriptor) noexcept {
    for (auto& entry : entries_) {
        if (entry.in_use && entry.descriptor == descriptor) {
            return &entry;
        }
    }
    return nullptr;
}

WineFileDescriptor WineFileDescriptors::Open(std::wstring_view leaf_name,
                                              WineFileOpenMode mode,
                                              WineFileStatus& status) noexcept {
    if (!IsValidLeafName(leaf_name) || app_data_directory_.empty()) {
        status = WineFileStatus::InvalidPath;
        return -1;
    }

#if defined(_WIN32)
    try {
        std::lock_guard<std::mutex> lock(mutex_);
        if (next_descriptor_ == std::numeric_limits<WineFileDescriptor>::max()) {
            status = WineFileStatus::OpenFailed;
            return -1;
        }

        std::wstring full_path = app_data_directory_;
        full_path.append(leaf_name);

        const DWORD access = mode == WineFileOpenMode::Read
            ? GENERIC_READ
            : (GENERIC_READ | GENERIC_WRITE);
        const DWORD creation = mode == WineFileOpenMode::Read
            ? OPEN_EXISTING
            : CREATE_ALWAYS;

        CREATEFILE2_EXTENDED_PARAMETERS parameters{};
        parameters.dwSize = sizeof(parameters);
        HANDLE handle = ::CreateFile2(full_path.c_str(), access,
                                      FILE_SHARE_READ, creation, &parameters);
        if (handle == INVALID_HANDLE_VALUE) {
            status = WineFileStatus::OpenFailed;
            return -1;
        }

        const WineFileDescriptor descriptor = next_descriptor_;
        try {
            entries_.push_back(Entry{descriptor, handle, true});
        } catch (...) {
            ::CloseHandle(handle);
            status = WineFileStatus::OpenFailed;
            return -1;
        }
        ++next_descriptor_;
        status = WineFileStatus::Success;
        return descriptor;
    } catch (...) {
        status = WineFileStatus::OpenFailed;
        return -1;
    }
#else
    (void)mode;
    status = WineFileStatus::BackendUnavailable;
    return -1;
#endif
}

WineFileStatus WineFileDescriptors::Read(WineFileDescriptor descriptor,
                                          void* buffer,
                                          std::size_t capacity,
                                          std::size_t& bytes_read) noexcept {
    bytes_read = 0;
    if (capacity != 0 && buffer == nullptr) {
        return WineFileStatus::InvalidBuffer;
    }

#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(descriptor);
    if (entry == nullptr) {
        return WineFileStatus::InvalidDescriptor;
    }
    const auto request = static_cast<DWORD>(
        std::min<std::size_t>(capacity, std::numeric_limits<DWORD>::max()));
    DWORD transferred = 0;
    if (!::ReadFile(static_cast<HANDLE>(entry->native_handle), buffer,
                    request, &transferred, nullptr)) {
        return WineFileStatus::ReadFailed;
    }
    bytes_read = transferred;
    return WineFileStatus::Success;
#else
    (void)descriptor;
    (void)buffer;
    (void)capacity;
    return WineFileStatus::BackendUnavailable;
#endif
}

WineFileStatus WineFileDescriptors::Write(WineFileDescriptor descriptor,
                                           const void* buffer,
                                           std::size_t size,
                                           std::size_t& bytes_written) noexcept {
    bytes_written = 0;
    if (size != 0 && buffer == nullptr) {
        return WineFileStatus::InvalidBuffer;
    }

#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(descriptor);
    if (entry == nullptr) {
        return WineFileStatus::InvalidDescriptor;
    }
    const auto request = static_cast<DWORD>(
        std::min<std::size_t>(size, std::numeric_limits<DWORD>::max()));
    DWORD transferred = 0;
    if (!::WriteFile(static_cast<HANDLE>(entry->native_handle), buffer,
                     request, &transferred, nullptr)) {
        return WineFileStatus::WriteFailed;
    }
    bytes_written = transferred;
    return WineFileStatus::Success;
#else
    (void)descriptor;
    (void)buffer;
    (void)size;
    return WineFileStatus::BackendUnavailable;
#endif
}

WineFileStatus WineFileDescriptors::Close(WineFileDescriptor descriptor) noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    Entry* entry = Find(descriptor);
    if (entry == nullptr) {
        return WineFileStatus::InvalidDescriptor;
    }
    const BOOL closed = ::CloseHandle(static_cast<HANDLE>(entry->native_handle));
    entry->native_handle = nullptr;
    entry->in_use = false;
    return closed ? WineFileStatus::Success : WineFileStatus::CloseFailed;
#else
    (void)descriptor;
    return WineFileStatus::BackendUnavailable;
#endif
}

void WineFileDescriptors::CloseAll() noexcept {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& entry : entries_) {
        if (entry.in_use && entry.native_handle != nullptr) {
            ::CloseHandle(static_cast<HANDLE>(entry.native_handle));
            entry.native_handle = nullptr;
            entry.in_use = false;
        }
    }
#endif
}

const char* GetWineFileStatusName(WineFileStatus status) noexcept {
    switch (status) {
    case WineFileStatus::Success: return "Success";
    case WineFileStatus::InvalidPath: return "InvalidPath";
    case WineFileStatus::InvalidDescriptor: return "InvalidDescriptor";
    case WineFileStatus::InvalidBuffer: return "InvalidBuffer";
    case WineFileStatus::BackendUnavailable: return "BackendUnavailable";
    case WineFileStatus::OpenFailed: return "OpenFailed";
    case WineFileStatus::ReadFailed: return "ReadFailed";
    case WineFileStatus::WriteFailed: return "WriteFailed";
    case WineFileStatus::CloseFailed: return "CloseFailed";
    }
    return "Unknown";
}

} // namespace gamehub::wine
