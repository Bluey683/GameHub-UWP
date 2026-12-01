#include "X64Emitter.h"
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
        case X86Opcode::XorRmReg:
            if (!ins.has_modrm || ins.modrm != 0xC0)
                return Fail(guest_offset, "Only XOR EAX,EAX is supported by this emitter.");
            result.machine_code.push_back(0x31);
            result.machine_code.push_back(0xC0);
            break;
        default:
            return Fail(guest_offset, "Instruction is decoded but not supported by the x64 emitter.");
        }
        guest_offset += ins.length;
    }
    result.success = true;
    return result;
}
} // namespace gamehub::jit
