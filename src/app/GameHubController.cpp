#include "app/GameHubController.h"
#include <utility>

namespace gamehub::app {
ControllerResult GameHubController::Start() {
    if (started_) return {ControllerStatus::AlreadyStarted, L"GameHub controller already started."};
    auto result = platform_.Initialize();
    if (!result.Succeeded() && result.status != platform::winrt::WinRtStatus::AlreadyInitialized)
        return {ControllerStatus::WinRtUnavailable, result.message};
    result = platform_.StartCoreWindowEvents([this](const auto& event) { OnCoreWindowEvent(event); });
    if (!result.Succeeded())
        return {ControllerStatus::EventAttachFailed, result.message};
    started_ = true;
    return {ControllerStatus::Ready, L"GameHub CoreWindow input and virtual desktop are ready."};
}
ControllerResult GameHubController::Stop() noexcept {
    if (!started_) return {ControllerStatus::NotStarted, L"GameHub controller is not running."};
    const auto result = platform_.StopCoreWindowEvents();
    started_ = false;
    if (!result.Succeeded()) return {ControllerStatus::EventAttachFailed, result.message};
    return {ControllerStatus::Ready, L"GameHub controller stopped."};
}
void GameHubController::OnCoreWindowEvent(const platform::winrt::CoreWindowEvent& event) {
    using platform::winrt::CoreWindowEventType;
    if (event.type == CoreWindowEventType::PointerMoved ||
        event.type == CoreWindowEventType::PointerPressed ||
        event.type == CoreWindowEventType::PointerReleased) {
        desktop_.MovePointer(event.x, event.y, event.width > 0 ? event.width : 1920.0F,
                             event.height > 0 ? event.height : 1080.0F);
        if (event.type == CoreWindowEventType::PointerPressed && event.is_left_button_pressed)
            (void)inputs_.Bind({InputSource::Mouse, 1, InputAction::MouseClick});
    } else if (event.type == CoreWindowEventType::KeyDown) {
        (void)inputs_.Bind({InputSource::Keyboard, event.virtual_key, InputAction::Confirm});
    } else if (event.type == CoreWindowEventType::Closed) {
        started_ = false;
    }
}
} // namespace gamehub::app
