# CHIP-8 Emulator in C++

A compact CHIP-8 emulator written in C++17 with SDL2 for graphics, keyboard input, and sound.

## Features

- 4 KB memory, 16 registers, stack, timers, keypad, and 64x32 display
- Standard CHIP-8 instruction set
- ROM loading from the command line
- 60 Hz delay/sound timers
- Configurable CPU speed
- SDL2 window, input, and square-wave beep

## Requirements

- CMake 3.16+
- A C++17 compiler
- SDL2 development package

### Ubuntu / Debian

```bash
sudo apt update
sudo apt install build-essential cmake libsdl2-dev
```

### macOS with Homebrew

```bash
brew install cmake sdl2
```

### Windows

Install SDL2 through vcpkg, then configure CMake with the vcpkg toolchain:

```powershell
vcpkg install sdl2:x64-windows
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

## Build

```bash
cmake -S . -B build
cmake --build build
```

To build and run the core test without SDL2:

```bash
cmake -S . -B build-core -DCHIP8_BUILD_APP=OFF -DCHIP8_BUILD_TESTS=ON
cmake --build build-core
ctest --test-dir build-core --output-on-failure
```

## Run

Linux/macOS:

```bash
./build/chip8 path/to/game.ch8
```

Windows (multi-config generators):

```powershell
.\build\Release\chip8.exe path\to\game.ch8
```

Optional arguments:

```bash
chip8 <rom-file> [scale=12] [cpu-hz=700]
```

Example:

```bash
./build/chip8 games/PONG.ch8 14 700
```

## Keyboard mapping

```text
Computer keyboard       CHIP-8 keypad
1 2 3 4                 1 2 3 C
Q W E R                 4 5 6 D
A S D F                 7 8 9 E
Z X C V                 A 0 B F
```

Press `Esc` to exit.

## Compatibility note

CHIP-8 programs can depend on interpreter “quirks.” This implementation uses the common modern behavior where `8XY6` and `8XYE` shift `VX`, and `FX55`/`FX65` do not increment `I`. Some older ROMs may require changing those behaviors.
"# CHIP-8" 
