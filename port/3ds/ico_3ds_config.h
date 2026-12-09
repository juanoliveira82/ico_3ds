/*
 * port/3ds/ico_3ds_config.h
 *
 * Compile-time settings of the Nintendo 3DS build (ICO_3DS=1), shared by the
 * 3DS platform files and the few port files that have a 3DS branch.
 *
 * The values that the shared port code reads as macros (the fiber stack
 * sizes, the pinned bases) are set on the command line by cmake/Ico3ds.cmake,
 * because those headers are included before this one; this header holds the
 * values only the 3DS files use.
 */
#ifndef ICO_3DS_CONFIG_H
#define ICO_3DS_CONFIG_H

/* The folder on the SD card that holds everything: the disc image the
   player copies there, the game data the first start extracts from it, the
   settings, the saves and the logs (host_config.c treats it as the
   program's folder, in portable mode). */
#define ICO_3DS_DATA_DIR "sdmc:/3ds/ico"

/* The log file inside ICO_3DS_DATA_DIR (log_3ds.c). Everything the game and
   the port print goes there and to the bottom screen. */
#define ICO_3DS_LOG_NAME "ico-3ds.log"

/* The record of the disc image that passed its SHA-1 check, inside
   ICO_3DS_DATA_DIR (disc_check_3ds.c): while the image keeps its size and
   date, later starts skip the four-minute hash. Delete it to check again. */
#define ICO_3DS_DISC_RECORD_NAME "disc-verified.txt"

/* The linear heap: physically contiguous memory the GPU and the DSP read.
   The headless milestone draws nothing, so it only needs room for the
   console and the system's own buffers; the renderer will raise it. */
#define ICO_3DS_LINEAR_HEAP_BYTES (4u * 1024u * 1024u)

/* The newlib heap (malloc): the port's host-side buffers (the disc image
   reader, the archive index, audio and video decoders). The game's own
   heap lives in the EE arena, which is not part of this. Whatever the
   process may still commit after this heap and the linear heap is left to
   the reservations of vm_reserve_3ds.c (the arena and the fiber stacks).
   libctru carves the main thread's stack (ICO_3DS_MAIN_STACK_BYTES) from
   its start. The first Old 3DS run used under 200 KB of it by the time
   the arena was made. */
#define ICO_3DS_NEWLIB_HEAP_BYTES (8u * 1024u * 1024u)

/* The main thread's stack. libctru gives it 32 KB by default (carved from
   the start of the newlib heap, __stacksize__), but the host code keeps large
   buffers on the stack: host_main's frame alone is about 45 KB, and the
   restore and disc paths below it add 60 KB more each. main_3ds.c sets
   __stacksize__ to this. */
#define ICO_3DS_MAIN_STACK_BYTES (1024u * 1024u)

/* The stack of every thread the port starts with pthread_create (the worker
   threads of ico_thread.c, the diagnostics watchdog). libctru's default is
   32 KB; the PC builds have the system's (8 MB on Linux, 256 KB for the
   watchdog on Windows). */
#define ICO_3DS_THREAD_STACK_BYTES (256u * 1024u)

/* How often the status panel on the top screen is redrawn, in vsyncs. */
#define ICO_3DS_STATUS_PERIOD_VSYNCS 30

#endif /* ICO_3DS_CONFIG_H */
