#include "X64Emitter.h"

#include <utility>
namespace gamehub::jit {
namespace {
X64TranslationResult Fail(std::size_t offset, const char* message) {
    return {false, {}, offset, message};
}
void Emit32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<std::uint8_t>(value >> shift));
}
void Emit64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8)
        out.push_back(static_cast<std::uint8_t>(value >> shift));
}
void EmitRegisterBinary(std::vector<std::uint8_t>& out, std::uint8_t opcode,
                        std::uint8_t reg, std::uint8_t rm, bool wide) {
    const auto rex = static_cast<std::uint8_t>(0x40u | (wide ? 8u : 0u) |
        (reg >= 8 ? 4u : 0u) | (rm >= 8 ? 1u : 0u));
    if (rex != 0x40) out.push_back(rex);
    out.push_back(opcode);
    out.push_back(static_cast<std::uint8_t>(0xC0u | ((reg & 7u) << 3u) | (rm & 7u)));
}
}
X64TranslationResult TranslateBasicToX64(
    GuestArchitecture guest_architecture, std::span<const std::uint8_t> guest_code) {
    const auto decoded = DecodeBasicX86(guest_architecture, guest_code);
    if (!decoded.success) return Fail(decoded.error_offset, decoded.error.c_str());
    X64TranslationResult result;
    std::size_t guest_offset = 0;
    for (const auto& ins : decoded.instructions) {
        switch (ins.opcode) {
        case X86Opcode::Nop: result.machine_code.push_back(0x90); break;
        case X86Opcode::Ret: result.machine_code.push_back(0xC3); break;
        case X86Opcode::Int3: result.machine_code.push_back(0xCC); break;
        case X86Opcode::MovRegImm32:
            if (ins.register_index >= 8) result.machine_code.push_back(0x41);
            result.machine_code.push_back(static_cast<std::uint8_t>(0xB8u + (ins.register_index & 7u)));
            Emit32(result.machine_code, static_cast<std::uint32_t>(ins.immediate));
            break;
        case X86Opcode::MovRegImm64:
            if (guest_architecture != GuestArchitecture::X64)
                return Fail(guest_offset, "64-bit MOV is invalid for an x86 guest.");
            result.machine_code.push_back(static_cast<std::uint8_t>(0x48u | (ins.register_index >= 8 ? 1u : 0u)));
            result.machine_code.push_back(static_cast<std::uint8_t>(0xB8u + (ins.register_index & 7u)));
            Emit64(result.machine_code, ins.immediate);
            break;
        case X86Opcode::MovRmReg:
        case X86Opcode::MovRegRm:
        case X86Opcode::AddRmReg:
        case X86Opcode::AddRegRm:
        case X86Opcode::SubRmReg:
        case X86Opcode::SubRegRm:
        case X86Opcode::XorRmReg:
        case X86Opcode::XorRegRm: {
            if (!ins.has_modrm || (ins.modrm >> 6u) != 3u || ins.has_sib || ins.displacement != 0)
                return Fail(guest_offset, "Emitter currently supports register-register ModRM only.");
            if (ins.operand64 && guest_architecture != GuestArchitecture::X64)
                return Fail(guest_offset, "64-bit operand is invalid for an x86 guest.");
            std::uint8_t opcode = 0;
            switch (ins.opcode) {
            case X86Opcode::MovRmReg: opcode = 0x89; break;
            case X86Opcode::MovRegRm: opcode = 0x8B; break;
            case X86Opcode::AddRmReg: opcode = 0x01; break;
            case X86Opcode::AddRegRm: opcode = 0x03; break;
            case X86Opcode::SubRmReg: opcode = 0x29; break;
            case X86Opcode::SubRegRm: opcode = 0x2B; break;
            case X86Opcode::XorRmReg: opcode = 0x31; break;
            case X86Opcode::XorRegRm: opcode = 0x33; break;
            default: break;
            }
            EmitRegisterBinary(result.machine_code, opcode, ins.register_index,
                               ins.rm_register_index, ins.operand64);
            break;
        }
        default:
            return Fail(guest_offset, "Instruction is decoded but not supported by the x64 emitter.");
        }
        guest_offset += ins.length;
    }
    result.success = true;
    return result;
}

bool BasicX64JitBackend::Compile(GuestArchitecture architecture,
                                 std::span<const std::uint8_t> guest_code,
                                 std::vector<std::uint8_t>& host_code,
                                 std::string& error) {
    host_code.clear();
    error.clear();
    auto translated = TranslateBasicToX64(architecture, guest_code);
    if (!translated.success) {
        error = translated.error;
        return false;
    }
    host_code = std::move(translated.machine_code);
    return !host_code.empty();
}
} // namespace gamehub::jit
