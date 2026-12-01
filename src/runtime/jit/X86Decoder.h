#pragma once

#include "JitEngine.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace gamehub::jit {

enum class X86Opcode : std::uint8_t { Nop, Ret, Int3, MovRegImm32, MovRegImm64, XorEaxEax };

struct DecodedInstruction {
    X86Opcode opcode{};
    std::uint8_t length{};
    std::uint8_t register_index{};
    std::uint64_t immediate{};
};

struct DecodeResult {
    bool success{};
    std::vector<DecodedInstruction> instructions;
    std::size_t error_offset{};
    std::string error;
};

// Deliberately conservative first decoder milestone. Unknown opcodes,
// prefixes, and truncated instructions are rejected instead of guessed.
[[nodiscard]] DecodeResult DecodeBasicX86(GuestArchitecture architecture,
                                           std::span<const std::uint8_t> code);

} // namespace gamehub::jit
