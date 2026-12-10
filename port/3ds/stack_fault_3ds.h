/*
 * port/3ds/stack_fault_3ds.h
 *
 * Game thread stacks committed page by page, when they are first touched.
 * See stack_fault_3ds.c.
 */
#ifndef ICO_3DS_STACK_FAULT_H
#define ICO_3DS_STACK_FAULT_H

#include <3ds/types.h>

/* Installs the exception handler on the calling thread (the main thread,
   which runs every game thread's fiber). Call it before the first fiber. */
void ico_3ds_stack_fault_install(void);

/* Stack bytes committed by the handler so far, for the status panel. */
u32 ico_3ds_stack_fault_grown_bytes(void);

#endif /* ICO_3DS_STACK_FAULT_H */
