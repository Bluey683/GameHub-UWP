#include "runtime/wine/WineModuleLoader.h"

#include <cassert>

int main() {
    using namespace gamehub::wine;

    assert(WineModuleLoader::IsValidDllName(L"kernel32.dll"));
    assert(WineModuleLoader::IsValidDllName(L"GameHubRuntime.dll"));
    assert(!WineModuleLoader::IsValidDllName(L""));
    assert(!WineModuleLoader::IsValidDllName(L"kernel32"));
    assert(!WineModuleLoader::IsValidDllName(L"../evil.dll"));
    assert(!WineModuleLoader::IsValidDllName(L"C:\\evil.dll"));
    assert(!WineModuleLoader::IsValidDllName(L"folder\\evil.dll"));

    assert(WineModuleLoader::IsValidSymbolName("CreateFileW"));
    assert(!WineModuleLoader::IsValidSymbolName(nullptr));
    assert(!WineModuleLoader::IsValidSymbolName(""));

    WineModuleLoader loader;
    WineModuleStatus status = WineModuleStatus::Success;
    assert(loader.LoadPackaged(L"../untrusted.dll", status) == 0);
    assert(status == WineModuleStatus::InvalidName);
    assert(loader.GetSymbol(1, "EntryPoint", status) == nullptr);
    assert(status == (WineModuleLoader::IsBackendAvailable()
        ? WineModuleStatus::InvalidHandle
        : WineModuleStatus::BackendUnavailable));
    assert(loader.Unload(1) == (WineModuleLoader::IsBackendAvailable()
        ? WineModuleStatus::InvalidHandle
        : WineModuleStatus::BackendUnavailable));

    assert(GetWineModuleStatusName(WineModuleStatus::Success) != nullptr);
    return 0;
}
