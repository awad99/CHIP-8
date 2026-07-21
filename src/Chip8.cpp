#include "Chip8.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
constexpr std::uint16_t FontStart = 0x50;
constexpr std::array<std::uint8_t, 80> FontSet{
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F
};
} // namespace

Chip8::Chip8() : randomEngine_(std::random_device{}()) {
    reset();
}

void Chip8::reset() {
    memory_.fill(0);
    v_.fill(0);
    stack_.fill(0);
    keypad_.fill(0);
    display_.fill(0);

    i_ = 0;
    pc_ = ProgramStart;
    sp_ = 0;
    delayTimer_ = 0;
    soundTimer_ = 0;

    std::copy(FontSet.begin(), FontSet.end(), memory_.begin() + FontStart);
}

void Chip8::loadRom(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        throw std::runtime_error("Could not open ROM: " + path);
    }

    const auto size = file.tellg();
    if (size < 0) {
        throw std::runtime_error("Could not determine ROM size: " + path);
    }

    const auto maxRomSize = static_cast<std::streamsize>(MemorySize - ProgramStart);
    if (size > maxRomSize) {
        throw std::runtime_error("ROM is too large for CHIP-8 memory.");
    }

    file.seekg(0, std::ios::beg);
    file.read(reinterpret_cast<char*>(memory_.data() + ProgramStart), size);
    if (!file) {
        throw std::runtime_error("Failed while reading ROM: " + path);
    }
}

void Chip8::cycle() {
    if (static_cast<std::size_t>(pc_) + 1U >= MemorySize) {
        throw std::runtime_error("Program counter moved outside CHIP-8 memory.");
    }

    const std::uint16_t opcode =
        static_cast<std::uint16_t>(memory_[pc_] << 8U) | memory_[pc_ + 1];
    pc_ += 2;
    execute(opcode);
}

void Chip8::tickTimers() {
    if (delayTimer_ > 0) {
        --delayTimer_;
    }
    if (soundTimer_ > 0) {
        --soundTimer_;
    }
}

void Chip8::setKey(std::uint8_t key, bool pressed) {
    if (key < keypad_.size()) {
        keypad_[key] = pressed ? 1U : 0U;
    }
}

const std::array<std::uint8_t, Chip8::DisplaySize>& Chip8::display() const noexcept {
    return display_;
}

bool Chip8::soundActive() const noexcept {
    return soundTimer_ > 0;
}

void Chip8::execute(std::uint16_t opcode) {
    const std::uint8_t x = static_cast<std::uint8_t>((opcode & 0x0F00U) >> 8U);
    const std::uint8_t y = static_cast<std::uint8_t>((opcode & 0x00F0U) >> 4U);
    const std::uint8_t n = static_cast<std::uint8_t>(opcode & 0x000FU);
    const std::uint8_t kk = static_cast<std::uint8_t>(opcode & 0x00FFU);
    const std::uint16_t nnn = opcode & 0x0FFFU;

    switch (opcode & 0xF000U) {
    case 0x0000U:
        switch (opcode) {
        case 0x00E0U:
            display_.fill(0);
            break;
        case 0x00EEU:
            if (sp_ == 0) {
                throw std::runtime_error("Stack underflow on 00EE.");
            }
            pc_ = stack_[--sp_];
            break;
        default:
            // 0NNN calls an RCA 1802 program and is ignored by modern emulators.
            break;
        }
        break;

    case 0x1000U:
        pc_ = nnn;
        break;

    case 0x2000U:
        if (sp_ >= stack_.size()) {
            throw std::runtime_error("Stack overflow on 2NNN.");
        }
        stack_[sp_++] = pc_;
        pc_ = nnn;
        break;

    case 0x3000U:
        if (v_[x] == kk) {
            pc_ += 2;
        }
        break;

    case 0x4000U:
        if (v_[x] != kk) {
            pc_ += 2;
        }
        break;

    case 0x5000U:
        if (n != 0) {
            invalidOpcode(opcode);
        }
        if (v_[x] == v_[y]) {
            pc_ += 2;
        }
        break;

    case 0x6000U:
        v_[x] = kk;
        break;

    case 0x7000U:
        v_[x] = static_cast<std::uint8_t>(v_[x] + kk);
        break;

    case 0x8000U:
        switch (n) {
        case 0x0:
            v_[x] = v_[y];
            break;
        case 0x1:
            v_[x] |= v_[y];
            break;
        case 0x2:
            v_[x] &= v_[y];
            break;
        case 0x3:
            v_[x] ^= v_[y];
            break;
        case 0x4: {
            const std::uint16_t sum = static_cast<std::uint16_t>(v_[x]) + v_[y];
            v_[0xF] = sum > 0xFFU ? 1U : 0U;
            v_[x] = static_cast<std::uint8_t>(sum & 0xFFU);
            break;
        }
        case 0x5:
            v_[0xF] = v_[x] >= v_[y] ? 1U : 0U;
            v_[x] = static_cast<std::uint8_t>(v_[x] - v_[y]);
            break;
        case 0x6:
            v_[0xF] = v_[x] & 0x01U;
            v_[x] >>= 1U;
            break;
        case 0x7:
            v_[0xF] = v_[y] >= v_[x] ? 1U : 0U;
            v_[x] = static_cast<std::uint8_t>(v_[y] - v_[x]);
            break;
        case 0xE:
            v_[0xF] = (v_[x] & 0x80U) >> 7U;
            v_[x] <<= 1U;
            break;
        default:
            invalidOpcode(opcode);
        }
        break;

    case 0x9000U:
        if (n != 0) {
            invalidOpcode(opcode);
        }
        if (v_[x] != v_[y]) {
            pc_ += 2;
        }
        break;

    case 0xA000U:
        i_ = nnn;
        break;

    case 0xB000U:
        pc_ = static_cast<std::uint16_t>(nnn + v_[0]);
        break;

    case 0xC000U:
        v_[x] = static_cast<std::uint8_t>(randomByte_(randomEngine_)) & kk;
        break;

    case 0xD000U: {
        const std::uint8_t startX = v_[x] % DisplayWidth;
        const std::uint8_t startY = v_[y] % DisplayHeight;
        v_[0xF] = 0;

        for (std::uint8_t row = 0; row < n; ++row) {
            if (i_ + row >= MemorySize) {
                throw std::runtime_error("Sprite read moved outside CHIP-8 memory.");
            }

            const std::uint8_t spriteByte = memory_[i_ + row];
            for (std::uint8_t col = 0; col < 8; ++col) {
                if ((spriteByte & (0x80U >> col)) == 0) {
                    continue;
                }

                const std::size_t px = (startX + col) % DisplayWidth;
                const std::size_t py = (startY + row) % DisplayHeight;
                const std::size_t index = py * DisplayWidth + px;

                if (display_[index] == 1) {
                    v_[0xF] = 1;
                }
                display_[index] ^= 1U;
            }
        }
        break;
    }

    case 0xE000U:
        switch (kk) {
        case 0x9E:
            if (v_[x] < keypad_.size() && keypad_[v_[x]] != 0) {
                pc_ += 2;
            }
            break;
        case 0xA1:
            if (v_[x] >= keypad_.size() || keypad_[v_[x]] == 0) {
                pc_ += 2;
            }
            break;
        default:
            invalidOpcode(opcode);
        }
        break;

    case 0xF000U:
        switch (kk) {
        case 0x07:
            v_[x] = delayTimer_;
            break;
        case 0x0A: {
            const auto pressed = std::find(keypad_.begin(), keypad_.end(), 1U);
            if (pressed == keypad_.end()) {
                pc_ -= 2; // Repeat this instruction until a key is pressed.
            } else {
                v_[x] = static_cast<std::uint8_t>(std::distance(keypad_.begin(), pressed));
            }
            break;
        }
        case 0x15:
            delayTimer_ = v_[x];
            break;
        case 0x18:
            soundTimer_ = v_[x];
            break;
        case 0x1E:
            i_ = static_cast<std::uint16_t>(i_ + v_[x]);
            break;
        case 0x29:
            i_ = static_cast<std::uint16_t>(FontStart + 5U * (v_[x] & 0x0FU));
            break;
        case 0x33:
            if (static_cast<std::size_t>(i_) + 2U >= MemorySize) {
                throw std::runtime_error("BCD write moved outside CHIP-8 memory.");
            }
            memory_[i_] = v_[x] / 100U;
            memory_[i_ + 1] = (v_[x] / 10U) % 10U;
            memory_[i_ + 2] = v_[x] % 10U;
            break;
        case 0x55:
            if (i_ + x >= MemorySize) {
                throw std::runtime_error("Register dump moved outside CHIP-8 memory.");
            }
            for (std::uint8_t reg = 0; reg <= x; ++reg) {
                memory_[i_ + reg] = v_[reg];
            }
            break;
        case 0x65:
            if (i_ + x >= MemorySize) {
                throw std::runtime_error("Register load moved outside CHIP-8 memory.");
            }
            for (std::uint8_t reg = 0; reg <= x; ++reg) {
                v_[reg] = memory_[i_ + reg];
            }
            break;
        default:
            invalidOpcode(opcode);
        }
        break;

    default:
        invalidOpcode(opcode);
    }
}

[[noreturn]] void Chip8::invalidOpcode(std::uint16_t opcode) const {
    std::ostringstream message;
    message << "Unknown CHIP-8 opcode 0x" << std::uppercase << std::hex
            << std::setw(4) << std::setfill('0') << opcode
            << " at address 0x" << std::setw(3)
            << static_cast<unsigned>(pc_ - 2);
    throw std::runtime_error(message.str());
}
