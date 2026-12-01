#include "X86Decoder.h"

#include <cstddef>
#include <cstdint>

namespace gamehub::jit {
namespace {
DecodeResult Fail(std::size_t offset, const char* message) {
    return {false, {}, offset, message};
}

std::uint64_t ReadUnsigned(std::span<const std::uint8_t> code,
                           std::size_t offset, std::size_t count) {
    std::uint64_t value = 0;
    for (std::size_t n = 0; n < count; ++n)
        value |= static_cast<std::uint64_t>(code[offset + n]) << (n * 8u);
    return value;
}

std::int64_t SignExtend(std::uint64_t value, std::size_t bytes) {
    if (bytes == 1) return static_cast<std::int8_t>(value);
    if (bytes == 4) return static_cast<std::int32_t>(value);
    return static_cast<std::int64_t>(value);
}
}

DecodeResult DecodeBasicX86(GuestArchitecture architecture,
                            std::span<const std::uint8_t> code) {
    if (code.empty()) return Fail(0, "Empty instruction stream.");

    DecodeResult result;
    std::size_t i = 0;
    while (i < code.size()) {
        const auto start = i;
        bool rex_w = false;
        std::uint8_t rex = 0;
        if (architecture == GuestArchitecture::X64 &&
            code[i] >= 0x40 && code[i] <= 0x4F) {
            rex = code[i++];
            rex_w = (rex & 0x08u) != 0;
            if (i >= code.size()) return Fail(start, "Truncated REX prefix.");
        }

        const auto op = code[i++];
        DecodedInstruction ins{};
        ins.operand64 = rex_w;
        bool needs_modrm = false;
        std::size_t immediate_size = 0;
        bool signed_immediate = false;

        if (op == 0x90) ins.opcode = X86Opcode::Nop;
        else if (op == 0xC3) ins.opcode = X86Opcode::Ret;
        else if (op == 0xCC) ins.opcode = X86Opcode::Int3;
        else if (op >= 0xB8 && op <= 0xBF) {
            ins.opcode = rex_w ? X86Opcode::MovRegImm64 : X86Opcode::MovRegImm32;
            ins.register_index = static_cast<std::uint8_t>((op - 0xB8) | ((rex & 1u) ? 8u : 0u));
            immediate_size = rex_w ? 8u : 4u;
        } else if (op == 0xE8 || op == 0xE9) {
            ins.opcode = op == 0xE8 ? X86Opcode::CallRelative : X86Opcode::JumpRelative;
            immediate_size = 4;
            signed_immediate = true;
        } else if (op == 0xEB) {
            ins.opcode = X86Opcode::JumpRelative;
            immediate_size = 1;
            signed_immediate = true;
        } else if (op >= 0x70 && op <= 0x7F) {
            ins.opcode = X86Opcode::ConditionalJump;
            ins.condition = static_cast<std::uint8_t>(op & 0x0Fu);
            immediate_size = 1;
            signed_immediate = true;
        } else {
            switch (op) {
            case 0x89: ins.opcode = X86Opcode::MovRmReg; needs_modrm = true; break;
            case 0x8B: ins.opcode = X86Opcode::MovRegRm; needs_modrm = true; break;
            case 0x01: ins.opcode = X86Opcode::AddRmReg; needs_modrm = true; break;
            case 0x03: ins.opcode = X86Opcode::AddRegRm; needs_modrm = true; break;
            case 0x29: ins.opcode = X86Opcode::SubRmReg; needs_modrm = true; break;
            case 0x2B: ins.opcode = X86Opcode::SubRegRm; needs_modrm = true; break;
            case 0x31: ins.opcode = X86Opcode::XorRmReg; needs_modrm = true; break;
            case 0x33: ins.opcode = X86Opcode::XorRegRm; needs_modrm = true; break;
            case 0x39: ins.opcode = X86Opcode::CmpRmReg; needs_modrm = true; break;
            case 0x3B: ins.opcode = X86Opcode::CmpRegRm; needs_modrm = true; break;
            case 0x85: ins.opcode = X86Opcode::TestRmReg; needs_modrm = true; break;
            case 0x81: ins.opcode = X86Opcode::Group1Immediate; needs_modrm = true; immediate_size = rex_w ? 4u : 4u; break;
            case 0x83: ins.opcode = X86Opcode::Group1Immediate; needs_modrm = true; immediate_size = 1; signed_immediate = true; break;
            default:
                return Fail(start, "Unsupported opcode or prefix in basic decoder.");
            }
        }

        if (needs_modrm) {
            if (i >= code.size()) return Fail(start, "Missing ModRM byte.");
            ins.has_modrm = true;
            ins.modrm = code[i++];
            const auto mod = static_cast<std::uint8_t>(ins.modrm >> 6u);
            const auto reg = static_cast<std::uint8_t>((ins.modrm >> 3u) & 7u);
            const auto rm = static_cast<std::uint8_t>(ins.modrm & 7u);
            ins.register_index = static_cast<std::uint8_t>(reg | ((rex & 4u) ? 8u : 0u));
            ins.rm_register_index = static_cast<std::uint8_t>(rm | ((rex & 1u) ? 8u : 0u));

            std::size_t displacement_size = 0;
            if (mod != 3 && rm == 4) {
                if (i >= code.size()) return Fail(start, "Missing SIB byte.");
                ins.has_sib = true;
                ins.sib = code[i++];
                const auto base = static_cast<std::uint8_t>(ins.sib & 7u);
                if (mod == 0 && base == 5) displacement_size = 4;
            } else if (mod == 0 && rm == 5) {
                displacement_size = 4;
            }
            if (mod == 1) displacement_size = 1;
            if (mod == 2) displacement_size = 4;
            if (code.size() - i < displacement_size)
                return Fail(start, "Truncated ModRM/SIB displacement.");
            if (displacement_size != 0) {
                ins.displacement = SignExtend(ReadUnsigned(code, i, displacement_size), displacement_size);
                i += displacement_size;
            }
            if (op == 0x81 || op == 0x83) {
                // Group-1 extension is encoded in ModRM.reg: ADD/OR/ADC/SBB/AND/SUB/XOR/CMP.
                // Preserve it in condition for the later translator.
                ins.condition = reg;
            }
        }

        if (code.size() - i < immediate_size)
            return Fail(start, "Truncated immediate or relative displacement.");
        if (immediate_size != 0) {
            const auto raw = ReadUnsigned(code, i, immediate_size);
            ins.immediate = signed_immediate
                ? static_cast<std::uint64_t>(SignExtend(raw, immediate_size))
                : raw;
            i += immediate_size;
        }

        const auto length = i - start;
        if (length > 15) return Fail(start, "Instruction exceeds x86 maximum length.");
        ins.length = static_cast<std::uint8_t>(length);
        result.instructions.push_back(ins);
    }

    result.success = true;
    return result;
}

} // namespace gamehub::jit
