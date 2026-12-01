#include "runtime/wine/WinePeImageLoader.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace gamehub::wine {
namespace {
bool RangeFits(std::size_t total, std::size_t offset, std::size_t length) noexcept {
    return offset <= total && length <= total - offset;
}
bool Read16(const std::uint8_t* data, std::size_t size, std::size_t offset,
            std::uint16_t& value) noexcept {
    if (!RangeFits(size, offset, sizeof(value))) return false;
    std::memcpy(&value, data + offset, sizeof(value));
    return true;
}
bool Read32(const std::uint8_t* data, std::size_t size, std::size_t offset,
            std::uint32_t& value) noexcept {
    if (!RangeFits(size, offset, sizeof(value))) return false;
    std::memcpy(&value, data + offset, sizeof(value));
    return true;
}
bool Read64(const std::uint8_t* data, std::size_t size, std::size_t offset,
            std::uint64_t& value) noexcept {
    if (!RangeFits(size, offset, sizeof(value))) return false;
    std::memcpy(&value, data + offset, sizeof(value));
    return true;
}
bool Write32(std::uint8_t* data, std::size_t size, std::size_t offset,
             std::uint32_t value) noexcept {
    if (!RangeFits(size, offset, sizeof(value))) return false;
    std::memcpy(data + offset, &value, sizeof(value));
    return true;
}
bool Write64(std::uint8_t* data, std::size_t size, std::size_t offset,
             std::uint64_t value) noexcept {
    if (!RangeFits(size, offset, sizeof(value))) return false;
    std::memcpy(data + offset, &value, sizeof(value));
    return true;
}
bool ReadCString(const std::uint8_t* data, std::size_t size, std::size_t rva,
                 std::string_view& value) noexcept {
    if (rva >= size) return false;
    std::size_t end = rva;
    while (end < size && data[end] != 0) ++end;
    if (end == size) return false;
    value = std::string_view(reinterpret_cast<const char*>(data + rva), end - rva);
    return !value.empty();
}
}

PeLoadStatus WinePeImageLoader::Load(
    const pe::ImageInfo& metadata,
    const std::vector<std::uint8_t>& file_bytes,
    LoadedPeImage& output) noexcept {
    output = {};
    if (metadata.image_size == 0 || metadata.sections.size() != metadata.section_count ||
        file_bytes.empty())
        return PeLoadStatus::InvalidArgument;
    if (metadata.image_size > MaximumImageSize)
        return PeLoadStatus::ImageTooLarge;
    if (metadata.entry_point_rva >= metadata.image_size)
        return PeLoadStatus::InvalidEntryPoint;
    if (metadata.headers_size == 0 || metadata.headers_size > metadata.image_size ||
        metadata.headers_size > file_bytes.size())
        return PeLoadStatus::InvalidArgument;
    if ((metadata.format == pe::Format::Pe32 && metadata.machine != 0x014c) ||
        (metadata.format == pe::Format::Pe32Plus && metadata.machine != 0x8664))
        return PeLoadStatus::InvalidArgument;
    const auto valid_directory = [&](std::uint32_t rva, std::uint32_t size) {
        return (rva == 0 && size == 0) ||
               (rva != 0 && size != 0 && RangeFits(metadata.image_size, rva, size));
    };
    if (!valid_directory(metadata.import_rva, metadata.import_size) ||
        !valid_directory(metadata.relocation_rva, metadata.relocation_size) ||
        !valid_directory(metadata.delay_import_rva, metadata.delay_import_size) ||
        !valid_directory(metadata.tls_rva, metadata.tls_size))
        return PeLoadStatus::InvalidArgument;

    struct Range { std::size_t begin; std::size_t end; };
    std::vector<Range> ranges;
    try {
        ranges.reserve(metadata.sections.size());
        for (const auto& section : metadata.sections) {
            const std::size_t virtual_size = section.virtual_size != 0
                ? section.virtual_size : section.raw_size;
            const std::size_t mapped_size = (std::max)(virtual_size,
                static_cast<std::size_t>(section.raw_size));
            if (mapped_size == 0) continue;
            const std::size_t begin = section.virtual_address;
            if (!RangeFits(metadata.image_size, begin, mapped_size) ||
                !RangeFits(file_bytes.size(), section.raw_offset, section.raw_size) ||
                (begin < metadata.headers_size && begin + mapped_size > 0))
                return PeLoadStatus::InvalidSection;
            const std::size_t end = begin + mapped_size;
            for (const auto& previous : ranges) {
                if (begin < previous.end && previous.begin < end)
                    return PeLoadStatus::OverlappingSections;
            }
            ranges.push_back({begin, end});
        }
    } catch (...) {
        return PeLoadStatus::AllocationFailed;
    }

    VirtualMemoryStatus memory_status{};
    void* memory = WineVirtualMemory::AllocateReadWrite(metadata.image_size, memory_status);
    if (memory == nullptr) {
        return memory_status == VirtualMemoryStatus::BackendUnavailable
            ? PeLoadStatus::BackendUnavailable : PeLoadStatus::AllocationFailed;
    }
    auto* mapped = static_cast<std::uint8_t*>(memory);
    std::memset(mapped, 0, metadata.image_size);
    std::memcpy(mapped, file_bytes.data(), metadata.headers_size);
    for (const auto& section : metadata.sections) {
        if (section.raw_size == 0) continue;
        std::memcpy(mapped + section.virtual_address,
                    file_bytes.data() + section.raw_offset, section.raw_size);
    }

    output.base = memory;
    output.size = metadata.image_size;
    output.entry_point_rva = metadata.entry_point_rva;
    output.format = metadata.format;
    output.machine = metadata.machine;
    output.preferred_image_base = metadata.image_base;
    output.relocation_rva = metadata.relocation_rva;
    output.relocation_size = metadata.relocation_size;
    output.export_rva = metadata.export_rva;
    output.export_size = metadata.export_size;
    output.import_rva = metadata.import_rva;
    output.import_size = metadata.import_size;
    output.delay_import_rva = metadata.delay_import_rva;
    output.delay_import_size = metadata.delay_import_size;
    output.tls_rva = metadata.tls_rva;
    output.tls_size = metadata.tls_size;
    return PeLoadStatus::Success;
}

PeLoadStatus WinePeImageLoader::ApplyRelocations(
    LoadedPeImage& image, std::uint64_t guest_load_address) noexcept {
    if (image.base == nullptr || image.size == 0)
        return PeLoadStatus::InvalidArgument;
    if (image.format == pe::Format::Pe32 &&
        (guest_load_address > 0xFFFFFFFFULL || image.preferred_image_base > 0xFFFFFFFFULL))
        return PeLoadStatus::AddressOutOfRange;

    const std::uint64_t delta = guest_load_address - image.preferred_image_base;
    if (delta == 0) return PeLoadStatus::Success;
    if (image.relocation_rva == 0 || image.relocation_size == 0)
        return PeLoadStatus::RelocationRequired;
    if (!RangeFits(image.size, image.relocation_rva, image.relocation_size))
        return PeLoadStatus::InvalidRelocationDirectory;

    auto* data = static_cast<std::uint8_t*>(image.base);
    std::size_t cursor = image.relocation_rva;
    const std::size_t directory_end = cursor + image.relocation_size;
    while (cursor < directory_end) {
        std::uint32_t page_rva{}, block_size{};
        if (!Read32(data, image.size, cursor, page_rva) ||
            !Read32(data, image.size, cursor + 4, block_size) ||
            block_size < 8 || (block_size - 8) % 2 != 0 ||
            block_size > directory_end - cursor)
            return PeLoadStatus::InvalidRelocationDirectory;
        const std::size_t entries = (block_size - 8U) / 2U;
        for (std::size_t i = 0; i < entries; ++i) {
            std::uint16_t item{};
            if (!Read16(data, image.size, cursor + 8U + i * 2U, item))
                return PeLoadStatus::InvalidRelocationDirectory;
            const std::uint16_t type = static_cast<std::uint16_t>(item >> 12U);
            const std::uint32_t offset = item & 0x0FFFU;
            if (page_rva > 0xFFFFFFFFU - offset)
                return PeLoadStatus::InvalidRelocationDirectory;
            const std::uint32_t target = page_rva + offset;
            if (type == 0) continue; // IMAGE_REL_BASED_ABSOLUTE padding
            if (image.format == pe::Format::Pe32 && type == 3) {
                std::uint32_t value{};
                if (!Read32(data, image.size, target, value))
                    return PeLoadStatus::InvalidRelocationDirectory;
                value += static_cast<std::uint32_t>(delta);
                if (!Write32(data, image.size, target, value))
                    return PeLoadStatus::InvalidRelocationDirectory;
            } else if (image.format == pe::Format::Pe32Plus && type == 10) {
                std::uint64_t value{};
                if (!Read64(data, image.size, target, value))
                    return PeLoadStatus::InvalidRelocationDirectory;
                value += delta;
                if (!Write64(data, image.size, target, value))
                    return PeLoadStatus::InvalidRelocationDirectory;
            } else {
                return PeLoadStatus::UnsupportedRelocation;
            }
        }
        cursor += block_size;
    }
    return cursor == directory_end ? PeLoadStatus::Success
                                   : PeLoadStatus::InvalidRelocationDirectory;
}

PeLoadStatus WinePeImageLoader::InspectExports(
    const LoadedPeImage& image, std::vector<PeExportSymbol>& exports) noexcept {
    exports.clear();
    if (image.base == nullptr || image.size == 0)
        return PeLoadStatus::InvalidArgument;
    if (image.export_rva == 0 && image.export_size == 0)
        return PeLoadStatus::Success;
    if (image.export_rva == 0 || image.export_size < 40 ||
        !RangeFits(image.size, image.export_rva, image.export_size))
        return PeLoadStatus::InvalidExportDirectory;

    const auto* data = static_cast<const std::uint8_t*>(image.base);
    const std::size_t directory = image.export_rva;
    std::uint32_t ordinal_base{}, function_count{}, name_count{};
    std::uint32_t functions_rva{}, names_rva{}, ordinals_rva{};
    if (!Read32(data, image.size, directory + 16, ordinal_base) ||
        !Read32(data, image.size, directory + 20, function_count) ||
        !Read32(data, image.size, directory + 24, name_count) ||
        !Read32(data, image.size, directory + 28, functions_rva) ||
        !Read32(data, image.size, directory + 32, names_rva) ||
        !Read32(data, image.size, directory + 36, ordinals_rva))
        return PeLoadStatus::InvalidExportDirectory;

    // Counts and arrays are bounded before allocation or iteration.
    if (function_count > image.size / 4U || name_count > image.size / 4U ||
        !RangeFits(image.size, functions_rva, static_cast<std::size_t>(function_count) * 4U) ||
        !RangeFits(image.size, names_rva, static_cast<std::size_t>(name_count) * 4U) ||
        !RangeFits(image.size, ordinals_rva, static_cast<std::size_t>(name_count) * 2U) ||
        ordinal_base > UINT32_MAX - function_count)
        return PeLoadStatus::InvalidExportDirectory;

    try {
        exports.reserve(function_count);
        std::vector<std::vector<std::string_view>> names(function_count);
        for (std::uint32_t i = 0; i < name_count; ++i) {
            std::uint32_t name_rva{};
            std::uint16_t function_index{};
            if (!Read32(data, image.size, names_rva + static_cast<std::size_t>(i) * 4U, name_rva) ||
                !Read16(data, image.size, ordinals_rva + static_cast<std::size_t>(i) * 2U, function_index) ||
                function_index >= function_count)
                return PeLoadStatus::InvalidExportDirectory;
            std::string_view name;
            if (!ReadCString(data, image.size, name_rva, name))
                return PeLoadStatus::InvalidExportDirectory;
            names[function_index].push_back(name);
        }

        const std::size_t export_end = static_cast<std::size_t>(image.export_rva) + image.export_size;
        for (std::uint32_t i = 0; i < function_count; ++i) {
            std::uint32_t function_rva{};
            if (!Read32(data, image.size, functions_rva + static_cast<std::size_t>(i) * 4U,
                        function_rva))
                return PeLoadStatus::InvalidExportDirectory;
            if (function_rva == 0) continue; // Sparse ordinal slot.
            if (function_rva >= image.size)
                return PeLoadStatus::InvalidExportDirectory;

            PeExportSymbol entry{};
            entry.ordinal = ordinal_base + i;
            entry.function_rva = function_rva;
            if (function_rva >= image.export_rva &&
                static_cast<std::size_t>(function_rva) < export_end) {
                entry.forwarded = true;
                if (!ReadCString(data, image.size, function_rva, entry.forwarder) ||
                    entry.forwarder.empty() ||
                    static_cast<std::size_t>(function_rva) >= export_end ||
                    entry.forwarder.size() >= export_end - function_rva)
                    return PeLoadStatus::InvalidExportDirectory;
            }
            if (names[i].empty()) {
                exports.push_back(entry);
            } else {
                for (const auto name : names[i]) {
                    auto named_entry = entry;
                    named_entry.name = name;
                    exports.push_back(named_entry);
                }
            }
        }
    } catch (...) {
        exports.clear();
        return PeLoadStatus::AllocationFailed;
    }
    return PeLoadStatus::Success;
}

PeLoadStatus WinePeImageLoader::ResolveImports(
    LoadedPeImage& image, PeImportResolver resolver, void* context) noexcept {
    if (image.base == nullptr || image.size == 0)
        return PeLoadStatus::InvalidArgument;
    if (image.import_rva == 0 && image.import_size == 0)
        return PeLoadStatus::Success;
    if (resolver == nullptr) return PeLoadStatus::InvalidArgument;
    if (image.import_rva == 0 || image.import_size < 20 ||
        !RangeFits(image.size, image.import_rva, image.import_size))
        return PeLoadStatus::InvalidImportDirectory;

    auto* data = static_cast<std::uint8_t*>(image.base);
    const std::size_t end = image.import_rva + image.import_size;
    std::size_t descriptor = image.import_rva;
    bool terminated = false;
    const bool is64 = image.format == pe::Format::Pe32Plus;
    const std::size_t thunk_width = is64 ? 8U : 4U;

    while (RangeFits(end, descriptor, 20)) {
        std::uint32_t original_thunk{}, name_rva{}, first_thunk{}, timestamp{}, chain{};
        if (!Read32(data, image.size, descriptor, original_thunk) ||
            !Read32(data, image.size, descriptor + 4, timestamp) ||
            !Read32(data, image.size, descriptor + 8, chain) ||
            !Read32(data, image.size, descriptor + 12, name_rva) ||
            !Read32(data, image.size, descriptor + 16, first_thunk))
            return PeLoadStatus::InvalidImportDirectory;
        (void)timestamp; (void)chain;
        if (original_thunk == 0 && name_rva == 0 && first_thunk == 0) {
            terminated = true;
            break;
        }
        std::string_view dll_name;
        if (!ReadCString(data, image.size, name_rva, dll_name) || first_thunk == 0)
            return PeLoadStatus::InvalidImportDirectory;
        const std::uint32_t lookup_rva = original_thunk != 0 ? original_thunk : first_thunk;
        bool thunk_terminated = false;
        const std::size_t max_thunks = image.size / thunk_width;
        for (std::size_t index = 0; index < max_thunks; ++index) {
            const std::size_t lookup = static_cast<std::size_t>(lookup_rva) + index * thunk_width;
            const std::size_t iat = static_cast<std::size_t>(first_thunk) + index * thunk_width;
            std::uint64_t thunk{};
            if (is64) {
                if (!Read64(data, image.size, lookup, thunk) ||
                    !RangeFits(image.size, iat, 8))
                    return PeLoadStatus::InvalidImportDirectory;
            } else {
                std::uint32_t thunk32{};
                if (!Read32(data, image.size, lookup, thunk32) ||
                    !RangeFits(image.size, iat, 4))
                    return PeLoadStatus::InvalidImportDirectory;
                thunk = thunk32;
            }
            if (thunk == 0) { thunk_terminated = true; break; }

            PeImportSymbol symbol{};
            symbol.dll_name = dll_name;
            const std::uint64_t ordinal_flag = is64 ? 0x8000000000000000ULL : 0x80000000ULL;
            if ((thunk & ordinal_flag) != 0) {
                symbol.by_ordinal = true;
                symbol.ordinal = static_cast<std::uint16_t>(thunk & 0xFFFFU);
            } else {
                if (thunk > image.size || !RangeFits(image.size, static_cast<std::size_t>(thunk), 3))
                    return PeLoadStatus::InvalidImportDirectory;
                std::string_view import_name;
                if (!ReadCString(data, image.size, static_cast<std::size_t>(thunk) + 2U, import_name))
                    return PeLoadStatus::InvalidImportDirectory;
                symbol.symbol_name = import_name;
            }

            std::uint64_t address{};
            if (!resolver(context, symbol, address))
                return PeLoadStatus::ImportResolutionFailed;
            if (!is64) {
                if (address > 0xFFFFFFFFULL) return PeLoadStatus::AddressOutOfRange;
                if (!Write32(data, image.size, iat, static_cast<std::uint32_t>(address)))
                    return PeLoadStatus::InvalidImportDirectory;
            } else if (!Write64(data, image.size, iat, address)) {
                return PeLoadStatus::InvalidImportDirectory;
            }
        }
        if (!thunk_terminated) return PeLoadStatus::InvalidImportDirectory;
        descriptor += 20;
    }
    return terminated ? PeLoadStatus::Success : PeLoadStatus::InvalidImportDirectory;
}


PeLoadStatus WinePeImageLoader::ResolveDelayImports(
    LoadedPeImage& image, PeImportResolver resolver, void* context) noexcept {
    if (image.base == nullptr || image.size == 0)
        return PeLoadStatus::InvalidArgument;
    if (image.delay_import_rva == 0 && image.delay_import_size == 0)
        return PeLoadStatus::Success;
    if (resolver == nullptr) return PeLoadStatus::InvalidArgument;
    if (image.delay_import_rva == 0 || image.delay_import_size < 32 ||
        !RangeFits(image.size, image.delay_import_rva, image.delay_import_size))
        return PeLoadStatus::InvalidImportDirectory;

    auto* data = static_cast<std::uint8_t*>(image.base);
    const std::size_t end = image.delay_import_rva + image.delay_import_size;
    std::size_t descriptor = image.delay_import_rva;
    const bool is64 = image.format == pe::Format::Pe32Plus;
    const std::size_t width = is64 ? 8U : 4U;
    bool terminated = false;

    while (RangeFits(end, descriptor, 32)) {
        std::uint32_t attributes{}, name_rva{}, module_handle_rva{}, iat_rva{};
        std::uint32_t int_rva{}, bound_iat{}, unload_iat{}, timestamp{};
        if (!Read32(data, image.size, descriptor, attributes) ||
            !Read32(data, image.size, descriptor + 4, name_rva) ||
            !Read32(data, image.size, descriptor + 8, module_handle_rva) ||
            !Read32(data, image.size, descriptor + 12, iat_rva) ||
            !Read32(data, image.size, descriptor + 16, int_rva) ||
            !Read32(data, image.size, descriptor + 20, bound_iat) ||
            !Read32(data, image.size, descriptor + 24, unload_iat) ||
            !Read32(data, image.size, descriptor + 28, timestamp))
            return PeLoadStatus::InvalidImportDirectory;
        (void)module_handle_rva; (void)bound_iat; (void)unload_iat; (void)timestamp;

        if (attributes == 0 && name_rva == 0 && iat_rva == 0 && int_rva == 0) {
            terminated = true;
            break;
        }
        // Only RVA-based delay descriptors are supported. VA-based descriptors
        // require architecture-specific conversion and are rejected fail-closed.
        if ((attributes & 1U) == 0 || (attributes & ~1U) != 0 ||
            name_rva == 0 || iat_rva == 0)
            return PeLoadStatus::InvalidImportDirectory;

        std::string_view dll_name;
        if (!ReadCString(data, image.size, name_rva, dll_name))
            return PeLoadStatus::InvalidImportDirectory;
        const std::uint32_t lookup_rva = int_rva != 0 ? int_rva : iat_rva;
        bool thunk_terminated = false;
        const std::size_t max_thunks = image.size / width;
        for (std::size_t index = 0; index < max_thunks; ++index) {
            const std::size_t lookup = static_cast<std::size_t>(lookup_rva) + index * width;
            const std::size_t iat = static_cast<std::size_t>(iat_rva) + index * width;
            std::uint64_t thunk{};
            if (is64) {
                if (!Read64(data, image.size, lookup, thunk) || !RangeFits(image.size, iat, 8))
                    return PeLoadStatus::InvalidImportDirectory;
            } else {
                std::uint32_t value{};
                if (!Read32(data, image.size, lookup, value) || !RangeFits(image.size, iat, 4))
                    return PeLoadStatus::InvalidImportDirectory;
                thunk = value;
            }
            if (thunk == 0) { thunk_terminated = true; break; }

            PeImportSymbol symbol{};
            symbol.dll_name = dll_name;
            const std::uint64_t ordinal_flag = is64 ? 0x8000000000000000ULL : 0x80000000ULL;
            if ((thunk & ordinal_flag) != 0) {
                symbol.by_ordinal = true;
                symbol.ordinal = static_cast<std::uint16_t>(thunk & 0xFFFFU);
            } else {
                if (thunk > image.size ||
                    !RangeFits(image.size, static_cast<std::size_t>(thunk), 3))
                    return PeLoadStatus::InvalidImportDirectory;
                std::string_view symbol_name;
                if (!ReadCString(data, image.size, static_cast<std::size_t>(thunk) + 2U,
                                 symbol_name))
                    return PeLoadStatus::InvalidImportDirectory;
                symbol.symbol_name = symbol_name;
            }
            std::uint64_t address{};
            if (!resolver(context, symbol, address))
                return PeLoadStatus::ImportResolutionFailed;
            if (!is64) {
                if (address > 0xFFFFFFFFULL ||
                    !Write32(data, image.size, iat, static_cast<std::uint32_t>(address)))
                    return PeLoadStatus::AddressOutOfRange;
            } else if (!Write64(data, image.size, iat, address)) {
                return PeLoadStatus::InvalidImportDirectory;
            }
        }
        if (!thunk_terminated) return PeLoadStatus::InvalidImportDirectory;
        descriptor += 32;
    }
    return terminated ? PeLoadStatus::Success : PeLoadStatus::InvalidImportDirectory;
}


PeLoadStatus WinePeImageLoader::InspectTlsCallbacks(
    const LoadedPeImage& image, std::uint64_t guest_image_base,
    std::vector<std::uint64_t>& callback_addresses) noexcept {
    callback_addresses.clear();
    if (image.base == nullptr || image.size == 0)
        return PeLoadStatus::InvalidArgument;
    if (image.tls_rva == 0 && image.tls_size == 0)
        return PeLoadStatus::Success;

    const bool is64 = image.format == pe::Format::Pe32Plus;
    const std::size_t directory_size = is64 ? 40U : 24U;
    if (image.tls_rva == 0 || image.tls_size < directory_size ||
        !RangeFits(image.size, image.tls_rva, directory_size))
        return PeLoadStatus::InvalidImportDirectory;

    const auto* data = static_cast<const std::uint8_t*>(image.base);
    const std::size_t callbacks_offset = static_cast<std::size_t>(image.tls_rva) +
                                         (is64 ? 24U : 12U);
    std::uint64_t callbacks_va{};
    if (is64) {
        if (!Read64(data, image.size, callbacks_offset, callbacks_va))
            return PeLoadStatus::InvalidImportDirectory;
    } else {
        std::uint32_t value{};
        if (!Read32(data, image.size, callbacks_offset, value))
            return PeLoadStatus::InvalidImportDirectory;
        callbacks_va = value;
    }
    if (callbacks_va == 0) return PeLoadStatus::Success;
    if (callbacks_va < guest_image_base)
        return PeLoadStatus::InvalidImportDirectory;
    const std::uint64_t callbacks_rva64 = callbacks_va - guest_image_base;
    if (callbacks_rva64 >= image.size)
        return PeLoadStatus::InvalidImportDirectory;

    const std::size_t width = is64 ? 8U : 4U;
    const std::size_t callbacks_rva = static_cast<std::size_t>(callbacks_rva64);
    constexpr std::size_t MaximumTlsCallbacks = 1024;
    try {
        callback_addresses.reserve(8);
        for (std::size_t i = 0; i < MaximumTlsCallbacks; ++i) {
            const std::size_t offset = callbacks_rva + i * width;
            std::uint64_t callback_va{};
            if (is64) {
                if (!Read64(data, image.size, offset, callback_va))
                    return PeLoadStatus::InvalidImportDirectory;
            } else {
                std::uint32_t value{};
                if (!Read32(data, image.size, offset, value))
                    return PeLoadStatus::InvalidImportDirectory;
                callback_va = value;
            }
            if (callback_va == 0) return PeLoadStatus::Success;
            if (callback_va < guest_image_base ||
                callback_va - guest_image_base >= image.size)
                return PeLoadStatus::InvalidImportDirectory;
            callback_addresses.push_back(callback_va);
        }
    } catch (...) {
        callback_addresses.clear();
        return PeLoadStatus::AllocationFailed;
    }
    callback_addresses.clear();
    return PeLoadStatus::InvalidImportDirectory; // Missing bounded terminator.
}

VirtualMemoryStatus WinePeImageLoader::Unload(LoadedPeImage& image) noexcept {
    if (image.base == nullptr) return VirtualMemoryStatus::InvalidAddress;
    const auto status = WineVirtualMemory::Release(image.base);
    if (status == VirtualMemoryStatus::Success) image = {};
    return status;
}

const char* GetPeLoadStatusName(PeLoadStatus status) noexcept {
    switch (status) {
    case PeLoadStatus::Success: return "success";
    case PeLoadStatus::InvalidArgument: return "invalid-argument";
    case PeLoadStatus::ImageTooLarge: return "image-too-large";
    case PeLoadStatus::InvalidEntryPoint: return "invalid-entry-point";
    case PeLoadStatus::InvalidSection: return "invalid-section";
    case PeLoadStatus::OverlappingSections: return "overlapping-sections";
    case PeLoadStatus::AllocationFailed: return "allocation-failed";
    case PeLoadStatus::BackendUnavailable: return "backend-unavailable";
    case PeLoadStatus::InvalidRelocationDirectory: return "invalid-relocation-directory";
    case PeLoadStatus::UnsupportedRelocation: return "unsupported-relocation";
    case PeLoadStatus::RelocationRequired: return "relocation-required";
    case PeLoadStatus::InvalidImportDirectory: return "invalid-import-directory";
    case PeLoadStatus::InvalidExportDirectory: return "invalid-export-directory";
    case PeLoadStatus::ImportResolutionFailed: return "import-resolution-failed";
    case PeLoadStatus::AddressOutOfRange: return "address-out-of-range";
    }
    return "unknown";
}
} // namespace gamehub::wine
