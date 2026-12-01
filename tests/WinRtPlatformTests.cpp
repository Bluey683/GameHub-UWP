#include "platform/winrt/WinRtPlatform.h"

#include <cassert>

int main() {
    using namespace gamehub::platform::winrt;
    WinRtPlatform platform;
    WinRtPackageInfo package;
    WinRtApplicationDataPaths paths;

    const auto package_status = platform.GetPackageInfo(package);
    assert(package_status.status == WinRtStatus::NotInitialized);
    const auto paths_status = platform.GetApplicationDataPaths(paths);
    assert(paths_status.status == WinRtStatus::NotInitialized);

    const auto initialized = platform.Initialize();
    if (initialized.status == WinRtStatus::BackendUnavailable) {
        assert(platform.GetPackageInfo(package).status == WinRtStatus::NotInitialized);
        return 0;
    }
    assert(initialized.Succeeded());
    const auto identity = platform.GetPackageInfo(package);
    const auto data_paths = platform.GetApplicationDataPaths(paths);
#if !defined(GAMEHUB_HAS_CPPWINRT)
    assert(identity.status == WinRtStatus::BackendUnavailable);
    assert(data_paths.status == WinRtStatus::BackendUnavailable);
#else
    assert(identity.Succeeded());
    assert(data_paths.Succeeded());
    assert(!paths.local_folder.empty());
    assert(!paths.temporary_folder.empty());
#endif
    assert(platform.Shutdown().Succeeded());
    return 0;
}
