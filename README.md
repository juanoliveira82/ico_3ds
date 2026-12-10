<p align="center">
  <!-- GitHub picks the logo that matches the reader's theme: light letters on dark, dark letters on light. -->
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/ico_3ds_logo_dark_theme.png">
    <source media="(prefers-color-scheme: light)" srcset="docs/images/ico_3ds_logo.png">
    <img src="docs/images/ico_3ds_logo.png" alt="ICO 3DS logo">
  </picture>
</p>

**An unofficial native port of ICO (Sony Computer Entertainment, 2001) to the Nintendo 3DS family.**

Made for the Old 3DS and 2DS first; every New 3DS runs it too. Early work in progress: the game boots and runs on an Old 3DS, but nothing is drawn yet.

## Highlights

- **Native, not emulated.** The PS2 game's own code, rebuilt from the release by the [ICO decompilation](https://github.com/nathanialf/ico), runs directly on the 3DS's ARM11. There is no PS2 emulator in between.
- **Built on ico-pc.** [ico-pc](https://github.com/nathanialf/ico-pc) turned the decompiled game into a normal program; ico_3ds adds a 3DS platform layer (`port/3ds/`) and, later, a renderer for the 3DS's GPU, and keeps everything 3DS-specific apart so ico-pc's fixes keep coming in.
- **Aimed at the weakest model.** The Old 3DS has a 268 MHz ARM11, 64 MB for an application and a GPU with fixed-function pixel stages. The port is shaped around those limits: an installable `.cia` in an 80 MB memory mode, memory reservations committed page by page, and, later, effects simplified where the hardware needs it.
- **Your own disc.** The port reads the game from a disc image of your own copy and checks it against the disc it expects. The European disc (SCES-50760) comes first.
- **Everything written down.** What the 3DS and devkitARM do differently from the PC builds, each problem found on real hardware and what was done about it, are in [docs/3DS.md](docs/3DS.md).

ICO on a handheld this weak is an experiment: expect cuts to the visuals, and a frame rate that may not always reach the original's 30. A PC (with ico-pc) or a PS2 is the place to play ICO at its best.

## Status

So far, on a real Old 3DS:

- the European disc image is found, identified and verified;
- the game's data tables load, all of its threads start, and its sound driver runs (its output is not played yet);
- stage 1 loads from the disc image, at about 7 to 9 simulated frames a second with nothing drawn (the game wants 60, and the log on screen slows it down too);
- each run so far has stopped on a new limit (memory, then a thread's stack), each since fixed.

| # | Milestone | State |
|---|-----------|-------|
| 1 | **Headless build**: the game runs on the 3DS, nothing is drawn; speed and memory figures on screen | In progress: boots and loads stage 1 on an Old 3DS |
| 2 | **Setup tool on the PC**: the European disc's data verified and prepared on a PC, read from the SD card; the title screen reached | Not started |
| 3 | **First picture**: the world and the menus drawn with citro3d | Not started |
| 4 | Transparency, shadows, particles, sound, the videos | Not started |
| 5 | **Speed and memory work for the Old 3DS**: simplified effects | Not started |

## Screenshots

There is nothing to show yet: the port draws its first picture in milestone 3.

## Installation

You need a 3DS, 3DS XL, 2DS or New 3DS that can run homebrew (usually with custom firmware such as Luma3DS). There are no downloads yet, so for now the port has to be built from source (see [Building](#building)).

### CIA (recommended)

The `.cia` asks the system for a bigger memory mode: 80 MB on an Old 3DS, about 62 MB free for the game. The price is that the HOME Menu cannot run beside the game, so the HOME button does nothing while ICO runs.

1. Install `ico.cia` with a CIA installer such as FBI. Installing a newer build over an older one updates it.
2. Copy your disc image into `/3ds/ico/` on the SD card (see [The disc image](#the-disc-image)).
3. Launch ICO from the HOME Menu.

### Homebrew Launcher (.3dsx)

A `.3dsx` gets the normal 64 MB memory mode, about 44 MB free once the program is loaded. That is not enough for the game yet: it stops with `arena: cannot map` in the log. Fitting it is part of milestone 5.

### The disc image

The port reads the game from your own copy of the disc, saved as a disc image. The game itself is not included and never will be.

1. Make an image of your European disc (SCES-50760). The `.iso`, `.chd`, `.bin` and `.cue` forms all work.
2. Name it after the disc, `Ico_PAL.iso` (or `Ico_PAL.chd`, and so on).
3. Place it in `/3ds/ico/` on your SD card.

The first start checks the image's SHA-1, which takes about four minutes on an Old 3DS; later starts skip it while the image keeps the same size. Most SD cards are formatted FAT32, which cannot hold a file of 4 GB or more; such an image has to be converted to `.chd` first. The other discs ico-pc plays (Japanese, Korean, North American, Asian, the August 2001 preview and the June 2001 magazine demo) come later.

## Using the port

Nothing is drawn yet, so both screens show text:

1. The **top screen** shows the status panel: the simulated vsyncs and the game's main tick, how many vsyncs a second it reaches, and where the memory is.
2. The **bottom screen** shows the log, which is also written to `/3ds/ico/ico-3ds.log`.
3. **START + SELECT** quits. When the run ends, or stops on an error, the screens stay up until START is pressed, so the reason can be read.

Everything the port keeps lives in `/3ds/ico/`: the settings, the memory card, `disc-verified.txt` (the image that passed its check), the log and, in `logs/`, ico-pc's traces and reports.

## Development

### Building

The code builds with a current devkitARM (libctru 2.x, GCC 16) through CMake. You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the 3DS packages (`3ds-dev`), CMake 3.25 or newer, Ninja and Python 3, and, for the `.cia`, [makerom](https://github.com/3DSGuy/Project_CTR/releases) in `$DEVKITPRO/tools/bin`. On Windows, build in devkitPro's MSYS2 terminal, after a full `pacman -Syu`.

```sh
# the two libraries the build compiles from source (libchdr, libmpeg2)
SKIP_NOTO_JP=1 SKIP_NOTO_KR=1 SKIP_NOTO_TC=1 SKIP_ARIMO=1 SKIP_SPIRV_CROSS=1 \
tools/fetch_deps.sh --game-only

cmake --preset 3ds
cmake --build --preset 3ds-cia    # build-host/3ds/ico.cia
cmake --build --preset 3ds        # build-host/3ds/ico.3dsx
```

The `.cia`'s memory mode is a CMake setting: `cmake --preset 3ds -DICO_3DS_CIA_SYSTEM_MODE=72MB` tries another. You do not need the disc image to build. [docs/3DS.md](docs/3DS.md) has the details.

### Debugging on real hardware

- The log, `/3ds/ico/ico-3ds.log`, has everything the game and the port print, and is written out every 30 vsyncs and when the program stops.
- When Luma3DS shows its exception screen, press A to save the crash dump (in `/luma/dumps/arm11/`) and photograph the screen. devkitARM's `addr2line` turns its addresses into source lines, with the `ico.elf` of the same build:

  ```sh
  $DEVKITPRO/devkitARM/bin/arm-none-eabi-addr2line -f -C -e build-host/3ds/ico.elf 0x<PC> 0x<LR>
  ```

- The stack pointer and the faulting address on that screen often say what went wrong: [docs/3DS.md](docs/3DS.md) describes the memory layout (the heap, the EE arena, the game threads' stacks and their guard pages).

### Keeping up with ico-pc

`main` mirrors ico-pc unchanged, and `3ds` merges it in. The `3ds` branch leaves out what only serves ico-pc's other platforms and its releases: the Android app project, the website, the CI workflows, the release notes and the PC player guides ([tools/3ds/pruned_paths.txt](tools/3ds/pruned_paths.txt)). The code the build reads stays, so the shared build files keep merging cleanly.

`tools/3ds/sync_upstream.sh` does a sync in one step: it merges `origin/main` (update it first with GitHub's "Sync fork" button), removes the pruned paths again, and keeps this README (`.gitattributes`, `merge=ours`), then commits when nothing else needs a hand. Check the 3DS build before pushing.

```sh
tools/3ds/sync_upstream.sh
```

### HOME Menu icon and banner

The HOME Menu shows the project's logo: `port/3ds/icon.png` (48 x 48, for the `.3dsx` too) and the banner `port/3ds/banner.bnr`, made from `banner.png` (256 x 128) and `banner.wav`. The banner is kept ready-made so the build does not need bannertool; to change it, edit the PNG or the WAV and make it again with [bannertool](https://github.com/diasurgical/bannertool):

```sh
bannertool makebanner -i port/3ds/banner.png -a port/3ds/banner.wav -o port/3ds/banner.bnr
```

## Use of AI

Parts of this project were written with the help of AI coding assistants, and it is better to say so openly.

- This port is being developed with the help of Anthropic's Claude. Claude wrote most of the 3DS platform layer (`port/3ds/`), the CMake and `.cia` build, the changes the shared code needed for a 32-bit Arm host, the HOME Menu banner from the project's logo, and the documentation, and helped read the logs and crash screens from the console. Those commits carry a `Co-Authored-By` line. The direction, the design decisions and the testing on real hardware are the maintainer's.
- The game code ico_3ds runs comes from the [ICO decompilation](https://github.com/nathanialf/ico) and [ico-pc](https://github.com/nathanialf/ico-pc), the work of their own authors.

The code that was written with AI help is commented in detail, and every finding is written down in [docs/3DS.md](docs/3DS.md), so that it can be read and reviewed like any other. If you find a problem, please open an issue.

## Credits

1. The [ICO decompilation](https://github.com/nathanialf/ico) contributors, who rebuilt the game's source from the PS2 release.
2. The [ico-pc](https://github.com/nathanialf/ico-pc) contributors, whose port this project is built on, among them the translators bob-ttz, cobra838 and Igor Chagas (ichagas7) and the contributors katsifolis, braito4, neetgon and KClough.
3. Team Ico and Fumito Ueda, for ICO.
4. [devkitPro](https://devkitpro.org/), libctru and citro3d, the toolchain and libraries that 3DS homebrew is built with.
5. Project_CTR's makerom and the maintained [bannertool](https://github.com/diasurgical/bannertool), which make the `.cia`.
6. Rinnegatamante, whose native [ICO Vita](https://github.com/Rinnegatamante/ICO-Vita) port showed that the decompilation runs well on a 32-bit Arm handheld, and inspired the planned setup tool on the PC.

## Changelog

The changes are in the commit history of the `3ds` branch; a changelog comes with the first release.

## License

ico_3ds is free software, distributed under the terms of the MIT License, the same as ico-pc's. See [LICENSE](LICENSE). It comes without any warranty.

The licence covers the code written for the decompilation, for ico-pc and for this port, and grants no rights in the game, its data or anything else owned by Sony Interactive Entertainment or Team Ico. The copyright notice of the decompilation's contributors is kept in `LICENSE`, as the MIT License requires. Third-party code keeps its own licence and notices: [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md) lists it.

This project is not affiliated with, endorsed by or sponsored by Sony Interactive Entertainment Inc. (formerly Sony Computer Entertainment Inc.), Sony Group, Team Ico, Nintendo or any of their affiliates. *ICO*, *PlayStation 2*, *Team Ico* and *Nintendo 3DS* are trademarks of their respective owners.

The project doesn't include the game, game data or disc images. The port reads the game from the player's own copy of one of these discs: the European disc (SCES-50760), the Japanese disc (SCPS-11003), the Korean disc (SCPS-56001), the North American disc (SCUS-97113), the Asian disc (SCPS-55001), the August 2001 preview disc or the June 2001 magazine demo (SCUS-97158). [docs/LEGAL.md](docs/LEGAL.md) says what the repository may and may not contain.
