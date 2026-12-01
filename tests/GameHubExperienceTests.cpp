#include "app/GameHubExperience.h"
#include <cassert>
using namespace gamehub::app;
int main() {
    const auto unity = DetectEngine({"Game_Data/Managed/UnityPlayer.dll"});
    assert(unity.engine == Engine::Unity);
    const auto ue5 = DetectEngine({"Engine/Binaries/Win64/UE5Game.exe"});
    assert(ue5.engine == Engine::Unreal5);
    const auto mixed = DetectEngine({"UE4Game.exe", "UnityPlayer.dll"});
    assert(mixed.engine == Engine::Mixed);
    const auto safe = BuildZipImportPlan({"Game/Game.exe", "Game/data.bin"});
    assert(safe.status == ImportStatus::ReadyForExtraction && safe.executable_candidates.size() == 1);
    assert(BuildZipImportPlan({"../escape.exe"}).status == ImportStatus::UnsafePath);
    InputRouter input;
    assert(input.Bind({InputSource::Gamepad, 0x1001, InputAction::Jump}));
    assert(input.Resolve(InputSource::Gamepad, 0x1001) == InputAction::Jump);
    VirtualDesktop desktop;
    const auto window = desktop.AddWindow("Library", 800, 600);
    assert(desktop.FocusWindow(window));
    desktop.MovePointer(900, -5, 1280, 720);
    assert(desktop.PointerX() == 900 && desktop.PointerY() == 0);
    assert(desktop.RemoveWindow(window));
    assert(QueryStoreCapability(StoreKind::Steam) == StoreCapability::InstallFlowUnavailable);
    return 0;
}
