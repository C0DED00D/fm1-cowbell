/* SPDX-License-Identifier: GPL-3.0-only */
/* A small settings record (up to 8 bytes) kept in one flash sector as a log: each save adds 16 bytes after the
 * last, so it needs no erase (which would stall the sound) until the sector is full, once in 256 saves. The last
 * valid record counts; one cut short by a power-off fails its CRC and the one before it is used.
 * The includer has fl_read / fl_write / fl_erase (0: done) and crc32_upd. Control task only. */
#ifndef SETTINGS_LOG_H
#define SETTINGS_LOG_H
#include <stdint.h>
#include <string.h>

#define SET_AT    0x4000u                       /* the free sector between the pattern store and the sample bank */
#define SET_SIZE  0x1000u
#define SET_MAGIC 0x45534243u                   /* "CBSE" */
#define SET_MAX   8u
typedef struct { uint32_t magic; uint8_t d[SET_MAX]; uint32_t crc; } set_rec_t;

/* the last valid record into *last (returns 1, 0: none); *end: where the next one goes, SET_SIZE: no room */
static int set_scan(set_rec_t *last, uint32_t *end)
{
    uint32_t at;
    int found = 0;
    *end = 0;
    for (at = 0; at < SET_SIZE; at += (uint32_t)sizeof(set_rec_t)) {
        set_rec_t r;
        const uint8_t *b = (const uint8_t *)&r;
        uint32_t i, blank = 1;
        if (fl_read(SET_AT + at, &r, sizeof r)) { *end = SET_SIZE; continue; }
        for (i = 0; i < sizeof r; i++) if (b[i] != 0xFFu) blank = 0;
        if (blank) continue;
        *end = at + (uint32_t)sizeof r;         /* past everything that is not blank, valid or not */
        if (r.magic == SET_MAGIC && crc32_upd(0, (const uint8_t *)&r, 12u) == r.crc) { *last = r; found = 1; }
    }
    return found;
}

static int settings_load(void *p, uint32_t n)
{
    set_rec_t r;
    uint32_t end;
    if (n > SET_MAX || !set_scan(&r, &end)) return -1;
    memcpy(p, r.d, n);
    return 0;
}

static int settings_save(const void *p, uint32_t n)
{
    set_rec_t r, old;
    uint32_t end;
    if (n > SET_MAX) return -1;
    memset(&r, 0, sizeof r);
    r.magic = SET_MAGIC;
    memcpy(r.d, p, n);
    r.crc = crc32_upd(0, (const uint8_t *)&r, 12u);
    if (set_scan(&old, &end) && !memcmp(&old, &r, sizeof r)) return 0;   /* as saved */
    if (end >= SET_SIZE) {
        if (fl_erase(SET_AT)) return -2;
        end = 0;
    }
    return fl_write(SET_AT + end, &r, sizeof r) ? -3 : 0;
}
#endif
