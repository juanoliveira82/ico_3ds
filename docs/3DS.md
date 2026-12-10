# ICO on the Nintendo 3DS

This document covers the Nintendo 3DS port: its goals, how to build it, how to
run it and where it stands. The port lives on the `3ds` branch of this
repository. The `main` branch mirrors [ico-pc](https://github.com/nathanialf/ico-pc)
without changes, so upstream fixes can be merged in.

## Goals

- **The Old 3DS first.** The port targets the original Nintendo 3DS (and 2DS):
  a 268 MHz ARM11, 64 MB of application memory in the normal memory mode, and
  the PICA200 GPU. Any New 3DS runs what an Old 3DS runs.
- **The game's own code.** Like ico-pc, the port runs the reconstructed source
  of the PS2 game (`ico2/`). The 3DS adds a platform layer (`port/3ds/`) and,
  later, a renderer for the PICA200. The game's logic does not change.
- **Small changes to the shared code.** Everything 3DS-specific stays in
  `port/3ds/` and `cmake/Ico3ds.cmake`. Shared files get a 3DS branch only
  where the 3DS has no equivalent of what they call (no `mmap`, no signals,
  no `statfs`), behind `ICO_3DS`. This keeps merges from upstream easy.

## Milestones

| # | Milestone | State |
|---|-----------|-------|
| 1 | **Headless build**: the game boots and runs its threads on the 3DS, nothing is drawn. The top screen shows the speed and the memory figures; the bottom screen shows the log. | In progress: boots and loads stage 1 on an Old 3DS (80 MB `.cia`) |
| 2 | The European disc's data prepared on the PC (the setup tool, below) and read from the SD card, the title screen reached (in the log) | Not started |
| 3 | First picture: the opaque world (list 0) and the UI (list 11) drawn with citro3d | Not started |
| 4 | Transparency, shadows, particles, sound, the FMVs | Not started |
| 5 | Speed and memory work for the Old 3DS: a smaller arena, simplified effects | Not started |

Milestone 1 is mostly about measurement. The figures it shows decide how
milestone 5 has to cut memory.

## Planned: a setup tool on the PC, and the European disc first

Two plans for milestone 2 onwards. Both follow what
[ICO Vita](https://github.com/Rinnegatamante/ICO-Vita) does: a native PS Vita
port by Rinnegatamante (v1.0, December 2026), also built on the
[ICO decompilation](https://github.com/nathanialf/ico). Its source code is not
published (the repository holds only a README and screenshots, with no
licence), so nothing from it can be used here. What it shows is the approach.

### A setup tool on the PC

ICO Vita has the player run a script on a PC once. The script prepares the
data from the disc image before it goes on the memory card; for example, it
converts the game's videos to MP4, which the Vita decodes in hardware. The
3DS needs this more than the Vita, since it is far slower, so the plan is a
setup tool (Python, run on the PC) that prepares everything the 3DS would
otherwise do slowly or could not do at all:

- **Extract the game data on the PC.** The first start then does not have to
  copy about 1 GB out of the image on the 3DS itself, which would be slow,
  and the disc image does not have to be on the SD card at all.
- **Convert the textures to the PICA200's formats** (ETC1, RGB565, RGBA4).
  The PICA200 has no palette textures, which the PS2 uses throughout, and
  converting them on the 3DS would cost load time and memory.
- **Convert the videos to something the Old 3DS can decode in software:** a
  low resolution and frame rate that fit the 3DS's screens. The Old 3DS has
  no video decoder the port can use (only the New 3DS has one).
- **Shrink what the 3DS does not need** (for example, data for other
  languages), so the SD card holds less.

The tool would write a folder to copy to `sdmc:/3ds/ico/`, and the port would
check that folder's version at start-up.

### The European disc first

ICO Vita supports only the European disc (SCES-50760). The 3DS port will do
the same at first: one disc to make work and test while the renderer and the
memory cuts are being written. The other six discs that ico-pc plays can come
later, since the game code already handles them.

### What ICO Vita does and does not prove

- **It proves** that the decompilation runs well on a 32-bit Arm CPU: the
  Vita's Cortex-A9 is 32-bit Arm, as the 3DS's ARM11 is. This is the same
  path as this port's 32-bit changes (`fpenv.c`, `softdouble.c`, the layout
  check in `boyact.c`).
- **It does not prove** that the Old 3DS can run the game. The Vita has four
  Cortex-A9 cores with NEON, 512 MB of RAM plus 128 MB of video memory and a
  GPU with programmable shaders. The Old 3DS has two much slower ARM11
  cores, 64 MB for the application and a GPU with fixed-function fragment
  stages. Where the Vita has room to spare, the Old 3DS will need cuts.

## Memory: the main problem

The PC port keeps the PS2's 32 MB of main RAM as one block (the "arena",
`port/platform/arena.h`) plus 8 MB of headroom. 7 MB of that headroom is
room for the game's heap partitions to grow on the host
(`ico2/fumi/ios/ios.c` `ICO_HOST_*_EXTRA`). Pointers and the allocator's
block headers are the PS2's size on the 3DS, so cutting that room to the
packet banks' 1 MB looked safe, but the first run that reached the game
stopped at stage 1 on `MALLOC: NO EMEMORY FOR PARTITION "common" SIZE
40704 BYTES`: the host's records grow for other reasons too. The 3DS build
keeps the PC's room until each partition's high-water mark is measured.

Measured on the real build and an Old 3DS (December 2026):

| What | Size |
|------|------|
| Code (`text`) | 4.7 MB |
| Initialised data | 0.1 MB |
| Zeroed data (`.bss`) | 14.7 MB |
| Program image | 19.5 MB |
| Left to commit at start, `.3dsx` (64 MB mode) | 44.5 MB |
| Arena asked for by the first runs | 41 MB (32 + 8 + 1 for alignment) |

The first runs stopped at `arena: cannot map 42991616 bytes`, with 28.5 MB
left after the heaps. The plan is two-sided:

1. **A `.cia` in a bigger memory mode** ([below](#the-cia-build)): 80 MB
   by default, about 60 MB to commit, enough for the arena now and room for
   the renderer later.
2. **Shrinking, so the `.3dsx` may fit in 64 MB one day**: so far the newlib
   heap (12 MB to 8 MB) and the disc hashes' two static buffers (1 MB each
   to 256 KB). The heap partitions' host room comes next, once measured. Next candidates, from
   `nm --size-sort` on the ELF: the SPU2's 2.7 MB state, the port's report
   buffers (about 700 KB), UI layout tables (about 450 KB) and the debug
   font (370 KB).

How the 3DS build divides memory (`port/3ds/heap_3ds.c`):

| Share | Size | Used for |
|-------|------|----------|
| Program image | fixed at link time | code, data, `.bss` |
| newlib heap | 8 MB (`ICO_3DS_NEWLIB_HEAP_BYTES`) | the main thread's 1 MB stack and the port's `malloc`: the disc reader, the archive index, decoders |
| linear heap | 4 MB (`ICO_3DS_LINEAR_HEAP_BYTES`) | GPU and DSP buffers (small while nothing is drawn) |
| reservations | the rest | the EE arena and the game threads' stacks, committed page by page (`port/3ds/vm_reserve_3ds.c`); a stack's pages past its top 32 KB only when the thread first reaches them (`port/3ds/stack_fault_3ds.c`) |

## The .cia build

An application installed as a `.cia` chooses its memory mode
(`port/3ds/ico.rsf.in`, from the CMake cache variable
`ICO_3DS_CIA_SYSTEM_MODE`; a New 3DS uses the same mode). An Old 3DS has
128 MB in all, and what the game gains the system loses, including the HOME
Menu, which stays loaded beside the game:

| Mode | To commit at start (about) | Notes |
|------|----------------------------|-------|
| `64MB` | 44 MB | the `.3dsx`'s mode |
| `72MB` | 52 MB | |
| `80MB` | 60 MB | the default |
| `96MB` | 76 MB | crashed the HOME Menu on an Old 3DS (December 2026) |

To try another mode, configure with it, for example
`cmake --preset 3ds -DICO_3DS_CIA_SYSTEM_MODE=72MB`.

It needs one tool devkitPro does not ship: **makerom**, from
[Project_CTR](https://github.com/3DSGuy/Project_CTR/releases). Download the
build for your system and put the program in `$DEVKITPRO/tools/bin` (on
Windows, `C:\devkitPro\tools\bin`). Then configure again, so CMake finds it,
and build:

```sh
cmake --preset 3ds
cmake --build --preset 3ds-cia
```

The result is `build-host/3ds/ico.cia`. Install it with FBI (or another
title manager) and start ICO from the HOME Menu.

The HOME Menu shows the project's logo: as the icon
(`port/3ds/icon.png`, 48 x 48, for the `.3dsx` too) and as the banner, with
a short two-note chime (`port/3ds/banner.bnr`, made from `banner.png`,
256 x 128, and `banner.wav`). The banner is kept ready-made so the build
does not need bannertool. To change it, edit the PNG or the WAV and make it
again with [bannertool](https://github.com/diasurgical/bannertool) (the
maintained fork; the original repository is gone):

```sh
bannertool makebanner -i port/3ds/banner.png -a port/3ds/banner.wav -o port/3ds/banner.bnr
```

## Building

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the 3DS
packages, CMake 3.25 or newer, Ninja and Python 3.

1. Install devkitPro's 3DS tools (on Windows, use the installer and pick the
   3DS development option; on Linux and macOS, use `dkp-pacman`):

   ```sh
   sudo dkp-pacman -S 3ds-dev
   ```

   Then check that `DEVKITPRO` is set (usually `/opt/devkitpro`):

   ```sh
   echo $DEVKITPRO
   ```

2. Fetch the two libraries the build compiles from source: libchdr (the
   `.chd` disc image reader) and libmpeg2 (the FMV decoder). `--game-only`
   skips the PC port's own dependencies, and the variables skip the fonts and
   the shader tool the 3DS build does not use:

   ```sh
   SKIP_NOTO_JP=1 SKIP_NOTO_KR=1 SKIP_NOTO_TC=1 SKIP_ARIMO=1 SKIP_SPIRV_CROSS=1 \
   tools/fetch_deps.sh --game-only
   ```

   On Windows, run this and the build in devkitPro's MSYS2 terminal, with
   MSYS2's own tools (`pacman -S --needed cmake ninja python git curl tar
   unzip`) after a full update (`pacman -Syu`): a partly updated MSYS2 can
   leave `curl` unable to start, which stops the script without a message.

3. Configure and build with the `3ds` preset:

   ```sh
   cmake --preset 3ds
   cmake --build --preset 3ds
   ```

   The result is `build-host/3ds/ico.3dsx`.

## Running

1. Copy `ico.3dsx` to `sdmc:/3ds/` on the SD card.
2. Create the folder `sdmc:/3ds/ico/` and copy your own disc image there,
   named after its disc: `Ico_PAL.iso` for the European disc (SCES-50760),
   `Ico_USA.iso` for the North American one (SCUS-97113), `Ico_JPN.iso` for
   the Japanese one (SCPS-11003); `.chd`, `.bin` and `.cue` work too. The SD
   card is usually FAT32, which cannot hold a file of 4 GB or more: use a
   `.chd` image if the `.iso` is that big.
3. Start **ICO** from the Homebrew Launcher.

The first start extracts the game data from the image into `sdmc:/3ds/ico/`
(about 1 GB). This takes a while on the 3DS.

On screen:

- **Top screen:** the status panel, with the simulated vsyncs, the game's
  main tick and the memory figures.
- **Bottom screen:** the log. The same log is written to
  `sdmc:/3ds/ico/ico-3ds.log`.
- **START + SELECT** quits. After the run ends the screens stay up until
  START is pressed, so an error can be read.

In the headless milestone the simulation runs as fast as it can rather than
at 60 vsyncs a second, so the speed figure shows how much headroom (or how
little) the Old 3DS has.

## What the 3DS layer replaces

| PC | 3DS (`port/3ds/`) | Why |
|----|-------------------|-----|
| `main()` in `main_host.c` | `main_3ds.c` calls `ico_host_main` | the screens, the SD folder and the log come first |
| `vm_reserve.c` (`mmap`, `VirtualAlloc`) | `vm_reserve_3ds.c` (`svcControlMemory`) | no `mmap`; pages are committed in the heap area |
| libctru's default heaps | `heap_3ds.c` | the reservations need part of the memory budget |
| the log file and the console | `log_3ds.c` | one stream to the bottom screen and the SD card |
| the window | `status_3ds.c` | the status panel, the HOME button and quitting |
| the C library's `pread`, `pwrite`, `pthread_sigmask` | `posix_3ds.c` | devkitARM's newlib declares them but does not provide them |

The shared files changed for the 3DS, each behind `ICO_3DS` or a 32-bit
check:

- `port/platform/fpenv.c`: the EE's float mode (round toward zero, flush to
  zero) on 32-bit Arm through FPSCR.
- `port/math/softdouble.c`: the EE's double arithmetic without 128-bit
  integers (checked bit for bit against the 128-bit version on 20 million
  random operands).
- `port/platform/fiber.h`, `fiber.c`, `arena.h`: smaller stacks and no pinned
  addresses, set by `cmake/Ico3ds.cmake`; a fiber's stack can be committed
  only at its top (`ICO_FIBER_STACK_COMMIT_BYTES`), and
  `ico_fiber_pool_stack_area()` tells a fault handler which stack an
  address is in.
- `port/platform/diag_host.c`, `state_check.c`, `host_fs.c`, `report.c`,
  `ico_thread.c`, `host_config.c`, `main_host.c`: no signal handlers, no
  program header walk, no `statfs`, no `tm_gmtoff`, no `sysconf`; the SD card
  folder as the program's folder; the 3DS entry point.
- `ico2/fumi/src/boyact.c`: a layout check that assumed a 64-bit host now
  accepts the EE's own 32-bit layout.

## What devkitARM and the 3DS do differently

Things the PC builds never run into, found while bringing the port up. Each
one is handled where the table above or the file named says.

- **Small enums.** devkitARM's GCC targets the bare-metal Arm EABI, where an
  `enum` is only as wide as its values need (often 1 byte). The game's
  records hold enums at the PS2's offsets, 4 bytes each, and the generated
  tables check them at compile time (`port/data/gen/*/table_desc.c`). The
  build uses `-fno-short-enums` (`cmake/Ico3ds.cmake`). libctru and newlib
  keep small enums; no libctru record the port uses holds an enum, so the
  linker's warning about the difference is turned off.
- **`uint32_t` is `unsigned long`.** In devkitARM's newlib, `uint32_t` and
  `int32_t` are `long` types, not `int` as on the PC. Printing them with
  `%u` or `%d` raises format warnings (about 60, harmless on 32-bit Arm,
  where both types are 32 bits). They stay warnings on this build.
- **A newer GCC.** devkitARM ships a newer GCC (16 at the time of writing)
  than the pinned PC compilers, with warnings they do not raise, so the 3DS
  build does not make port warnings errors (`cmake/IcoFlags.cmake`; the
  three errors the game code also has stay errors). GCC 14 and newer also
  reject incompatible pointer types outright, which is how `log_3ds.c`'s
  `funopen` callback was caught.
- **The C library is not quite newlib.** devkitPro's newlib defines
  `__DEVKITPRO__` and `__DEVKITARM__` and changes some types with them
  (`funopen`'s sizes are `size_t`). It is built without `libc/unix`, so
  `pread` and `pwrite` are missing, and the 3DS has no signals
  (`posix_3ds.c`). `fcntl` comes from libctru's socket code.
- **32 KB stacks.** libctru gives the main thread 32 KB, carved from the
  start of the newlib heap, and every `pthread_create` thread 32 KB too. The
  host code needs far more: `host_main` alone keeps about 45 KB on its stack,
  and the backup restore and disc paths below it about 60 KB each. The
  first run on an Old 3DS overflowed the main stack before printing a
  line (a data abort just below `0x08000000`). The main thread now gets
  1 MB and the port's threads 256 KB (`port/3ds/ico_3ds_config.h`).
- **Exit from another thread.** On a PC, exit ends every thread at once. On
  the 3DS, the screen that waits for START after a run runs on the thread
  that called exit, and the others go on. When the main thread waits there,
  the diagnostics watchdog is paused (it ended the first such run from its
  own thread, shutting the system services down under the waiting screen);
  when another thread exits, the program ends at once (`main_3ds.c`).
- **Slow disc check.** The image's SHA-1 check reads the whole image: about
  four minutes for the European disc's 907 MB on an Old 3DS. Once it passes,
  `disc_check_3ds.c` records the image's SHA-1, size and date in
  `disc-verified.txt`, and later starts skip the hash while those match.
  (The time the log prints for it reads 0.0 s: `clock()` does not count on
  the 3DS.)
- **`abort` ends at once.** The game aborts on a failed check. newlib's
  `abort` skips the exit handlers, so the log's last lines were lost and the
  screens went blank. `posix_3ds.c` replaces it: the log is written and the
  screens wait for START first (`main_3ds.c`).
- **Leaving a bigger memory mode takes a while.** After a `.cia` in 80 MB
  mode ends, both screens stay blank for about 20 seconds while the system
  goes back to its normal mode and the HOME Menu returns.
- **Game thread stacks.** Each game thread runs on a fiber whose stack
  sits in a pool of 256 slots (one per possible thread id), with a guard
  page under each. With 128 KB stacks, to keep 256 slots inside the 3DS's
  address space, thread 14 ran into its guard page at stage 1 (a data
  abort, "Translation - Page", just below the stack). The 3DS build keeps
  the PC's 256 KB and caps the game at 128 threads instead:
  `ICO_SCHED_MAX_THREADS` and `ICO_FIBER_POOL_SLOTS` in
  `cmake/Ico3ds.cmake`.
- **Stacks committed on first touch.** Stage 1 starts 13 game threads, and
  then `InitIcoMisc` starts many more; with every 256 KB stack
  committed whole, the memory ran out after some 40 (`coroutine allocation
  failed: Out of memory`, `fiber: mco_create: ...`, then `sched: cannot
  create a fiber`). The PC can afford whole stacks; the Old 3DS cannot,
  and it has no demand paging of its own. So the 3DS build commits only
  the top 32 KB of each stack, and `port/3ds/stack_fault_3ds.c` commits
  the rest when the thread first gets there: the touch of an uncommitted
  page is a data abort, which the kernel hands to the handler the main
  thread put in its thread local storage (libctru `threadOnException`).
  The handler commits the pages, from the fault up to the committed part,
  and resumes the instruction. A fault it does not own (outside the stacks,
  or in a guard page: a real overflow) is handed back: the handler takes
  itself out and resumes, the instruction faults again, and Luma3DS shows
  its usual screen with the real registers. The status panel shows how much
  the stacks grew this way. Two limits: the kernel does not commit pages
  for a system call, so a buffer passed to one must be in a committed page
  (the up-front 32 KB is there for that), and the handler must not touch
  the VFP registers, which the kernel does not save for it (the file is
  built with `-mgeneral-regs-only`).
- **The heap's split.** libctru's default gives all of the memory left to
  the newlib heap and the linear heap. `heap_3ds.c` replaces it so the
  arena and the fiber stacks can commit pages on their own
  (`vm_reserve_3ds.c`).

## Keeping up with ico-pc

The `main` branch mirrors ico-pc; `3ds` merges it in with
`tools/3ds/sync_upstream.sh`, which:

- merges `origin/main` without committing;
- removes the paths in `tools/3ds/pruned_paths.txt` again (the Android app
  project, the website, the CI workflows, the release notes, the PC player
  guides), which also settles the conflicts of files ico-pc changed there;
- keeps the 3DS README (`.gitattributes` names `README.md` with
  `merge=ours`; the script turns that driver on, which plain `git merge`
  needs once per clone: `git config merge.ours.driver true`);
- commits when nothing else is left to resolve, or lists what is.

Everything the CMake build reads stays, even what serves other platforms
(`port/platform/android/`, the Vulkan and Direct3D back ends), so the shared
build files merge without conflicts. The renderer's frame lists
(`port/render/rd.h`) are also what the 3DS renderer will draw from.

## How the code was checked so far

- Every source of the 3DS program (518 files) is compiled for 32-bit Arm
  (`armv6k`, hard float) with clang against devkitPro's newlib branch and
  libctru headers, with devkitARM's settings (`__DEVKITPRO__`,
  `__DEVKITARM__`, `long` 32-bit integer types, 4-byte enums), and every
  function it calls is checked against what newlib, libsysbase and libctru
  provide.
- The real devkitARM build (GCC 16.1.0, on Windows in MSYS2) builds
  `ico.3dsx`: about 4.7 MB of code and 14.7 MB of zeroed data, 19.5 MB
  in all.
- The headless PC build still builds and its tests pass.
- On an Old 3DS, the first run stopped on the main thread's stack (above).
  The second reached the disc (found, identified as SCES-50760, its SHA-1
  verified, the tables loaded) and stopped where expected: `arena: cannot
  map 42991616 bytes`, with 28.5 MB left to commit (see "Memory").
- The `.cia` in 80 MB mode ran the game: 63 MB to commit at start, the
  arena and fibers committed (about 36 MB), all 13 game threads started,
  stage 1 loaded from the disc image, about 7 to 9 simulated vsyncs a
  second with nothing drawn (the game wants 60; the log on screen slows it
  too). It stopped when the `common` heap partition ran out (see "Memory").
- With the partitions' room back, the next run went further and stopped on
  a game thread's stack overflowing its 128 KB (see "Game thread stacks").
- With 256 KB stacks, the run went past stage 1's 13 threads and stopped
  cleanly at 22 seconds (vsync 242, tick 117), when the threads the game
  starts next had used up the memory left to commit (see "Stacks committed
  on first touch"). Please send the log (`ico-3ds.log`), and a
  photo of the screens or Luma3DS's crash dump when it stops.
