/* A decoder for Smacker films (SMK2 and SMK4), as Theme Hospital has them. Written from the published descriptions of
   the format. SPDX-License-Identifier: MIT */
#ifndef SMACKER_H
#define SMACKER_H
#include <stdint.h>
#ifndef SMK_QUICK
#define SMK_QUICK 12 /* bits looked up at once */
#endif
struct smk_tree { uint32_t *cell; int n, last[3]; uint32_t quick[1 << SMK_QUICK]; };
struct smk {
	int w, h, frames; unsigned us; /* microseconds a frame */ int doubled; /* each line is to be shown twice */
	int rate, stereo, bits; /* the sound of track 0; rate is 0 without any */
	uint32_t *size; uint8_t *type; long first; /* of each frame's packet, and where the first is in the file */
	uint8_t *px; uint8_t pal[256][3]; int newpal;
	short *x0, *x1; /* what changed in each band of four lines since the last smk_clean(): from, to; nothing if from >= to */
	int smk4; struct smk_tree mmap, mclr, full, kind;
};
/* head: the first bytes of the file, 104 at least. How many bytes there are before the first packet; 0: not a film. */
long smk_head_size(const uint8_t *head);
int smk_open(struct smk *s, const uint8_t *head, long size); /* all of those bytes; 0 if it is damaged */
void smk_close(struct smk *s);
/* The sound in a packet, as one channel of 16 bits; returns how many samples. most: room in out. */
int smk_sound(const struct smk *s, int frame, const uint8_t *p, long size, int16_t *out, int most);
void smk_picture(struct smk *s, int frame, const uint8_t *p, long size);
void smk_clean(struct smk *s);
#endif
