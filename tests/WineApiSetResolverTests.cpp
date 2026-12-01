#include "runtime/wine/WineApiSetResolver.h"

#include <cassert>
#include <string>

int main() {
    using namespace gamehub::wine;
    WineApiSetResolver resolver;
    assert(IsApiSetContract("api-ms-win-core-file-l1-1-0.dll"));
    assert(IsApiSetContract("EXT-MS-WIN-KERNEL32-TEST.dll"));
    assert(!IsApiSetContract("kernel32.dll"));
    assert(resolver.Add("api-ms-win-core-file-l1-1-0.dll", "KernelBase.dll"));
    std::string host;
    assert(resolver.Resolve("API-MS-WIN-CORE-FILE-L1-1-0.DLL", host));
    assert(host == "KernelBase.dll");
    assert(!resolver.Add("kernel32.dll", "evil.dll"));
    assert(!resolver.Add("api-ms-win-bad.dll", "../outside.dll"));
    assert(!resolver.Resolve("api-ms-win-unknown.dll", host));
    return 0;
}
