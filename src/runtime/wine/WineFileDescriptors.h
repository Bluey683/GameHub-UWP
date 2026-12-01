#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace gamehub::wine {

using WineFileDescriptor = std::int32_t;

enum class WineFileOpenMode : std::uint8_t {
    Read,
    CreateOrTruncate
};

enum class WineFileStatus : std::uint8_t {
    Success,
    InvalidPath,
    InvalidDescriptor,
    InvalidBuffer,
    BackendUnavailable,
    OpenFailed,
    ReadFailed,
    WriteFailed,
    CloseFailed
};

// Small descriptor table for files inside an explicitly supplied app-data
// directory. Callers should pass the package's LocalFolder path. Only leaf
// names are accepted; traversal and absolute paths are rejected.
class WineFileDescriptors final {
public:
    explicit WineFileDescriptors(std::wstring app_data_directory);
    ~WineFileDescriptors();

    WineFileDescriptors(const WineFileDescriptors&) = delete;
    WineFileDescriptors& operator=(const WineFileDescriptors&) = delete;

    [[nodiscard]] WineFileDescriptor Open(std::wstring_view leaf_name,
                                         WineFileOpenMode mode,
                                         WineFileStatus& status) noexcept;
    [[nodiscard]] WineFileStatus Read(WineFileDescriptor descriptor,
                                      void* buffer,
                                      std::size_t capacity,
                                      std::size_t& bytes_read) noexcept;
    [[nodiscard]] WineFileStatus Write(WineFileDescriptor descriptor,
                                       const void* buffer,
                                       std::size_t size,
                                       std::size_t& bytes_written) noexcept;
    [[nodiscard]] WineFileStatus Close(WineFileDescriptor descriptor) noexcept;
    void CloseAll() noexcept;

    [[nodiscard]] static bool IsValidLeafName(std::wstring_view leaf_name) noexcept;
    [[nodiscard]] static bool IsBackendAvailable() noexcept;

private:
    struct Entry {
        WineFileDescriptor descriptor{};
        void* native_handle{};
        bool in_use{false};
    };

    [[nodiscard]] Entry* Find(WineFileDescriptor descriptor) noexcept;

    std::wstring app_data_directory_;
    std::vector<Entry> entries_;
    std::mutex mutex_;
    WineFileDescriptor next_descriptor_{3};
};

[[nodiscard]] const char* GetWineFileStatusName(WineFileStatus status) noexcept;

} // namespace gamehub::wine
