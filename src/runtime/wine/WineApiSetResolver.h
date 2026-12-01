#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <string_view>
#include <vector>

namespace gamehub::wine {

// Explicit, application-supplied API-set contract map. This is not the
// undocumented Windows API-set namespace parser and has no implicit aliases.
class WineApiSetResolver final {
public:
    [[nodiscard]] bool Add(std::string contract, std::string host_module);
    [[nodiscard]] bool Resolve(std::string_view contract, std::string& host_module) const;
    void Clear() noexcept;
    [[nodiscard]] std::size_t Size() const noexcept { return entries_.size(); }

private:
    struct Entry { std::string contract; std::string host_module; };
    std::vector<Entry> entries_;
};

[[nodiscard]] bool IsApiSetContract(std::string_view module_name) noexcept;

} // namespace gamehub::wine
