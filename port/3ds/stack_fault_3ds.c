/*
 * port/3ds/stack_fault_3ds.c
 *
 * Game thread stacks committed page by page, when they are first touched.
 *
 * Every game thread runs on a fiber with a 256 KB stack (fiber.h). The PC
 * commits each stack whole; on an Old 3DS, with about 60 MB to commit for
 * everything, that ran out after some 40 threads ("coroutine allocation
 * failed: Out of memory"), while a thread uses only a few KB of its stack
 * most of the time. So the 3DS build commits only the top of each stack
 * (fiber.c ICO_FIBER_STACK_COMMIT_BYTES, cmake/Ico3ds.cmake) and this file
 * commits the rest when the thread first reaches it:
 *
 *   1. A touch of an uncommitted stack page is a data abort. The 3DS
 *      kernel hands a user-mode exception to the handler the thread put in
 *      its thread local storage (libctru threadOnException), on a stack of
 *      the handler's own, with the faulting registers saved.
 *   2. The handler asks fiber.c which game thread's stack the address is
 *      in, commits the pages from there up to the part already committed
 *      (vm_reserve_3ds.c), and resumes the faulting instruction, which
 *      now finds its page.
 *   3. Anything else (a fault outside the stacks, a fiber running into the
 *      guard page under its stack, another kind of exception) is not ours:
 *      the handler takes itself out and resumes, the instruction faults
 *      again, and Luma3DS shows its usual exception screen for it, with the
 *      registers of the real fault.
 *
 * Only the main thread runs fibers (the scheduler resumes them from the
 * host context), so the handler is installed on the main thread only.
 *
 * Limits:
 *   - The kernel does not touch memory on a program's behalf through this
 *     handler: a system call given a buffer in an uncommitted stack page
 *     (a file read into a local array deep in a thread's stack) fails
 *     instead of faulting. The top of each stack is committed up front
 *     for that reason.
 *   - The handler must not use the VFP registers, which the kernel does not
 *     save for it: this file is built with -mgeneral-regs-only
 *     (cmake/Ico3ds.cmake), and what it calls (ico_vm_commit, memset) is
 *     integer code.
 */
#include <3ds/errf.h>
#include <3ds/thread.h>
#include <3ds/types.h>
#include <stdint.h>

#include "../platform/fiber.h"
#include "../platform/vm_reserve.h"
#include "stack_fault_3ds.h"
#include "vm_3ds.h"

/* The handler's own stack; the kernel also writes the exception data at
   its top (WRITE_DATA_TO_HANDLER_STACK). */
#define HANDLER_STACK_BYTES (16 * 1024)

/* ARM fault status codes (FSR bits [10] and [3:0]): a translation fault on
   a section or a page, the fault of an address with nothing mapped. */
#define FSR_STATUS(fsr) ((((fsr) >> 6) & 0x10u) | ((fsr) & 0x0Fu))
#define FSR_TRANSLATION_SECTION 0x05u
#define FSR_TRANSLATION_PAGE 0x07u

/* CPSR's Thumb state bit. */
#define CPSR_THUMB 0x20u

static u8 s_handler_stack[HANDLER_STACK_BYTES] __attribute__((aligned(8)));
static u32 s_grown_bytes;

/* Puts the faulting thread's registers back and goes on at its pc: the
   condition flags (and GE bits) through the CPSR fields user mode may
   write, then r0-r15 at once. CpuRegisters holds r0-r12, sp, lr, pc in
   that order, so one LDM restores them all; loading pc with LDM changes to
   Thumb state when bit 0 is set (ARMv5T and later), which the caller sets
   for a Thumb pc. */
__attribute__((naked, noreturn, target("arm"))) static void resume_context(CpuRegisters *regs)
{
    __asm__ volatile("ldr r1, [r0, #64]\n\t"   /* regs->cpsr */
                     "msr cpsr_fs, r1\n\t"     /* N Z C V Q and GE */
                     /* ldm r0, {r0-r12, sp, lr, pc}, spelled out as its
                        encoding: assemblers warn about sp and lr in the list,
                        which ARMv7 deprecates; it is fine on the ARM11 */
                     ".inst 0xe890ffff\n\t");
}

/* Commits the stack pages a fault at far needs; 1 when it did. sp is the
   faulting sp: the pages from it up are in use by the thread too, and one
   frame can move sp down by more than a page before it touches anything,
   so the commit runs from the lower of far and sp up to the stack's top
   (pages already committed are skipped). */
static int grow_stack(u32 far, u32 sp)
{
    const uintptr_t page = ico_vm_page_size();
    uintptr_t lo;
    uintptr_t hi;
    uintptr_t from;

    if (ico_fiber_pool_stack_area(far, &lo, &hi) != 0 || far < lo || far >= hi) {
        return 0; /* not a game thread stack, or its guard page */
    }
    from = far;
    if (sp >= lo && sp <= hi && sp < from) {
        from = sp;
    }
    from &= ~(page - 1u);
    {
        const u32 before = ico_vm_3ds_committed_bytes();
        if (ico_vm_commit((void *)from, hi - from) != 0) {
            return 0; /* out of memory: let the fault stand */
        }
        s_grown_bytes += ico_vm_3ds_committed_bytes() - before;
    }
    return 1;
}

/* 1 when the ARM instruction at pc reads or writes memory. The handler
   resumes at the pc the kernel saved, which must be the faulting
   instruction itself (libctru's own handler reports it as such); this
   check makes sure of it before anything is resumed, so a pc that pointed
   anywhere else would end in Luma3DS's report instead of running the
   wrong instruction. Thumb code is not checked. */
static int is_memory_access(u32 insn)
{
    switch ((insn >> 25) & 7u) {
    case 2: /* LDR, STR, LDRB, STRB with an immediate offset */
        return 1;
    case 3: /* the same with a register offset (bit 4 set: media ops) */
        return (insn & 0x10u) == 0;
    case 4: /* LDM, STM, PUSH, POP */
        return 1;
    case 6: /* coprocessor loads and stores: VLDR, VSTR, VPUSH, VPOP */
        return 1;
    case 0: /* LDRH, STRH, LDRD, STRD, LDRSB, LDRSH, SWP, LDREX, STREX */
        return (insn & 0x90u) == 0x90u;
    default:
        return 0;
    }
}

static void on_exception(ERRF_ExceptionInfo *excep, CpuRegisters *regs);

/* Puts on_exception in the calling thread's thread local storage. */
static void install(void)
{
    threadOnException(on_exception, s_handler_stack + sizeof(s_handler_stack),
                      WRITE_DATA_TO_HANDLER_STACK);
}

/* The handler. It never returns: it resumes the faulting thread. */
static void on_exception(ERRF_ExceptionInfo *excep, CpuRegisters *regs)
{
    const u32 status = FSR_STATUS(excep->fsr);
    const int thumb = (regs->cpsr & CPSR_THUMB) != 0;

    if (excep->type == ERRF_EXCEPTION_DATA_ABORT &&
        (status == FSR_TRANSLATION_SECTION || status == FSR_TRANSLATION_PAGE) &&
        (thumb || is_memory_access(*(const u32 *)regs->pc)) &&
        grow_stack(excep->far, regs->sp)) {
        install(); /* the kernel may have cleared it; keep it for the next page */
    } else {
        /* not ours: the instruction faults again and Luma3DS reports it */
        threadOnException(NULL, NULL, NULL);
    }
    if (thumb) {
        regs->pc |= 1u;
    }
    resume_context(regs);
}

void ico_3ds_stack_fault_install(void)
{
    install();
}

u32 ico_3ds_stack_fault_grown_bytes(void)
{
    return s_grown_bytes;
}
