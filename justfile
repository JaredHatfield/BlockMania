py := ".venv/bin/python"
zig := py + " -m ziglang"
rom := "rom/BlockMania.gba"

default:
    @just --list

# Create the local virtual environment and install build dependencies
sdk-install:
    python3 -m venv .venv
    .venv/bin/pip install -r requirements.txt

# Generate pixel art, font, palette assets
assets:
    mkdir -p build
    {{py}} scripts/art.py > build/art.h.tmp && mv build/art.h.tmp build/art.h

# Build the GBA ROM
build: assets
    {{py}} scripts/version.py
    {{zig}} cc -target arm-freestanding-eabi -mcpu=arm7tdmi -O2 -Ibuild -Isrc -Wl,-T,src/gba.ld src/boot.s src/*.c -o build/game.elf
    mkdir -p rom
    {{py}} scripts/pack.py

# Verify game rules
verify:
    mkdir -p build
    cc -O2 -std=c99 -Wall -Wextra -Werror -Isrc tests.c -o build/tests && build/tests

# Build, verify and run the headless mGBA test suite
test: build verify
    {{py}} scripts/test_and_capture.py

# Build and launch the ROM in mGBA on macOS
run: build
    if test -d .tools/mGBA.app; then open -a "$PWD/.tools/mGBA.app" "$PWD/{{rom}}"; else open -a mGBA "$PWD/{{rom}}"; fi

# Remove generated build artifacts and ROM
clean:
    rm -f build/version.h build/game.elf build/art.h build/art.h.tmp build/tests {{rom}}
