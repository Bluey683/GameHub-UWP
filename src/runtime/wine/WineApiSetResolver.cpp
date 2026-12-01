#include "runtime/wine/WineApiSetResolver.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace gamehub::wine {
namespace {
std::string Normalize(std::string_view value) {
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return result;
}

bool SafeModuleName(std::string_view value) noexcept {
    if (value.empty() || value.size() > 128) return false;
    for (const unsigned char ch : value) {
        if (!(std::isalnum(ch) || ch == '.' || ch == '-' || ch == '_')) return false;
    }
    return value.find("..") == std::string_view::npos;
}

bool StartsWithInsensitive(std::string_view value, std::string_view prefix) noexcept {
    if (value.size() < prefix.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const auto left = static_cast<unsigned char>(value[i]);
        const auto right = static_cast<unsigned char>(prefix[i]);
        if (std::tolower(left) != std::tolower(right)) return false;
    }
    return true;
}
} // namespace

bool IsApiSetContract(std::string_view module_name) noexcept {
    return StartsWithInsensitive(module_name, "api-ms-win-") ||
           StartsWithInsensitive(module_name, "ext-ms-win-");
}

bool WineApiSetResolver::Add(std::string contract, std::string host_module) {
    if (!IsApiSetContract(contract) || !SafeModuleName(host_module) ||
        host_module.find('.') == std::string::npos)
        return false;
    const auto key = Normalize(contract);
    const auto found = std::find_if(entries_.begin(), entries_.end(),
        [&](const Entry& entry) { return entry.contract == key; });
    if (found != entries_.end()) {
        found->host_module = std::move(host_module);
        return true;
    }
    entries_.push_back({key, std::move(host_module)});
    return true;
}

bool WineApiSetResolver::Resolve(std::string_view contract,
                                 std::string& host_module) const {
    host_module.clear();
    if (!IsApiSetContract(contract)) return false;
    const auto key = Normalize(contract);
    const auto found = std::find_if(entries_.begin(), entries_.end(),
        [&](const Entry& entry) { return entry.contract == key; });
    if (found == entries_.end()) return false;
    host_module = found->host_module;
    return true;
}

void WineApiSetResolver::Clear() noexcept { entries_.clear(); }

} // namespace gamehub::wine
