#include "pe/PeImage.h"

#include <iomanip>
#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: pe-inspect <file.exe|file.dll>\n";
        return 2;
    }

    const auto result = gamehub::pe::inspect_file(argv[1]);
    if (!result.ok) {
        std::cerr << "PE inspection failed: " << result.error << '\n';
        return 1;
    }

    const auto& image = result.image;
    std::cout << "Format: " << gamehub::pe::format_name(image.format) << '\n'
              << "Machine: " << gamehub::pe::machine_name(image.machine)
              << " (0x" << std::hex << image.machine << std::dec << ")\n"
              << "Sections: " << image.section_count << '\n'
              << "Entry point RVA: 0x" << std::hex << image.entry_point_rva << std::dec << '\n'
              << "Image size: " << image.image_size << " bytes\n"
              << "Subsystem: " << image.subsystem << '\n';

    for (const auto& section : image.sections) {
        std::cout << "  " << section.name
                  << " RVA=0x" << std::hex << section.virtual_address
                  << " raw=0x" << section.raw_offset
                  << " size=0x" << section.raw_size
                  << std::dec << '\n';
    }

    return 0;
}
