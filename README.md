# BlockMania

A Game Boy Advance puzzle cartridge set at a lighthouse harbor. Play in landscape at 240×160 with four independent player records.

![Title](screenshots/native/01_title.png) ![Classic](screenshots/native/03_gameplay_midgame.png) ![Pause](screenshots/native/06_pause.png)

## Play

Press Start, choose a slot, then press A. On the records screen, Select edits a name of up to ten characters. Move around the keyboard with the D-pad, type with A and delete with B. Start saves, Select cancels. Saving an empty name restores the numbered label.

| Button | In play |
| --- | --- |
| D-pad | Move the outlined piece. Hold to repeat. |
| A | Place. A red outline indicates overlap. |
| B or R | Next tray piece |
| L | Previous tray piece |
| Start | Pause or resume |
| Select | Open instructions |

Choose any of three fixed shapes. Fill complete rows and columns on the 8×8 board. Crossing lines disappear together and leave the other blocks in place. Use all three shapes for a fresh deal. The run ends when none fit. There is no timer. After placement, the preview moves to a nearby legal position.

- **Classic** tracks the current run and personal best side by side for all four players.
- **Adventure** cycles through 24 stages. Meet a line or point goal, or clear the lines containing stars. The counter shows how much remains. Each win uncovers part of a postcard. Press Select on Adventure to view it. After stage 24 the route loops.
- **Daily** offers 366 deterministic puzzles. Set a shared day number with Left and Right, or jump ten with L and R. No clock is required. Each player keeps completion stamps and one active Daily run. Starting a different day replaces that run.

Each occupied square placed earns one point. A clear adds 20 × lines² × combo. The multiplier starts at one, rises to eight and resets after three placements without a clear. Emptying the board adds 500. Each mode saves its run and best after placement. Choose Players from pause to switch without losing a run. Restart requires confirmation.

![Records](screenshots/native/10_records.png) ![Name entry](screenshots/native/11_name.png) ![Adventure](screenshots/native/07_adventure.png)

## Design and implementation

The [publisher overview](https://www.blockblast.com/) and [store description](https://apps.apple.com/us/app/block-blast/id1617391485) describe the 8×8 line puzzle, endless play, progressive adventures and daily challenges. [Player reports](https://tricksvile.com/block-blast/) describe three-piece deals and uncertainty around scoring. BlockMania uses its own scoring, piece distribution, stages, art and sound. It runs offline with local records.

The cartridge follows the Minerite project structure. The implementation plan separates rules and challenge generation in `src/game.h`, controls, bytewise SRAM, PSG sound and Mode 4 drawing in `src/main.c`, and indexed art generation in `scripts/art.py`. The ARM entry point and linker script keep assets in ROM and mutable state in EWRAM. Each slot reserves 2048 bytes. Version 1 stores a checksummed payload at byte 4 and a separate name record at byte 1200.

## Development

Install Just, Python 3 and a host C compiler. Run the following from the project root.

```sh
just sdk-install
just verify
just build
just run
```

The pinned Zig and Pillow packages live in .venv. The output is `rom/BlockMania.gba`. The run recipe launches mGBA on macOS. For other platforms open the file in a GBA emulator.

`just verify` checks the rules, simulates 500 games and searches for a winning sequence for every challenge. For native screenshots and emulator checks set MGBA_CORE to the mGBA libretro shared library or install it at .tools/mgba_libretro.dylib. Run `just clean && just test`. The harness uses independent SRAM. It tests inputs, audio output, saves, profile isolation and a staged final Adventure move.

GitHub Actions verifies and builds main and pull requests and archives the ROM and SHA-256 checksum. Publishing a GitHub Release builds its tag and attaches the files. The Pages workflow packages the latest stable release with the pinned EmulatorJS player after a successful release workflow or manual dispatch. Configure Pages to use GitHub Actions before the first deployment.
