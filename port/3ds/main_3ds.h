/*
 * port/3ds/main_3ds.h
 *
 * What the program's entry point (main_3ds.c) offers the rest of the 3DS
 * layer.
 */
#ifndef ICO_3DS_MAIN_H
#define ICO_3DS_MAIN_H

/* Writes the log, says on screen that the program stopped and, on the main
   thread, waits for START. Called by posix_3ds.c's abort() before the
   program ends. */
void ico_3ds_stop_after_abort(void);

#endif /* ICO_3DS_MAIN_H */
