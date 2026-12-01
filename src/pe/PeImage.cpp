#include "pe/PeImage.h"

#include <fstream>
#include <iterator>
#include <type_traits>
#include <utility>

namespace gamehub::pe {
namespace {

template <typename T>
bool read_le(const std::vector<std::uint8_t>& bytes, std::size_t offset, T& value) {
    static_assert(std::is_integral_v<T>);
    if (offset > bytes.size() || bytes.size() - offset < sizeof(T)) {
        return false;
    }

    std::uint64_t result = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        result |= static_cast<std::uint64_t>(bytes[offset + i]) << (i * 8U);
    }
    value = static_cast<T>(result);
    return true;
}

bool range_ok(std::size_t total, std::size_t offset, std::size_t length) {
    return offset <= total && length <= total - offset;
}

std::string section_name(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    std::string name;
    for (std::size_t i = 0; i < 8 && offset + i < bytes.size(); ++i) {
        const auto ch = bytes[offset + i];
        if (ch == 0) break;
        name.push_back(static_cast<char>(ch));
    }
    return name;
}

ParseResult failure(std::string message) {
    ParseResult result;
    result.error = std::move(message);
    return result;
}

} // namespace

ParseResult inspect_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return failure("Cannot open input file.");

    stream.seekg(0, std::ios::end);
    const auto end = stream.tellg();
    if (end < 0) return failure("Cannot determine file size.");
    if (static_cast<std::uint64_t>(end) > 512ULL * 1024ULL * 1024ULL) {
        return failure("File exceeds the 512 MiB inspection limit.");
    }
    stream.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> bytes(
        std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    if (bytes.size() < 64) return failure("File is too small for a DOS header.");

    std::uint16_t mz{};
    std::uint32_t pe_offset{};
    if (!read_le(bytes, 0, mz) || mz != 0x5A4D) {
        return failure("Missing MZ signature.");
    }
    if (!read_le(bytes, 0x3C, pe_offset)) {
        return failure("Invalid DOS header.");
    }

    const std::size_t coff = pe_offset;
    if (!range_ok(bytes.size(), coff, 24)) {
        return failure("PE/COFF header is outside the file.");
    }

    std::uint32_t signature{};
    std::uint16_t machine{}, section_count{}, optional_size{};
    if (!read_le(bytes, coff, signature) || signature != 0x00004550) {
        return failure("Missing PE signature.");
    }
    if (!read_le(bytes, coff + 4, machine) ||
        !read_le(bytes, coff + 6, section_count) ||
        !read_le(bytes, coff + 20, optional_size)) {
        return failure("Truncated COFF header.");
    }
    if (section_count > 96) return failure("Section count exceeds the PE specification limit.");

    const std::size_t optional = coff + 24;
    if (!range_ok(bytes.size(), optional, optional_size) || optional_size < 70) {
        return failure("Invalid or truncated optional header.");
    }

    std::uint16_t magic{};
    if (!read_le(bytes, optional, magic)) return failure("Missing optional-header magic.");

    ImageInfo image;
    image.machine = machine;
    image.section_count = section_count;

    if (magic == 0x10B) {
        image.format = Format::Pe32;
    } else if (magic == 0x20B) {
        image.format = Format::Pe32Plus;
    } else {
        return failure("Unsupported optional-header format (not PE32 or PE32+).");
    }

    if (!read_le(bytes, optional + 16, image.entry_point_rva) ||
        !read_le(bytes, optional + 56, image.image_size) ||
        !read_le(bytes, optional + 68, image.subsystem)) {
        return failure("Optional header is truncated.");
    }

    const std::size_t section_table = optional + optional_size;
    constexpr std::size_t section_header_size = 40;
    const std::size_t table_size = static_cast<std::size_t>(section_count) * section_header_size;
    if (!range_ok(bytes.size(), section_table, table_size)) {
        return failure("Section table is outside the file.");
    }

    image.sections.reserve(section_count);
    for (std::size_t i = 0; i < section_count; ++i) {
        const std::size_t offset = section_table + i * section_header_size;
        Section section;
        section.name = section_name(bytes, offset);
        if (!read_le(bytes, offset + 8, section.virtual_size) ||
            !read_le(bytes, offset + 12, section.virtual_address) ||
            !read_le(bytes, offset + 16, section.raw_size) ||
            !read_le(bytes, offset + 20, section.raw_offset) ||
            !read_le(bytes, offset + 36, section.characteristics)) {
            return failure("Malformed section header.");
        }

        if (section.raw_size != 0 &&
            !range_ok(bytes.size(), section.raw_offset, section.raw_size)) {
            return failure("Section raw data extends beyond the file.");
        }
        image.sections.push_back(std::move(section));
    }

    ParseResult result;
    result.ok = true;
    result.image = std::move(image);
    return result;
}

const char* format_name(Format format) noexcept {
    return format == Format::Pe32 ? "PE32" : "PE32+ (PE64)";
}

const char* machine_name(std::uint16_t machine) noexcept {
    switch (machine) {
    case 0x014c: return "x86";
    case 0x8664: return "x64";
    case 0x01c0: return "ARM";
    case 0x01c4: return "ARMv7";
    case 0xAA64: return "ARM64";
    default: return "Unknown";
    }
}

} // namespace gamehub::pe
