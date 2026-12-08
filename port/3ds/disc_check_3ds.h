/*
 * port/3ds/disc_check_3ds.h
 *
 * Remembers that the disc image was verified, so the Nintendo 3DS does not
 * read the whole image again at every start (disc_check_3ds.c).
 */
#ifndef ICO_3DS_DISC_CHECK_H
#define ICO_3DS_DISC_CHECK_H

/* 1 when the image at `iso` was verified before with the SHA-1 `sha1` (the
   disc's, from the disc table) and still has the same size and modification
   time; 0 otherwise (never verified, changed, or the record is unreadable). */
int ico_3ds_disc_verified_before(const char *iso, const char *sha1);

/* Records that the image at `iso` has the SHA-1 `sha1`, with its current
   size and modification time. A failure to write only costs a hash next
   time, so it is not reported as an error. */
void ico_3ds_disc_remember_verified(const char *iso, const char *sha1);

#endif /* ICO_3DS_DISC_CHECK_H */
