/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef FM1_AUDIO_OUTPUT_H
#define FM1_AUDIO_OUTPUT_H
#include "fm1.h"
/* Reset before start or while the audio ISR is excluded. */
void fm1_output_reset(void);
/* Finish one synthesized DMA block: master gain, USB, Bluetooth, USB recording.
 * Audio ISR only; output holds FM1_DMA_WORDS Q23 samples (board/fm1_audio.h). */
FM1_AUDIO_CODE void fm1_output_mix(int32_t *output);
#endif
