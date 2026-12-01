#include "runtime/jit/X64Emitter.h"
#include <array>
#include <cassert>
#include <cstdint>
using namespace gamehub::jit;
int main() {
    constexpr std::array<std::uint8_t, 9> guest{0xB8,0x78,0x56,0x34,0x12,0x31,0xC0,0x90,0xC3};
    const auto translated = TranslateBasicToX64(GuestArchitecture::X86, guest);
    constexpr std::array<std::uint8_t, 9> expected{0xB8,0x78,0x56,0x34,0x12,0x31,0xC0,0x90,0xC3};
    assert(translated.success && translated.machine_code.size() == expected.size());
    for (std::size_t i=0;i<expected.size();++i) assert(translated.machine_code[i] == expected[i]);
    constexpr std::array<std::uint8_t, 10> guest64{0x49,0xB8,0x88,0x77,0x66,0x55,0x44,0x33,0x22,0x11};
    const auto translated64 = TranslateBasicToX64(GuestArchitecture::X64, guest64);
    assert(translated64.success && translated64.machine_code.size() == guest64.size());
    for (std::size_t i=0;i<guest64.size();++i) assert(translated64.machine_code[i] == guest64[i]);
    constexpr std::array<std::uint8_t, 3> add32{0x01,0xD8,0xC3}; // add eax, ebx; ret
    const auto add = TranslateBasicToX64(GuestArchitecture::X86, add32);
    assert(add.success && add.machine_code.size() == add32.size());
    for (std::size_t i=0;i<add32.size();++i) assert(add.machine_code[i] == add32[i]);
    constexpr std::array<std::uint8_t, 4> add64{0x49,0x01,0xD8,0xC3}; // add r8, rbx; ret
    const auto addx64 = TranslateBasicToX64(GuestArchitecture::X64, add64);
    assert(addx64.success && addx64.machine_code[0] == 0x49);
    constexpr std::array<std::uint8_t, 2> branch{0xEB,0x00};
    assert(!TranslateBasicToX64(GuestArchitecture::X86, branch).success);
    constexpr std::array<std::uint8_t, 2> memop{0x8B,0x00};
    assert(!TranslateBasicToX64(GuestArchitecture::X86, memop).success);
    return 0;
}
