/*
 * port/3ds/posix_3ds.c
 *
 * POSIX calls the shared port code uses that devkitARM's C library declares
 * but does not provide (its newlib is built without libc/unix, and the 3DS
 * has no signals). Each one does what the callers need on the 3DS:
 *
 *   pread, pwrite     port/platform/last_run.c and diag_host.c: read or
 *                     write at an offset without moving the file position
 *   pthread_sigmask   port/platform/diag_host.c: there are no signals to
 *                     block, so it succeeds without doing anything
 *
 * The C library's archive members are only linked when a symbol is still
 * missing, so these definitions take their place without a clash.
 */
#include <errno.h>
#include <signal.h>
#include <sys/types.h>
#include <unistd.h>

/* Seeks to `offset`, runs the transfer, then puts the file position back.
   Not atomic as the real pread and pwrite are: the callers use each file
   descriptor from one thread at a time. */
static ssize_t transfer_at(int fd, void *buf, size_t count, off_t offset, int is_write)
{
    const off_t saved = lseek(fd, 0, SEEK_CUR);
    ssize_t done;
    int saved_errno;

    if (saved < 0) {
        return -1;
    }
    if (lseek(fd, offset, SEEK_SET) < 0) {
        return -1;
    }
    done = is_write ? write(fd, buf, count) : read(fd, buf, count);
    saved_errno = errno;
    lseek(fd, saved, SEEK_SET);
    errno = saved_errno;
    return done;
}

ssize_t pread(int fd, void *buf, size_t count, off_t offset)
{
    if (offset < 0) {
        errno = EINVAL;
        return -1;
    }
    return transfer_at(fd, buf, count, offset, 0);
}

ssize_t pwrite(int fd, const void *buf, size_t count, off_t offset)
{
    if (offset < 0) {
        errno = EINVAL;
        return -1;
    }
    /* write() takes a const buffer; the cast only shares the helper */
    return transfer_at(fd, (void *)buf, count, offset, 1);
}

int pthread_sigmask(int how, const sigset_t *set, sigset_t *old_set)
{
    (void)how;
    (void)set;
    if (old_set != NULL) {
        sigemptyset(old_set);
    }
    return 0;
}
