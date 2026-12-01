#include "runtime/wine/WineHost.h"

#include <cassert>

int main() {
    using namespace gamehub::wine;

    WineHost host;
    assert(!host.IsInitialized());
    assert(host.Initialize() == WineHostStatus::FeasibilityNotValidated);
    assert(!host.IsInitialized());

    const auto capabilities = host.QueryCapabilities();
    assert(!capabilities.HasValidatedMinimum());

    for (std::size_t i = 0; i < capabilities.features.size(); ++i) {
        assert(capabilities.features[i].feature == static_cast<WineHostFeature>(i));
        assert(capabilities.features[i].support == SupportLevel::Unknown);
    }

    assert(GetFeatureName(WineHostFeature::ExecutableMemory) != nullptr);
    assert(GetSupportLevelName(SupportLevel::Restricted) != nullptr);

    host.Shutdown();
    assert(!host.IsInitialized());
    return 0;
}
