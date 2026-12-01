#include "app/GameHubAppModel.h"
#include <algorithm>
#include <utility>

namespace gamehub::app {

GameHubAppModel::GameHubAppModel()
    : navigation_{
        {AppPage::Home, "Início", "Painel principal do GameHub."},
        {AppPage::Library, "Biblioteca", "Jogos importados e detectados."},
        {AppPage::ImportPortal, "Portal ZIP", "Importação e validação de pacotes ZIP."},
        {AppPage::VirtualDesktop, "Desktop virtual", "Área de janelas e controles dentro do GameHub."},
        {AppPage::Wine, "Wine", "Estado do runtime Windows e compatibilidade PE32/PE64."},
        {AppPage::Steam, "Steam", "Integração da loja Steam."},
        {AppPage::Epic, "Epic Games", "Integração da loja Epic Games."},
        {AppPage::Settings, "Configurações", "Controles, desempenho e preferências."}
    } {}

bool GameHubAppModel::Navigate(AppPage page) noexcept {
    const auto found = std::find_if(navigation_.begin(), navigation_.end(),
        [page](const PageDescriptor& item) { return item.page == page; });
    if (found == navigation_.end()) return false;
    current_page_ = page;
    return true;
}

std::optional<std::uint64_t> GameHubAppModel::AddImportedGame(
    std::string title, std::string package_path,
    const std::vector<std::string>& package_entries) {
    if (title.empty() || package_path.empty()) return std::nullopt;
    const auto plan = BuildZipImportPlan(package_entries);
    if (plan.status != ImportStatus::ReadyForExtraction) return std::nullopt;

    LibraryGame game;
    game.id = next_game_id_++;
    game.title = std::move(title);
    game.package_path = std::move(package_path);
    game.engine = DetectEngine(package_entries);
    game.state = plan.executable_candidates.size() == 1
        ? GameInstallState::Imported : GameInstallState::NeedsExecutableSelection;
    const auto id = game.id;
    library_.push_back(std::move(game));
    selected_game_ = id;
    current_page_ = AppPage::Library;
    return id;
}

bool GameHubAppModel::RemoveGame(std::uint64_t id) {
    const auto found = std::find_if(library_.begin(), library_.end(),
        [id](const LibraryGame& game) { return game.id == id; });
    if (found == library_.end()) return false;
    library_.erase(found);
    if (selected_game_ == id)
        selected_game_ = library_.empty() ? std::nullopt : std::optional<std::uint64_t>{library_.front().id};
    return true;
}

bool GameHubAppModel::SelectGame(std::uint64_t id) noexcept {
    const auto found = std::find_if(library_.begin(), library_.end(),
        [id](const LibraryGame& game) { return game.id == id; });
    if (found == library_.end()) return false;
    selected_game_ = id;
    return true;
}

} // namespace gamehub::app
