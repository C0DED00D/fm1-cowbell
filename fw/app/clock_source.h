/* SPDX-License-Identifier: GPL-3.0-only */
/* One clock source at a time. The FM-1 hears USB, the MIDI jack and Bluetooth together: the same clock coming in
 * on two of them would count twice (125 bpm read as 250). The first to send a running clock is followed until
 * it has been quiet for CLOCK_QUIET ms, then whichever sends next (M-VAVE's midi_router.c does the same). Notes are not
 * filtered here. Only the routing task calls this. */
#ifndef CLOCK_SOURCE_H
#define CLOCK_SOURCE_H
#include <stdint.h>

#define CLOCK_QUIET 2000u
#define CLOCK_GAP   250u                        /* ms: clocks closer than this are a running clock (24 a beat: 10 bpm) */
#define CLOCK_NONE  0xFFu
typedef struct { uint32_t seen; uint8_t src; uint32_t last[3]; } clock_src_t;   /* src: CLOCK_NONE at first */

/* 1: pass the message on. status: the message's first byte; now: ms. Only a running clock (two clocks within
 * CLOCK_GAP) chooses a source and keeps it: the FM-1 has seen stray clocks over Bluetooth (one every ~1.4 s),
 * which took the source from the MIDI jack's and, coming more often than every 2 s, held it. While nobody is
 * followed, everything passes (a start, then the first clocks: the downbeat is not lost) */
static inline int clock_accept(clock_src_t *c, unsigned source, uint32_t status, uint32_t now)
{
    int steady = 0;
    if (status != 0xF8u && status != 0xFAu && status != 0xFBu && status != 0xFCu)
        return 1;                               /* not the clock's */
    if (status == 0xF8u && source < 3u) { steady = now - c->last[source] < CLOCK_GAP; c->last[source] = now; }
    if (c->src != CLOCK_NONE && now - c->seen >= CLOCK_QUIET) c->src = CLOCK_NONE;
    if (c->src == CLOCK_NONE) {
        if (!steady) return 1;                  /* follows nobody yet */
        c->src = (uint8_t)source;
    }
    if (c->src != source) return 0;
    if (steady) c->seen = now;                  /* a stray clock does not keep it */
    return 1;
}
#endif
