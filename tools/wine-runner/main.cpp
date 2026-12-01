#include "pe/PeImage.h"
#include "runtime/wine/WineHost.h"

#include <filesystem>
#include <iostream>
#include <string_view>

namespace {
void PrintUsage() {
    std::cout
        << "GameHub Wine Runtime bootstrap " << "0.1.0\n"
        << "Usage:\n"
        << "  gamehub-wine --version\n"
        << "  gamehub-wine --help\n"
        << "  gamehub-wine --inspect <Windows-EXE-or-DLL>\n"
        << "  gamehub-wine --launch  <Windows-EXE>\n";
}

int Inspect(const std::filesystem::path& path, bool request_launch) {
    const auto parsed = gamehub::pe::inspect_file(path);
    if (!parsed.ok) {
        std::cerr << "[Wine] PE inspection failed: " << parsed.error << '\n';
        return 2;
    }

    const auto& image = parsed.image;
    std::cout << "[Wine] Image: " << path.string() << '\n'
              << "[Wine] Format: " << gamehub::pe::format_name(image.format) << '\n'
              << "[Wine] Machine: " << gamehub::pe::machine_name(image.machine)
              << " (0x" << std::hex << image.machine << std::dec << ")\n"
              << "[Wine] Image base: 0x" << std::hex << image.image_base << std::dec << '\n'
              << "[Wine] Image size: " << image.image_size << " bytes\n"
              << "[Wine] Entry point RVA: 0x" << std::hex << image.entry_point_rva
              << std::dec << '\n'
              << "[Wine] Sections: " << image.sections.size() << '\n';

    if (!request_launch) {
        std::cout << "[Wine] Inspection completed. No guest code was executed.\n";
        return 0;
    }

    std::cerr
        << "[Wine] Launch unavailable: PE mapping and metadata are present, "
        << "but the Xbox/UWP guest CPU execution backend and audited Win32 "
        << "API bridge are not implemented yet.\n";
    return 5;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--version") {
        std::cout << "GameHub Wine Runtime bootstrap 0.1.0\n";
        return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        PrintUsage();
        return 0;
    }
    if (argc == 3 && std::string_view(argv[1]) == "--inspect") {
        return Inspect(std::filesystem::path(argv[2]), false);
    }
    if (argc == 3 && std::string_view(argv[1]) == "--launch") {
        return Inspect(std::filesystem::path(argv[2]), true);
    }

    PrintUsage();
    return 1;
}
