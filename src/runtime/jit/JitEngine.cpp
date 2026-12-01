#include "JitEngine.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace gamehub::jit {

JitEngine::JitEngine(JitPolicy policy, std::shared_ptr<IJitBackend> backend)
    : policy_(policy), backend_(std::move(backend)) {
    if (policy_.max_block_bytes == 0) {
        policy_.max_block_bytes = 1;
    }
}

std::uint64_t JitEngine::Hash(GuestArchitecture architecture,
                              std::span<const std::uint8_t> bytes) noexcept {
    // FNV-1a with the guest architecture mixed into the initial state.
    std::uint64_t value = 14695981039346656037ull ^
        static_cast<std::uint64_t>(architecture);
    for (const auto byte : bytes) {
        value ^= byte;
        value *= 1099511628211ull;
    }
    return value;
}

JitResult JitEngine::CompileBlock(GuestArchitecture architecture,
                                  std::span<const std::uint8_t> guest_code) {
    if (guest_code.empty()) {
        return {JitStatus::InvalidInput, {}, "Guest code block is empty."};
    }
    if (guest_code.size() > policy_.max_block_bytes) {
        return {JitStatus::InvalidInput, {}, "Guest code block exceeds configured limit."};
    }
    if ((architecture == GuestArchitecture::X86 && !policy_.allow_x86) ||
        (architecture == GuestArchitecture::X64 && !policy_.allow_x64)) {
        return {JitStatus::UnsupportedArchitecture, {}, "Guest architecture is disabled."};
    }
    if (!policy_.allow_dynamic_code) {
        return {JitStatus::DisabledByPolicy, {},
                "JIT is disabled until Xbox UWP executable-memory support is validated."};
    }
    if (!backend_) {
        return {JitStatus::BackendUnavailable, {}, "No platform JIT compiler backend is installed."};
    }

    const auto hash = Hash(architecture, guest_code);
    for (const auto& entry : cache_) {
        if (entry.hash == hash &&
            entry.block->architecture == architecture &&
            entry.block->guest_code.size() == guest_code.size() &&
            std::equal(entry.block->guest_code.begin(), entry.block->guest_code.end(),
                       guest_code.begin())) {
            return {JitStatus::Success, entry.block, "Cache hit."};
        }
    }

    auto block = std::make_shared<CompiledBlock>();
    block->architecture = architecture;
    block->guest_code.assign(guest_code.begin(), guest_code.end());

    std::string error;
    if (!backend_->Compile(architecture, guest_code, block->host_code, error) ||
        block->host_code.empty()) {
        return {JitStatus::CompilationFailed, {},
                error.empty() ? "Backend returned no machine code." : std::move(error)};
    }

    if (block->host_code.size() > std::numeric_limits<std::size_t>::max() -
                                  block->guest_code.size()) {
        return {JitStatus::CompilationFailed, {}, "Compiled block size overflow."};
    }
    const auto bytes = block->host_code.size() + block->guest_code.size();
    if (bytes > policy_.max_cache_bytes) {
        return {JitStatus::Success, std::move(block),
                "Compiled; too large for the bounded cache."};
    }

    while (!cache_.empty() &&
           cached_bytes_ > policy_.max_cache_bytes - bytes) {
        cached_bytes_ -= cache_.front().bytes;
        cache_.erase(cache_.begin());
    }

    cache_.push_back({hash, block, bytes});
    cached_bytes_ += bytes;
    return {JitStatus::Success, std::move(block), "Compiled successfully."};
}

void JitEngine::ClearCache() noexcept {
    cache_.clear();
    cached_bytes_ = 0;
}

std::size_t JitEngine::CachedBytes() const noexcept {
    return cached_bytes_;
}

} // namespace gamehub::jit
