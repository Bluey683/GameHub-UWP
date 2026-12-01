#include "X86Decoder.h"

namespace gamehub::jit {
namespace {
DecodeResult Fail(std::size_t offset, const char* message) {
    return {false, {}, offset, message};
}
}

DecodeResult DecodeBasicX86(GuestArchitecture architecture,
                            std::span<const std::uint8_t> code) {
    if (code.empty()) return Fail(0, "Empty instruction stream.");

    DecodeResult result;
    std::size_t i = 0;
    while (i < code.size()) {
        const auto start = i;
        const auto op = code[i++];
        DecodedInstruction ins{};

        if (op == 0x90) {
            ins = {X86Opcode::Nop, 1, 0, 0};
        } else if (op == 0xC3) {
            ins = {X86Opcode::Ret, 1, 0, 0};
        } else if (op == 0xCC) {
            ins = {X86Opcode::Int3, 1, 0, 0};
        } else if (op == 0x31 && i < code.size() && code[i] == 0xC0) {
            ++i;
            ins = {X86Opcode::XorEaxEax, 2, 0, 0};
        } else {
            bool rex_w = false;
            std::uint8_t opcode = op;
            if (architecture == GuestArchitecture::X64 &&
                op >= 0x48 && op <= 0x4F) {
                rex_w = (op & 0x08u) != 0;
                if (i >= code.size()) return Fail(start, "Truncated REX prefix.");
                opcode = code[i++];
            }

            if (opcode >= 0xB8 && opcode <= 0xBF) {
                const auto reg = static_cast<std::uint8_t>(opcode - 0xB8);
                const std::size_t immediate_size = rex_w ? 8u : 4u;
                if (code.size() - i < immediate_size)
                    return Fail(start, "Truncated MOV immediate.");
                std::uint64_t imm = 0;
                for (std::size_t b = 0; b < immediate_size; ++b)
                    imm |= static_cast<std::uint64_t>(code[i + b]) << (b * 8u);
                i += immediate_size;
                ins = {rex_w ? X86Opcode::MovRegImm64 : X86Opcode::MovRegImm32,
                       static_cast<std::uint8_t>(i - start), reg, imm};
            } else {
                return Fail(start, "Unsupported instruction in basic decoder.");
            }
        }
        result.instructions.push_back(ins);
    }
    result.success = true;
    return result;
}

} // namespace gamehub::jit
