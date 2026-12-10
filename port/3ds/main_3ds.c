/*
 * port/3ds/main_3ds.c
 *
 * The program's entry point on the Nintendo 3DS.
 *
 * It sets up what the shared host code (port/platform/main_host.c) expects
 * from an operating system and then runs it, like the Android and iOS entry
 * points do:
 *
 *   1. the screens: a console on each (top: the status panel, bottom: the
 *      log), before anything prints;
 *   2. the data folder on the SD card (ico_3ds_config.h), which is the
 *      program's folder for host_config.c;
 *   3. the log file in it (log_3ds.c);
 *   4. the status panel and the system events (status_3ds.c);
 *   5. the handler that commits the game threads' stacks as they grow
 *      (stack_fault_3ds.c), before the first game thread starts;
 *   6. ico_host_main with --console, so the host keeps printing to the
 *      streams log_3ds.c set up instead of opening a log of its own.
 *
 * At exit (the game ended, a fatal error, START + SELECT) the last lines stay
 * on screen until START is pressed, so an error can be read.
 */
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../platform/diag_host.h"
#include "ico_3ds_config.h"
#include "log_3ds.h"
#include "main_3ds.h"
#include "stack_fault_3ds.h"
#include "status_3ds.h"

/* port/platform/main_host.c (its main is ico_host_main on this build). */
int ico_host_main(int argc, char **argv);

/* The main thread's stack size, which libctru reads at start-up (its own
   definition is weak, 32 KB): see ICO_3DS_MAIN_STACK_BYTES. */
u32 __stacksize__ = ICO_3DS_MAIN_STACK_BYTES;

static PrintConsole s_top;
static PrintConsole s_bottom;

/* Shows `message` under the status panel and keeps the screens up until
   START is pressed (or the system closes the program). Returns 1 when it
   waited, 0 when it could not.

   Only the main thread waits: another thread (a worker, the diagnostics
   reporter) cannot stop the main thread, which would go on running against
   what the exit is tearing down. While the main thread waits, the
   diagnostics watchdog is paused: it would otherwise end the program from
   its own thread after its time limit, shutting the system services down
   under this loop (which crashed an early run). */
static int hold_screens(const char *message)
{
    if (threadGetCurrent() != NULL) {
        /* not the main thread (libctru names the main thread NULL) */
        return 0;
    }
    ico_diag_watchdog_pause(1);
    ico_3ds_status_message(message);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) {
            break;
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    return 1;
}

/* At exit (registered with atexit): the log is written, the screens wait for
   START on the main thread, then the screens are closed. */
static void wait_and_shut_down(void)
{
    ico_3ds_log_close();
    if (hold_screens("The run ended. Press START to close.")) {
        gfxExit();
    }
}

/* port/3ds/main_3ds.h: the C library's abort() lands here (posix_3ds.c).
   abort() skips the exit handlers, so without this the log's last lines and
   the reason would be lost and the screens would go blank at once. The game
   aborts on a failed check (ico2/common/src/debug_exception.c hostFail),
   such as a heap partition running out. */
void ico_3ds_stop_after_abort(void)
{
    fprintf(stderr, "3ds: the program stopped (abort); the reason is just above\n");
    ico_3ds_log_close();
    if (hold_screens("The program stopped. Press START to close.")) {
        gfxExit();
    }
}

/* Creates the data folder if it is not there yet. */
static void make_data_dir(void)
{
    /* sdmc:/3ds always exists where homebrew runs; the folder under it may
       not on the first start */
    mkdir(ICO_3DS_DATA_DIR, 0777);
}

int main(int argc, char **argv)
{
    static char console_flag[] = "--console";
    char *host_argv[3];

    gfxInitDefault();
    consoleInit(GFX_TOP, &s_top);
    consoleInit(GFX_BOTTOM, &s_bottom); /* the log console is the selected one */
    atexit(wait_and_shut_down);

    /* the CPU at its best speed (New 3DS only; no effect on an Old 3DS) */
    osSetSpeedupEnable(true);

    make_data_dir();
    if (chdir(ICO_3DS_DATA_DIR) != 0) {
        fprintf(stderr, "3ds: cannot open the folder %s\n", ICO_3DS_DATA_DIR);
    }
    if (ico_3ds_log_open(ICO_3DS_DATA_DIR "/" ICO_3DS_LOG_NAME) != 0) {
        fprintf(stderr, "3ds: cannot write %s/%s; the log is on screen only\n", ICO_3DS_DATA_DIR,
                ICO_3DS_LOG_NAME);
    }
    fprintf(stderr, "3ds: ICO 3DS starting; data folder %s\n", ICO_3DS_DATA_DIR);

    ico_3ds_status_init(&s_top, &s_bottom);
    ico_3ds_stack_fault_install();

    /* argv[0] from the Homebrew Launcher is the .3dsx's path; it may be
       missing when the program is started another way */
    host_argv[0] = argc > 0 && argv[0] != NULL ? argv[0] : (char *)"ico_3ds";
    host_argv[1] = console_flag;
    host_argv[2] = NULL;
    return ico_host_main(2, host_argv);
}
