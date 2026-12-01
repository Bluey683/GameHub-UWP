#include "runtime/jit/JitEngine.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

using namespace gamehub::jit;

class FakeBackend final : public IJitBackend {
public:
    bool Compile(GuestArchitecture architecture,
                 std::span<const std::uint8_t> guest_code,
                 std::vector<std::uint8_t>& host_code,
                 std::string& error) override {
        (void)error;
        ++calls;
        host_code.push_back(architecture == GuestArchitecture::X86 ? 0x86 : 0x64);
        host_code.insert(host_code.end(), guest_code.begin(), guest_code.end());
        return true;
    }
    int calls{};
};

int main() {
    constexpr std::array<std::uint8_t, 2> code{0x90, 0xC3};

    // Default policy must refuse JIT before calling any backend.
    auto fake = std::make_shared<FakeBackend>();
    JitEngine disabled({}, fake);
    const auto denied = disabled.CompileBlock(GuestArchitecture::X64, code);
    assert(denied.status == JitStatus::DisabledByPolicy);
    assert(fake->calls == 0);

    // A test-only policy exercises dispatch/cache plumbing. The fake backend
    // does not generate executable code and is never invoked as machine code.
    JitPolicy test_policy;
    test_policy.allow_dynamic_code = true;
    test_policy.max_cache_bytes = 64;
    JitEngine test_engine(test_policy, fake);

    const auto first = test_engine.CompileBlock(GuestArchitecture::X64, code);
    assert(first.status == JitStatus::Success);
    assert(first.block && !first.block->host_code.empty());
    assert(fake->calls == 1);

    const auto second = test_engine.CompileBlock(GuestArchitecture::X64, code);
    assert(second.status == JitStatus::Success);
    assert(second.message == "Cache hit.");
    assert(fake->calls == 1);

    const auto other_arch = test_engine.CompileBlock(GuestArchitecture::X86, code);
    assert(other_arch.status == JitStatus::Success);
    assert(fake->calls == 2);

    test_engine.ClearCache();
    assert(test_engine.CachedBytes() == 0);

    JitPolicy no_x86;
    no_x86.allow_x86 = false;
    no_x86.allow_dynamic_code = true;
    JitEngine x64_only(no_x86, fake);
    const auto rejected = x64_only.CompileBlock(GuestArchitecture::X86, code);
    assert(rejected.status == JitStatus::UnsupportedArchitecture);

    return 0;
}
