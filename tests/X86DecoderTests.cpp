#include "runtime/jit/X86Decoder.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace gamehub::jit;

int main() {
    constexpr std::array<std::uint8_t, 4> basic{0x90, 0x31, 0xC0, 0xC3};
    const auto decoded = DecodeBasicX86(GuestArchitecture::X86, basic);
    assert(decoded.success);
    assert(decoded.instructions.size() == 3);
    assert(decoded.instructions[0].opcode == X86Opcode::Nop);
    assert(decoded.instructions[1].opcode == X86Opcode::XorEaxEax);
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

    constexpr std::array<std::uint8_t, 2> truncated{0xB8, 0x01};
    assert(!DecodeBasicX86(GuestArchitecture::X86, truncated).success);

    constexpr std::array<std::uint8_t, 1> unsupported{0xE8};
    assert(!DecodeBasicX86(GuestArchitecture::X64, unsupported).success);
    return 0;
}
