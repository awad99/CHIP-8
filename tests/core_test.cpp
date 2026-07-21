#include "Chip8.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

int main() {
    const std::array<std::uint8_t, 10> rom{
        0x60, 0x00, // V0 = 0
        0x61, 0x00, // V1 = 0
        0xA0, 0x50, // I = address of the built-in 0 glyph
        0xD0, 0x15, // draw a 5-byte sprite at V0,V1
        0x12, 0x08  // loop
    };

    const auto romPath = std::filesystem::temp_directory_path() / "chip8_core_test.ch8";
    {
        std::ofstream output(romPath, std::ios::binary);
        output.write(reinterpret_cast<const char*>(rom.data()),
                     static_cast<std::streamsize>(rom.size()));
    }

    Chip8 vm;
    vm.loadRom(romPath.string());
    for (int cycle = 0; cycle < 4; ++cycle) {
        vm.cycle();
    }

    const auto litPixels = std::count(vm.display().begin(), vm.display().end(), 1U);
    std::filesystem::remove(romPath);

    if (litPixels != 14) {
        std::cerr << "Expected 14 lit pixels, got " << litPixels << '\n';
        return 1;
    }

    std::cout << "CHIP-8 core test passed.\n";
    return 0;
}
