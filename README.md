# BlockMania

A Game Boy Advance puzzle cartridge with a mirror ball and a neon dance floor. Play in landscape at 240×160 with four independent player records.

![Title](screenshots/native/01_title.png) ![Classic](screenshots/native/03_gameplay_midgame.png) ![Pause](screenshots/native/06_pause.png)

## Play

Open **How to Play** from the title or mode menu. Flip through five animated examples with Left and Right or L and R. Press B to go back.

Choose **Start Game** and choose an empty slot with A. Use the D-pad and A to type a name of one to ten characters. B deletes. Press Start to choose a favorite color, then A to save. Select cancels without creating a player. On an existing slot, A plays and Select edits the name and color. The color appears on the records screen, mode menu and score panel.

| Button | In play |
| --- | --- |
| D-pad | Move the outlined piece. Hold to repeat. |
| A | Place. A red outline indicates overlap. |
| B or R | Next tray piece |
| L | Previous tray piece |
| Start | Pause or resume |
| Select | Open instructions |

Choose any of three fixed shapes. Fill complete rows and columns on the 8×8 board. Crossing lines disappear together and leave the other blocks in place. Each legal placement immediately draws a new piece into the used slot. The other two pieces stay put. A random draw can repeat a shape. The run ends when none fit. There is no timer. After placement, the next piece stays anchored at the same square. Red marks show overlap or overhang. Move with the D-pad or change pieces to find a legal spot.

- **Classic** tracks the current run and personal best side by side for all four players. Use Left or Right on Classic to choose an empty or patterned board for the next new run.
- **Adventure** cycles through 24 stages. Meet a point goal, or clear the lines containing stars. The counter shows how much remains. Each win reveals a sixth of a picture. Finish Mirror Ball, Shades, Dance Floor and Disco Fever in order. Press Select on Adventure to browse the gallery with Left and Right or L and R. After stage 24 the route loops.
- **Puzzles** offers 366 deterministic puzzles. Set a shared puzzle number with Left and Right, or jump ten with L and R. No clock is required. Each player keeps completion stamps and one active puzzle run. Starting a different puzzle replaces that run.

Each occupied square placed earns one point. A clear adds 20 × lines² × combo. The multiplier starts at one, rises to eight and resets after three placements without a clear. Emptying the board adds 500. Each mode saves its run and best after placement. Press Start and choose **Exit** to return to the four slots. Choose the same player to switch modes or resume. Restart requires confirmation.

![Records](screenshots/native/10_records.png) ![Name entry](screenshots/native/11_name.png) ![Adventure](screenshots/native/07_adventure.png)

## Design and implementation

The [publisher overview](https://www.blockblast.com/) and [store description](https://apps.apple.com/us/app/block-blast/id1617391485) describe the 8×8 line puzzle, endless play, progressive adventures and daily challenges. [Player reports](https://tricksvile.com/block-blast/) describe three-piece deals and uncertainty around scoring. BlockMania uses its own scoring, piece distribution, stages, art and sound. It runs offline with local records.

Opening patterns follow [reports of both empty and prefilled starts](https://www.reddit.com/r/blockblast/comments/1ev07g2/android_vs_iphone_classic_mode/). Adventure uses [score and collection objectives](https://www.funconomy.com/post/block-blast-success-formula). The [29 fixed orientations](https://blockblastonline.me/block-blast-shapes/) cover bars, rectangles, squares, two corner sizes, T pieces and zigzags. The immediate refill rule is specific to this cartridge. Adventure and Puzzles use reproducible random streams.

The target is an ARM7TDMI GBA with SRAM save support. [GBATEK](https://www.akkit.org/info/gbatek.htm) describes the byte-wide SRAM bus and optional cartridge clock. BlockMania uses no cartridge clock. Before release, check the boot logo, stereo sound, button repeat and persistent saves after a power cycle on physical hardware.

The cartridge follows the Minerite project structure. The implementation plan separates rules and challenge generation in `src/game.h`, controls, bytewise SRAM, PSG sound and Mode 4 drawing in `src/main.c`, and indexed art generation in `scripts/art.py`. The ARM entry point and linker script keep assets in ROM and mutable state in EWRAM. Each slot reserves 2048 bytes. Version 1 stores a checksummed payload at byte 4 and a separate name and color record at byte 1200.

![Mirror Ball](screenshots/native/gallery_mirror_ball.png) ![Shades](screenshots/native/gallery_shades.png) ![Dance Floor](screenshots/native/gallery_floor.png) ![Disco Fever](screenshots/native/12_disco_fever.png)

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
