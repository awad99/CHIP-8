#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <string>

class Chip8 {
public:
    static constexpr std::size_t MemorySize = 4096;
    static constexpr std::size_t DisplayWidth = 64;
    static constexpr std::size_t DisplayHeight = 32;
    static constexpr std::size_t DisplaySize = DisplayWidth * DisplayHeight;
    static constexpr std::uint16_t ProgramStart = 0x200;

    Chip8();

    void reset();
    void loadRom(const std::string& path);
    void cycle();
    void tickTimers();

    void setKey(std::uint8_t key, bool pressed);

    [[nodiscard]] const std::array<std::uint8_t, DisplaySize>& display() const noexcept;
    [[nodiscard]] bool soundActive() const noexcept;

private:
    std::array<std::uint8_t, MemorySize> memory_{};
    std::array<std::uint8_t, 16> v_{};
    std::array<std::uint16_t, 16> stack_{};
    std::array<std::uint8_t, 16> keypad_{};
    std::array<std::uint8_t, DisplaySize> display_{};

    std::uint16_t i_ = 0;
    std::uint16_t pc_ = ProgramStart;
    std::uint8_t sp_ = 0;
    std::uint8_t delayTimer_ = 0;
    std::uint8_t soundTimer_ = 0;

    std::mt19937 randomEngine_;
    std::uniform_int_distribution<int> randomByte_{0, 255};

    void execute(std::uint16_t opcode);
    [[noreturn]] void invalidOpcode(std::uint16_t opcode) const;
};
