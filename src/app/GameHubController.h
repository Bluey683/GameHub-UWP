#pragma once
#include "app/GameHubExperience.h"
#include "platform/winrt/WinRtPlatform.h"
#include <cstdint>
#include <string>

namespace gamehub::app {
enum class ControllerStatus { Ready, WinRtUnavailable, AlreadyStarted, NotStarted, EventAttachFailed };
struct ControllerResult { ControllerStatus status{ControllerStatus::WinRtUnavailable}; std::wstring message; };
class GameHubController final {
public:
    GameHubController() = default;
    GameHubController(const GameHubController&) = delete;
    GameHubController& operator=(const GameHubController&) = delete;
    [[nodiscard]] ControllerResult Start();
    [[nodiscard]] ControllerResult Stop() noexcept;
    [[nodiscard]] bool IsStarted() const noexcept { return started_; }
    [[nodiscard]] const VirtualDesktop& Desktop() const noexcept { return desktop_; }
    [[nodiscard]] const InputRouter& Inputs() const noexcept { return inputs_; }
private:
    void OnCoreWindowEvent(const platform::winrt::CoreWindowEvent& event);
    platform::winrt::WinRtPlatform platform_;
    VirtualDesktop desktop_;
    InputRouter inputs_;
    bool started_{false};
};
} // namespace gamehub::app
