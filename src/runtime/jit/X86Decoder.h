#pragma once

#include "JitEngine.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace gamehub::jit {

enum class X86Opcode : std::uint8_t {
    Nop, Ret, Int3, MovRegImm32, MovRegImm64, XorEaxEax,
    MovRmReg, MovRegRm, AddRmReg, AddRegRm, SubRmReg, SubRegRm,
    XorRmReg, XorRegRm, CmpRmReg, CmpRegRm, TestRmReg,
    Group1Immediate, CallRelative, JumpRelative, ConditionalJump
};

struct DecodedInstruction {
    X86Opcode opcode{};
    std::uint8_t length{};
    std::uint8_t register_index{};
    std::uint8_t rm_register_index{};
    bool operand64{};
    std::uint8_t modrm{};
    std::uint8_t sib{};
    bool has_modrm{};
    bool has_sib{};
    std::int64_t displacement{};
    std::uint64_t immediate{};
    std::uint8_t condition{};
};

struct DecodeResult {
    bool success{};
    std::vector<DecodedInstruction> instructions;
    std::size_t error_offset{};
    std::string error;
};

// Conservative decoder subset. Unknown encodings, unsupported prefixes,
// and truncated instructions are rejected. This is not a full x86 decoder.
[[nodiscard]] DecodeResult DecodeBasicX86(GuestArchitecture architecture,
                                           std::span<const std::uint8_t> code);

} // namespace gamehub::jit
