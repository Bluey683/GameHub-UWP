#include "runtime/wine/WineGuestBootstrap.h"

#include <cassert>
#include <cstdint>
#include <vector>

int main() {
    using namespace gamehub;
    pe::ImageInfo metadata{};
    metadata.format = pe::Format::Pe32;
    metadata.machine = 0x014c;
    metadata.image_size = 0x2000;
    metadata.headers_size = 0x200;
    metadata.entry_point_rva = 0x1000;
    metadata.section_count = 0;
    std::vector<std::uint8_t> file_bytes(0x200);
    wine::GuestBootstrapOptions options{};
    options.guest_image_base = 0x400000;
    options.guest_stack_base = 0x70000000;
    options.guest_stack_size = 0x10000;
    wine::PreparedGuestImage prepared{};
    // On non-Windows hosts the current virtual-memory backend is unavailable;
    // on all hosts this malformed empty-section image must not be reported ready.
    const auto status = wine::WineGuestBootstrap::Prepare(
        metadata, file_bytes, options, prepared);
    assert(status != wine::GuestBootstrapStatus::Success);
    assert(!prepared.ready && prepared.image.base == nullptr);

    metadata.machine = 0x8664; // PE32 with an AMD64 machine is rejected first.
    assert(wine::WineGuestBootstrap::Prepare(
        metadata, file_bytes, options, prepared) ==
        wine::GuestBootstrapStatus::InvalidArchitecture);
    return 0;
}
