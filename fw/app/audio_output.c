/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "audio_output.h"
#include "fm1_engine_control.h"
#include "fm1_audio_io.h"
#include "fm1_audio.h"

/* The output goes by DMA blocks (FM1_DMA_FRAMES, 64), the SDK's USB and Bluetooth audio by its own (128): the
 * first DMA block of each pair reads a whole USB / Bluetooth block and mixes its first half, the second mixes the
 * rest and sends the pair's output to USB recording */
#define PAIR (FM1_BLOCK_FRAMES / FM1_DMA_FRAMES)
static unsigned output_gain, part;
static int usb_frames, bluetooth_frames;
static unsigned usb_left, usb_right;
static int32_t usb_pcm[FM1_BLOCK_WORDS] __attribute__((aligned(32)));
static int16_t bluetooth_pcm[FM1_BLOCK_WORDS] __attribute__((aligned(32)));
static int32_t recorded[FM1_BLOCK_WORDS] __attribute__((aligned(32)));

void fm1_output_reset(void) { output_gain = 0; part = 0; }
static inline __attribute__((always_inline)) int32_t limit(int64_t value)
{
    /* Bias signed 24-bit PCM into [0, 2^24). Unsigned arithmetic also
     * defines the check at the int64 limits, without two wide compares. */
    if (((uint64_t)value + 8388608U) >> 24)
        return value < 0 ? -8388608 : 8388607;
    return (int32_t)value;
}
FM1_AUDIO_CODE void fm1_output_mix(int32_t *output)
{
    if (!output) return;
    unsigned at = part * FM1_DMA_WORDS;
    if (part == 0) {                            /* a new SDK block: the gain's step, USB and Bluetooth in */
        unsigned target = fm1_engine_output_level();
        if (target > 127U) target = 127U;
        int delta = (int)target - (int)output_gain;
        output_gain = (unsigned)((int)output_gain + (delta > 8 ? 8 : delta < -8 ? -8 : delta));
        uint16_t usb_gain[2] = {0, 0};
        usb_frames = fm1_usb_audio_read(usb_pcm, FM1_BLOCK_FRAMES, usb_gain);
        usb_left = ((unsigned)usb_gain[0] * output_gain) >> 7;
        usb_right = ((unsigned)usb_gain[1] * output_gain) >> 7;
        bluetooth_frames = fm1_bluetooth_audio_read(bluetooth_pcm, FM1_BLOCK_FRAMES);
    }
    /* Accumulate USB before clipping, then add Bluetooth.
     * Discard the block if the USB stream resets. */
    for (unsigned i = 0; i < FM1_DMA_WORDS; ++i) {
        int64_t value = ((int64_t)output[i] * output_gain) >> 7;
        if (usb_frames == FM1_BLOCK_FRAMES)
            value += ((int64_t)usb_pcm[at + i] * ((i & 1U) ? usb_right : usb_left)) >> 7;
        output[i] = usb_frames == -2 ? 0 : limit(value);
    }
    if (bluetooth_frames == FM1_BLOCK_FRAMES) {
        /* output is already clipped to 24 bits. Adding signed 16-bit PCM
         * times at most 254 fits in 25 bits, so this stage needs no int64. */
        for (unsigned i = 0; i < FM1_DMA_WORDS; ++i) {
            int32_t value = output[i] + (int32_t)bluetooth_pcm[at + i] * (int32_t)(output_gain * 2U);
            output[i] = value > 8388607 ? 8388607 : value < -8388608 ? -8388608 : value;
        }
    }
    for (unsigned i = 0; i < FM1_DMA_WORDS; ++i) recorded[at + i] = output[i];
    if (++part < PAIR) return;
    part = 0;
    (void)fm1_usb_audio_write(recorded, FM1_BLOCK_FRAMES);
}
