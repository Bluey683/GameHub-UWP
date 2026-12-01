#include "runtime/wine/WineExceptionBoundary.h"

#include <cassert>
#include <stdexcept>

int main() {
    using namespace gamehub::wine;

    WineExceptionInfo info;
    assert(WineExceptionBoundary::Run([] {}, info) ==
           WineExceptionStatus::Success);
    assert(info.kind == WineExceptionKind::None);

    assert(WineExceptionBoundary::Run({}, info) ==
           WineExceptionStatus::InvalidCallback);
    assert(info.kind == WineExceptionKind::CallbackMissing);

    assert(WineExceptionBoundary::Run([] {
        throw std::runtime_error("expected test exception");
    }, info) == WineExceptionStatus::ExceptionCaught);
    assert(info.kind == WineExceptionKind::CppStandard);
    assert(info.message == "expected test exception");

    assert(WineExceptionBoundary::Run([] {
        throw 42;
    }, info) == WineExceptionStatus::ExceptionCaught);
    assert(info.kind == WineExceptionKind::CppUnknown);

    const auto win32 = WineExceptionBoundary::FromWin32Error(5);
    assert(win32.kind == WineExceptionKind::Win32Error);
    assert(win32.native_code == 5);

    const auto hr = WineExceptionBoundary::FromHResult(
        static_cast<std::int32_t>(0x80004005U));
    assert(hr.kind == WineExceptionKind::HResult);
    assert(hr.native_code == 0x80004005U);

    assert(GetWineExceptionStatusName(WineExceptionStatus::Success) != nullptr);
    return 0;
}
