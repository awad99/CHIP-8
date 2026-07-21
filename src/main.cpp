#include "Chip8.hpp"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

namespace {
struct AudioState {
    std::atomic<bool> enabled{false};
    double phase = 0.0;
};

void audioCallback(void* userdata, Uint8* stream, int length) {
    auto* state = static_cast<AudioState*>(userdata);
    auto* samples = reinterpret_cast<std::int16_t*>(stream);
    const int sampleCount = length / static_cast<int>(sizeof(std::int16_t));

    constexpr double frequency = 440.0;
    constexpr double sampleRate = 48000.0;
    constexpr std::int16_t amplitude = 3000;

    for (int index = 0; index < sampleCount; ++index) {
        if (state->enabled.load(std::memory_order_relaxed)) {
            samples[index] = std::sin(state->phase * 2.0 * 3.14159265358979323846) >= 0.0
                ? amplitude
                : -amplitude;
            state->phase += frequency / sampleRate;
            if (state->phase >= 1.0) {
                state->phase -= 1.0;
            }
        } else {
            samples[index] = 0;
        }
    }
}

int mapKey(SDL_Keycode key) {
    // Physical keyboard layout:
    // 1 2 3 4      -> CHIP-8: 1 2 3 C
    // Q W E R      ->           4 5 6 D
    // A S D F      ->           7 8 9 E
    // Z X C V      ->           A 0 B F
    switch (key) {
    case SDLK_1: return 0x1;
    case SDLK_2: return 0x2;
    case SDLK_3: return 0x3;
    case SDLK_4: return 0xC;
    case SDLK_q: return 0x4;
    case SDLK_w: return 0x5;
    case SDLK_e: return 0x6;
    case SDLK_r: return 0xD;
    case SDLK_a: return 0x7;
    case SDLK_s: return 0x8;
    case SDLK_d: return 0x9;
    case SDLK_f: return 0xE;
    case SDLK_z: return 0xA;
    case SDLK_x: return 0x0;
    case SDLK_c: return 0xB;
    case SDLK_v: return 0xF;
    default: return -1;
    }
}

int parsePositiveInt(const char* text, const char* name) {
    try {
        const int value = std::stoi(text);
        if (value <= 0) {
            throw std::invalid_argument("non-positive");
        }
        return value;
    } catch (...) {
        throw std::runtime_error(std::string(name) + " must be a positive integer.");
    }
}

void checkSdl(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message + ": " + SDL_GetError());
    }
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 4) {
        std::cerr << "Usage: " << argv[0] << " <rom-file> [scale=12] [cpu-hz=700]\n";
        return 1;
    }

    try {
        const std::string romPath = argv[1];
        const int scale = argc >= 3 ? parsePositiveInt(argv[2], "scale") : 12;
        const int cpuHz = argc >= 4 ? parsePositiveInt(argv[3], "cpu-hz") : 700;

        Chip8 chip8;
        chip8.loadRom(romPath);

        checkSdl(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) == 0,
                 "SDL initialization failed");

        SDL_Window* window = SDL_CreateWindow(
            "CHIP-8 Emulator",
            SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,
            static_cast<int>(Chip8::DisplayWidth) * scale,
            static_cast<int>(Chip8::DisplayHeight) * scale,
            SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
        checkSdl(window != nullptr, "Could not create window");

        SDL_Renderer* renderer = SDL_CreateRenderer(
            window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (renderer == nullptr) {
            renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        }
        checkSdl(renderer != nullptr, "Could not create renderer");

        checkSdl(SDL_RenderSetLogicalSize(
                     renderer,
                     static_cast<int>(Chip8::DisplayWidth),
                     static_cast<int>(Chip8::DisplayHeight)) == 0,
                 "Could not set logical render size");

        SDL_Texture* texture = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_ARGB8888,
            SDL_TEXTUREACCESS_STREAMING,
            static_cast<int>(Chip8::DisplayWidth),
            static_cast<int>(Chip8::DisplayHeight));
        checkSdl(texture != nullptr, "Could not create display texture");

        AudioState audioState;
        SDL_AudioSpec desired{};
        desired.freq = 48000;
        desired.format = AUDIO_S16SYS;
        desired.channels = 1;
        desired.samples = 512;
        desired.callback = audioCallback;
        desired.userdata = &audioState;

        SDL_AudioSpec obtained{};
        SDL_AudioDeviceID audioDevice = SDL_OpenAudioDevice(
            nullptr, 0, &desired, &obtained, 0);
        if (audioDevice != 0) {
            SDL_PauseAudioDevice(audioDevice, 0);
        } else {
            std::cerr << "Warning: audio disabled: " << SDL_GetError() << '\n';
        }

        std::array<std::uint32_t, Chip8::DisplaySize> pixels{};
        bool running = true;

        using Clock = std::chrono::steady_clock;
        const auto cpuPeriod = std::chrono::duration<double>(1.0 / cpuHz);
        const auto timerPeriod = std::chrono::duration<double>(1.0 / 60.0);

        auto previous = Clock::now();
        std::chrono::duration<double> cpuAccumulator{0};
        std::chrono::duration<double> timerAccumulator{0};

        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event) != 0) {
                if (event.type == SDL_QUIT) {
                    running = false;
                } else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                    if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                        running = false;
                    }

                    const int mapped = mapKey(event.key.keysym.sym);
                    if (mapped >= 0) {
                        chip8.setKey(
                            static_cast<std::uint8_t>(mapped),
                            event.type == SDL_KEYDOWN);
                    }
                }
            }

            const auto now = Clock::now();
            const auto elapsed = now - previous;
            previous = now;
            cpuAccumulator += elapsed;
            timerAccumulator += elapsed;

            // Cap work per frame so a suspended process does not execute a huge burst.
            int cyclesThisFrame = 0;
            while (cpuAccumulator >= cpuPeriod && cyclesThisFrame < 100) {
                chip8.cycle();
                cpuAccumulator -= cpuPeriod;
                ++cyclesThisFrame;
            }

            while (timerAccumulator >= timerPeriod) {
                chip8.tickTimers();
                timerAccumulator -= timerPeriod;
            }

            audioState.enabled.store(chip8.soundActive(), std::memory_order_relaxed);

            const auto& display = chip8.display();
            std::transform(display.begin(), display.end(), pixels.begin(),
                           [](std::uint8_t pixel) {
                               return pixel ? 0xFFFFFFFFU : 0xFF000000U;
                           });

            checkSdl(SDL_UpdateTexture(
                         texture,
                         nullptr,
                         pixels.data(),
                         static_cast<int>(Chip8::DisplayWidth * sizeof(std::uint32_t))) == 0,
                     "Could not update display texture");

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        if (audioDevice != 0) {
            SDL_CloseAudioDevice(audioDevice);
        }
        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "Error: " << exception.what() << '\n';
        SDL_Quit();
        return 1;
    }
}
