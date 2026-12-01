#include "runtime/wine/WineGuestModuleLoadCoordinator.h"

#include <cassert>

int main() {
    using namespace gamehub::wine;
    WineGuestModuleLoadCoordinator coordinator;
    GuestModuleLoadInfo info;

    assert(coordinator.BeginLoad("Game.dll", true) ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.AddDependency("game.dll", "KERNELBASE", true) ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.AddDependency("game.dll", "../outside.dll", true) ==
           GuestModuleCoordinatorStatus::InvalidModuleName);
    assert(coordinator.AddDependency("game.dll", "kernel32.dll", false) ==
           GuestModuleCoordinatorStatus::UnauthorizedModule);
    assert(coordinator.CompleteLoad("game.dll") ==
           GuestModuleCoordinatorStatus::InvalidState);

    assert(coordinator.BeginLoad("kernelbase.dll", true) ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.AddDependency("kernelbase.dll", "game.dll", true) ==
           GuestModuleCoordinatorStatus::DependencyCycle);
    assert(coordinator.CompleteLoad("kernelbase.dll") ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.CompleteLoad("game.dll") ==
           GuestModuleCoordinatorStatus::Success);

    assert(coordinator.FindModule("GAME", info));
    assert(info.name == "game.dll");
    assert(info.state == GuestModuleLoadState::Loaded);
    assert(info.dependency_count == 1);
    assert(coordinator.BeginLoad("game.dll", true) ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.ModuleCount() == 2);

    assert(coordinator.BeginLoad("bad.dll", true) ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.FailLoad("bad.dll") ==
           GuestModuleCoordinatorStatus::Success);
    assert(coordinator.BeginLoad("bad.dll", true) ==
           GuestModuleCoordinatorStatus::InvalidState);

    coordinator.Clear();
    assert(coordinator.ModuleCount() == 0);
    return 0;
}
