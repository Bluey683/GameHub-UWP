#pragma once

#include "app/GameHubExperience.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gamehub::app {

enum class AppPage { Home, Library, ImportPortal, VirtualDesktop, Wine, Steam, Epic, Settings };
enum class RuntimeAvailability { NotConnected, ResearchOnly, Ready, BlockedByPlatform };
enum class GameInstallState { Imported, NeedsExecutableSelection, ReadyToLaunch, LaunchUnavailable };

struct LibraryGame {
    std::uint64_t id{0};
    std::string title;
    std::string package_path;
    EngineReport engine;
    GameInstallState state{GameInstallState::Imported};
};

struct PageDescriptor {
    AppPage page{AppPage::Home};
    const char* title{""};
    const char* description{""};
};

class GameHubAppModel final {
public:
    GameHubAppModel();

    [[nodiscard]] bool Navigate(AppPage page) noexcept;
    [[nodiscard]] AppPage CurrentPage() const noexcept { return current_page_; }
    [[nodiscard]] const std::vector<PageDescriptor>& Navigation() const noexcept { return navigation_; }

    [[nodiscard]] std::optional<std::uint64_t> AddImportedGame(
        std::string title, std::string package_path,
        const std::vector<std::string>& package_entries);
    [[nodiscard]] bool RemoveGame(std::uint64_t id);
    [[nodiscard]] bool SelectGame(std::uint64_t id) noexcept;
    [[nodiscard]] std::optional<std::uint64_t> SelectedGame() const noexcept { return selected_game_; }
    [[nodiscard]] const std::vector<LibraryGame>& Library() const noexcept { return library_; }

    [[nodiscard]] RuntimeAvailability WineStatus() const noexcept { return wine_status_; }
    [[nodiscard]] RuntimeAvailability SteamStatus() const noexcept { return steam_status_; }
    [[nodiscard]] RuntimeAvailability EpicStatus() const noexcept { return epic_status_; }

private:
    std::vector<PageDescriptor> navigation_;
    std::vector<LibraryGame> library_;
    AppPage current_page_{AppPage::Home};
    std::optional<std::uint64_t> selected_game_;
    std::uint64_t next_game_id_{1};
    RuntimeAvailability wine_status_{RuntimeAvailability::ResearchOnly};
    RuntimeAvailability steam_status_{RuntimeAvailability::NotConnected};
    RuntimeAvailability epic_status_{RuntimeAvailability::NotConnected};
};

} // namespace gamehub::app
