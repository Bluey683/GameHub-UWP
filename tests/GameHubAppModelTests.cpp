#include "app/GameHubAppModel.h"
#include <cassert>

int main() {
    using namespace gamehub::app;
    GameHubAppModel app;
    assert(app.CurrentPage() == AppPage::Home);
    assert(app.Navigation().size() == 8);
    assert(app.Navigate(AppPage::ImportPortal));
    assert(app.CurrentPage() == AppPage::ImportPortal);
    assert(!app.Navigate(static_cast<AppPage>(255)));

    const auto id = app.AddImportedGame("Demo Unity", "LocalState/Games/demo.zip",
        {"Demo.exe", "UnityPlayer.dll", "Demo_Data/globalgamemanagers"});
    assert(id.has_value());
    assert(app.CurrentPage() == AppPage::Library);
    assert(app.Library().size() == 1);
    assert(app.SelectedGame() == id);
    assert(app.Library().front().engine.engine == Engine::Unity);
    assert(app.Library().front().state == GameInstallState::Imported);

    assert(!app.AddImportedGame("Unsafe", "bad.zip", {"../escape.exe"}));
    assert(app.Library().size() == 1);
    assert(!app.SelectGame(9999));
    assert(app.RemoveGame(*id));
    assert(!app.SelectedGame().has_value());
    assert(app.Library().empty());
    assert(app.WineStatus() == RuntimeAvailability::ResearchOnly);
    assert(app.SteamStatus() == RuntimeAvailability::NotConnected);
    return 0;
}
