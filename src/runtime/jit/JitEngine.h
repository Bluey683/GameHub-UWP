#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace gamehub::jit {

enum class GuestArchitecture : std::uint8_t { X86, X64 };
enum class JitStatus : std::uint8_t {
    Success,
    DisabledByPolicy,
    BackendUnavailable,
    UnsupportedArchitecture,
    InvalidInput,
    CompilationFailed
};

struct JitPolicy {
    // Must remain false until the Xbox target has passed an explicit
    // executable-memory and package-policy validation.
    bool allow_dynamic_code{false};
    bool allow_x86{true};
    bool allow_x64{true};
    std::size_t max_block_bytes{64 * 1024};
    std::size_t max_cache_bytes{8 * 1024 * 1024};
};

struct CompiledBlock {
    GuestArchitecture architecture{};
    std::vector<std::uint8_t> guest_code;
    std::vector<std::uint8_t> host_code;
};

class IJitBackend {
public:
    virtual ~IJitBackend() = default;

    // Produces host machine-code bytes only. This interface deliberately
    // does not allocate executable memory or invoke generated code.
    virtual bool Compile(GuestArchitecture architecture,
                         std::span<const std::uint8_t> guest_code,
                         std::vector<std::uint8_t>& host_code,
                         std::string& error) = 0;
};

struct JitResult {
    JitStatus status{JitStatus::InvalidInput};
    std::shared_ptr<const CompiledBlock> block;
    std::string message;
};

class JitEngine final {
public:
    explicit JitEngine(JitPolicy policy = {},
                       std::shared_ptr<IJitBackend> backend = {});

    JitResult CompileBlock(GuestArchitecture architecture,
                           std::span<const std::uint8_t> guest_code);

    void ClearCache() noexcept;
    [[nodiscard]] std::size_t CachedBytes() const noexcept;
    [[nodiscard]] const JitPolicy& Policy() const noexcept { return policy_; }

private:
    struct CacheEntry {
        std::uint64_t hash{};
        std::shared_ptr<const CompiledBlock> block;
        std::size_t bytes{};
    };

    [[nodiscard]] static std::uint64_t Hash(GuestArchitecture architecture,
                                            std::span<const std::uint8_t> bytes) noexcept;

    JitPolicy policy_;
    std::shared_ptr<IJitBackend> backend_;
    std::vector<CacheEntry> cache_;
    std::size_t cached_bytes_{};
};

} // namespace gamehub::jit
