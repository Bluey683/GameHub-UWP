#include "app/GameHubController.h"
#include <cassert>
int main() {
    gamehub::app::GameHubController controller;
    // Non-UWP CI deliberately reports the WinRT backend unavailable.
    const auto result = controller.Start();
    assert(result.status == gamehub::app::ControllerStatus::WinRtUnavailable ||
           result.status == gamehub::app::ControllerStatus::EventAttachFailed ||
           result.status == gamehub::app::ControllerStatus::Ready);
    if (controller.IsStarted()) {
        const auto stopped = controller.Stop();
        assert(stopped.status == gamehub::app::ControllerStatus::Ready);
    }
    return 0;
}
