#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace gamehub::pe {

enum class Format {
    Pe32,
    Pe32Plus
};

struct Section {
    std::string name;
    std::uint32_t virtual_size{};
    std::uint32_t virtual_address{};
    std::uint32_t raw_size{};
    std::uint32_t raw_offset{};
    std::uint32_t characteristics{};
};

struct ImageInfo {
    Format format{};
    std::uint16_t machine{};
    std::uint16_t section_count{};
    std::uint32_t entry_point_rva{};
    std::uint32_t image_size{};
    std::uint32_t headers_size{};
    std::uint64_t image_base{};
    std::uint32_t export_rva{};
    std::uint32_t export_size{};
    std::uint32_t import_rva{};
    std::uint32_t import_size{};
    std::uint32_t delay_import_rva{};
    std::uint32_t delay_import_size{};
    std::uint32_t tls_rva{};
    std::uint32_t tls_size{};
    std::uint32_t relocation_rva{};
    std::uint32_t relocation_size{};
    std::uint16_t subsystem{};
    std::vector<Section> sections;
};

struct ParseResult {
    bool ok{};
    ImageInfo image;
    std::string error;
};

// Parses PE headers and section metadata only. It never maps or executes the file.
[[nodiscard]] ParseResult inspect_file(const std::filesystem::path& path);

[[nodiscard]] const char* format_name(Format format) noexcept;
[[nodiscard]] const char* machine_name(std::uint16_t machine) noexcept;

} // namespace gamehub::pe
