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
} // namespace gamehub::jit
