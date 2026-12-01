#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gamehub::app {
enum class Engine { Unknown, Unreal4, Unreal5, Unity, Mixed };
struct EngineReport { Engine engine{Engine::Unknown}; unsigned confidence{0}; std::vector<std::string> evidence; };
[[nodiscard]] EngineReport DetectEngine(const std::vector<std::string>& package_paths);

enum class ImportStatus { ReadyForExtraction, EmptyArchive, UnsafePath, TooManyEntries, NoExecutable };
struct ImportPlan {
    ImportStatus status{ImportStatus::EmptyArchive};
    std::vector<std::string> executable_candidates;
    std::size_t accepted_entries{0};
};
[[nodiscard]] ImportPlan BuildZipImportPlan(const std::vector<std::string>& entry_paths,
                                             std::size_t max_entries = 10000);

enum class InputSource { Gamepad, Keyboard, Mouse, VirtualPointer };
enum class InputAction { MoveUp, MoveDown, MoveLeft, MoveRight, Confirm, Back,
                         Jump, Fire, Interact, MouseMove, MouseClick };
struct InputBinding { InputSource source{}; std::uint32_t code{0}; InputAction action{}; };
class InputRouter final {
public:
    [[nodiscard]] bool Bind(InputBinding binding);
    [[nodiscard]] std::optional<InputAction> Resolve(InputSource source, std::uint32_t code) const;
    void Clear() noexcept;
private:
    std::vector<InputBinding> bindings_;
};

struct DesktopWindow { std::uint64_t id{0}; std::string title; float x{0}, y{0}, width{640}, height{360}; bool visible{true}; };
class VirtualDesktop final {
public:
    [[nodiscard]] std::uint64_t AddWindow(std::string title, float width, float height);
    [[nodiscard]] bool RemoveWindow(std::uint64_t id);
    [[nodiscard]] bool FocusWindow(std::uint64_t id);
    void MovePointer(float x, float y, float viewport_width, float viewport_height) noexcept;
    [[nodiscard]] float PointerX() const noexcept { return pointer_x_; }
    [[nodiscard]] float PointerY() const noexcept { return pointer_y_; }
    [[nodiscard]] std::optional<std::uint64_t> FocusedWindow() const noexcept { return focused_; }
    [[nodiscard]] const std::vector<DesktopWindow>& Windows() const noexcept { return windows_; }
private:
    std::vector<DesktopWindow> windows_;
    std::uint64_t next_id_{1};
    std::optional<std::uint64_t> focused_;
    float pointer_x_{0}, pointer_y_{0};
};

enum class StoreKind { Steam, Epic };
enum class StoreCapability { MetadataOnly, InstallFlowUnavailable, Unsupported };
[[nodiscard]] StoreCapability QueryStoreCapability(StoreKind store) noexcept;
} // namespace gamehub::app
