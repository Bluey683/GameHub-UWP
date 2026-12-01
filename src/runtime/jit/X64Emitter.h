#pragma once
#include "X86Decoder.h"
#include <cstdint>
#include <span>
#include <string>
#include <vector>
namespace gamehub::jit {
struct X64TranslationResult {
    bool success{};
    std::vector<std::uint8_t> machine_code;
    std::size_t error_offset{};
    std::string error;
};
// Emits inert x64 bytes for a tiny subset; never allocates or invokes them.
[[nodiscard]] X64TranslationResult TranslateBasicToX64(
    GuestArchitecture guest_architecture, std::span<const std::uint8_t> guest_code);
// Translates the supported guest subset into inert x64 host bytes. It never
// allocates executable memory or invokes the emitted bytes.
class BasicX64JitBackend final : public IJitBackend {
public:
    bool Compile(GuestArchitecture architecture,
                 std::span<const std::uint8_t> guest_code,
                 std::vector<std::uint8_t>& host_code,
                 std::string& error) override;
};
} // namespace gamehub::jit
