#include "runtime/jit/X86Decoder.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace gamehub::jit;

int main() {
    constexpr std::array<std::uint8_t, 4> basic{0x90, 0x31, 0xC0, 0xC3};
    const auto decoded = DecodeBasicX86(GuestArchitecture::X86, basic);
    assert(decoded.success && decoded.instructions.size() == 3);
    assert(decoded.instructions[0].opcode == X86Opcode::Nop);
    assert(decoded.instructions[1].opcode == X86Opcode::XorRmReg);
    assert(decoded.instructions[2].opcode == X86Opcode::Ret);

    constexpr std::array<std::uint8_t, 6> mov32{0xB8, 0x78, 0x56, 0x34, 0x12, 0xC3};
    const auto x86 = DecodeBasicX86(GuestArchitecture::X86, mov32);
    assert(x86.success && x86.instructions[0].opcode == X86Opcode::MovRegImm32);
    assert(x86.instructions[0].immediate == 0x12345678u);

    constexpr std::array<std::uint8_t, 11> mov64{
        0x48, 0xB8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0xC3
    };
    const auto x64 = DecodeBasicX86(GuestArchitecture::X64, mov64);
    assert(x64.success && x64.instructions[0].opcode == X86Opcode::MovRegImm64);
    assert(x64.instructions[0].immediate == 0x1122334455667788ull);

    constexpr std::array<std::uint8_t, 4> mov_modrm{0x48, 0x89, 0xD8, 0xC3};
    const auto mr = DecodeBasicX86(GuestArchitecture::X64, mov_modrm);
    assert(mr.success && mr.instructions[0].opcode == X86Opcode::MovRmReg);
    assert(mr.instructions[0].has_modrm && mr.instructions[0].modrm == 0xD8);

    constexpr std::array<std::uint8_t, 5> sib_disp{0x8B, 0x44, 0x8B, 0x10, 0xC3};
    const auto sib = DecodeBasicX86(GuestArchitecture::X86, sib_disp);
    assert(sib.success && sib.instructions[0].has_sib);
    assert(sib.instructions[0].displacement == 0x10);

    constexpr std::array<std::uint8_t, 6> call_rel{0xE8, 0x01, 0x00, 0x00, 0x00, 0xC3};
    const auto call = DecodeBasicX86(GuestArchitecture::X86, call_rel);
    assert(call.success && call.instructions[0].opcode == X86Opcode::CallRelative);
    assert(call.instructions[0].immediate == 1);

    constexpr std::array<std::uint8_t, 2> jcc{0x75, 0xFC};
    const auto branch = DecodeBasicX86(GuestArchitecture::X86, jcc);
    assert(branch.success && branch.instructions[0].opcode == X86Opcode::ConditionalJump);
    assert(branch.instructions[0].immediate == static_cast<std::uint64_t>(-4));

    constexpr std::array<std::uint8_t, 2> truncated{0xB8, 0x01};
    assert(!DecodeBasicX86(GuestArchitecture::X86, truncated).success);
    constexpr std::array<std::uint8_t, 1> unsupported{0xE8};
    assert(!DecodeBasicX86(GuestArchitecture::X64, unsupported).success);
    constexpr std::array<std::uint8_t, 2> bad_sib{0x8B, 0x04};
    assert(!DecodeBasicX86(GuestArchitecture::X86, bad_sib).success);
    return 0;
}
