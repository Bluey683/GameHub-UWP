#include "app/GameHubExperience.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace gamehub::app {
namespace {
std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
bool IsExecutable(const std::string& path) {
    const auto lower = Lower(path);
    return lower.size() >= 4 && (lower.ends_with(".exe") || lower.ends_with(".msi"));
}
bool IsSafeArchivePath(const std::string& path) {
    if (path.empty() || path.front() == '/' || path.front() == '\\') return false;
    if (path.find(':') != std::string::npos || path.find('\\') != std::string::npos) return false;
    std::size_t start = 0;
    while (start <= path.size()) {
        const auto end = path.find('/', start);
        const auto part = path.substr(start, end == std::string::npos ? end : end - start);
        if (part == ".." || part == "." || (part.empty() && end != std::string::npos)) return false;
        if (end == std::string::npos) break;
        if (end + 1 == path.size()) break; // ZIP directory entry ending in '/'.
        start = end + 1;
    }
    return true;
}
}
EngineReport DetectEngine(const std::vector<std::string>& paths) {
    bool ue4 = false, ue5 = false, unity = false;
    EngineReport report;
    for (const auto& item : paths) {
        const auto p = Lower(item);
        if (p.find("ue4") != std::string::npos || p.find("ue4game") != std::string::npos) {
            ue4 = true; report.evidence.push_back(item);
        }
        if (p.find("ue5") != std::string::npos || p.find("unrealengine5") != std::string::npos) {
            ue5 = true; report.evidence.push_back(item);
        }
        if (p.find("unityplayer.dll") != std::string::npos ||
            p.find("gameassembly.dll") != std::string::npos ||
            p.find("_data/") != std::string::npos) {
            unity = true; report.evidence.push_back(item);
        }
    }
    const unsigned matches = static_cast<unsigned>(ue4) + static_cast<unsigned>(ue5) + static_cast<unsigned>(unity);
    if (matches > 1) { report.engine = Engine::Mixed; report.confidence = 40; }
    else if (ue4) { report.engine = Engine::Unreal4; report.confidence = 65; }
    else if (ue5) { report.engine = Engine::Unreal5; report.confidence = 65; }
    else if (unity) { report.engine = Engine::Unity; report.confidence = 80; }
    return report;
}
ImportPlan BuildZipImportPlan(const std::vector<std::string>& paths, std::size_t max_entries) {
    ImportPlan plan;
    if (paths.empty()) return plan;
    if (paths.size() > max_entries) { plan.status = ImportStatus::TooManyEntries; return plan; }
    for (const auto& path : paths) {
        if (!IsSafeArchivePath(path)) { plan.status = ImportStatus::UnsafePath; return plan; }
        ++plan.accepted_entries;
        if (IsExecutable(path)) plan.executable_candidates.push_back(path);
    }
    plan.status = plan.executable_candidates.empty() ? ImportStatus::NoExecutable : ImportStatus::ReadyForExtraction;
    return plan;
}
bool InputRouter::Bind(InputBinding binding) {
    const auto it = std::find_if(bindings_.begin(), bindings_.end(), [&](const auto& b) {
        return b.source == binding.source && b.code == binding.code;
    });
    if (it == bindings_.end()) bindings_.push_back(binding); else *it = binding;
    return true;
}
std::optional<InputAction> InputRouter::Resolve(InputSource source, std::uint32_t code) const {
    const auto it = std::find_if(bindings_.begin(), bindings_.end(), [&](const auto& b) {
        return b.source == source && b.code == code;
    });
    if (it == bindings_.end()) return std::nullopt;
    return it->action;
}
void InputRouter::Clear() noexcept { bindings_.clear(); }
std::uint64_t VirtualDesktop::AddWindow(std::string title, float width, float height) {
    const auto id = next_id_++;
    windows_.push_back({id, std::move(title), 24.0F * static_cast<float>(windows_.size()),
                        24.0F * static_cast<float>(windows_.size()), width, height, true});
    focused_ = id;
    return id;
}
bool VirtualDesktop::RemoveWindow(std::uint64_t id) {
    const auto old = windows_.size();
    std::erase_if(windows_, [id](const auto& w) { return w.id == id; });
    if (old == windows_.size()) return false;
    if (focused_ == id) focused_ = windows_.empty() ? std::nullopt : std::optional<std::uint64_t>{windows_.back().id};
    return true;
}
bool VirtualDesktop::FocusWindow(std::uint64_t id) {
    const auto it = std::find_if(windows_.begin(), windows_.end(), [id](const auto& w) { return w.id == id; });
    if (it == windows_.end() || !it->visible) return false;
    focused_ = id; return true;
}
void VirtualDesktop::MovePointer(float x, float y, float width, float height) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(width) || !std::isfinite(height)) return;
    pointer_x_ = std::clamp(x, 0.0F, std::max(0.0F, width));
    pointer_y_ = std::clamp(y, 0.0F, std::max(0.0F, height));
}
StoreCapability QueryStoreCapability(StoreKind) noexcept {
    // No official store authentication or Xbox UWP install adapter is wired yet.
    return StoreCapability::InstallFlowUnavailable;
}
} // namespace gamehub::app
