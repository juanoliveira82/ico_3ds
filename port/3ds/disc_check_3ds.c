/*
 * port/3ds/disc_check_3ds.c
 *
 * Remembers that the disc image was verified (disc_check_3ds.h).
 *
 * main_host.c checks the image's SHA-1 against the disc table before it
 * plays a disc. On a PC that takes seconds; on an Old 3DS, reading a 900 MB
 * image from the SD card and hashing it takes about four minutes, at every
 * start. Once an image has passed, this file records its SHA-1, size and
 * modification time in the data folder; while those still match, the image
 * is taken as verified without reading it again.
 *
 * The record cannot prove the bytes are unchanged (an image edited in place
 * that keeps its size and date would pass), but the check exists to catch
 * the wrong disc or a damaged copy, which always differ in size or date
 * from the image that passed.
 */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "disc_check_3ds.h"
#include "ico_3ds_config.h"

#define RECORD_PATH ICO_3DS_DATA_DIR "/" ICO_3DS_DISC_RECORD_NAME

int ico_3ds_disc_verified_before(const char *iso, const char *sha1)
{
    struct stat st;
    char saved_sha1[48];
    long long saved_size = -1;
    long long saved_mtime = -1;
    FILE *f;
    int fields;

    if (sha1 == NULL || stat(iso, &st) != 0) {
        return 0;
    }
    f = fopen(RECORD_PATH, "r");
    if (f == NULL) {
        return 0;
    }
    fields = fscanf(f, "%47s %lld %lld", saved_sha1, &saved_size, &saved_mtime);
    fclose(f);
    return fields == 3 && strcmp(saved_sha1, sha1) == 0 && saved_size == (long long)st.st_size &&
           saved_mtime == (long long)st.st_mtime;
}

void ico_3ds_disc_remember_verified(const char *iso, const char *sha1)
{
    struct stat st;
    FILE *f;

    if (sha1 == NULL || stat(iso, &st) != 0) {
        return;
    }
    f = fopen(RECORD_PATH, "w");
    if (f == NULL) {
        return;
    }
    /* one line: SHA-1, size in bytes, modification time in seconds */
    fprintf(f, "%s %lld %lld\n", sha1, (long long)st.st_size, (long long)st.st_mtime);
    fclose(f);
}
