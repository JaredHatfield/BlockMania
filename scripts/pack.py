"""Extract the single ROM segment from the little-endian ELF32 build."""
from pathlib import Path
from struct import unpack_from

elf = Path("build/game.elf").read_bytes()
assert elf[:6] == b"\x7fELF\x01\x01"
offset = unpack_from("<I", elf, 28)[0]
stride, count = unpack_from("<HH", elf, 42)
segments = []
for i in range(count):
    kind, start, addr, _, size = unpack_from("<5I", elf, offset + i * stride)
    if kind == 1 and size:
        assert addr == 0x08000000
        segments.append(bytearray(elf[start:start + size]))
rom, = segments
assert rom[178] == 0x96 and rom[3] == 0xea
rom[189] = (-25 - sum(rom[160:189])) % 256
rom.extend(b"\xff" * (4194304 - len(rom)))
# Replace the file atomically so an emulator can keep its existing mapping.
output = Path("rom/BlockMania.gba")
temp = output.with_suffix(".tmp")
temp.write_bytes(rom)
temp.replace(output)
