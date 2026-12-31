/* SPDX-License-Identifier: MIT */
#include <stdlib.h>
#include <string.h>
#include "smacker.h"
static inline uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline uint32_t le16(const uint8_t *p)
{
#ifdef __m68k__
	return __builtin_bswap16(*(const uint16_t *)p);
#else
	return p[0] | (uint32_t)p[1] << 8;
#endif
}
/* Bits come lowest first. fill() makes sure of 16; after the end there are zeros. */
struct bits { const uint8_t *p, *end; uint32_t have; int n; };
static inline void fill(bits &b) { if (b.n < 16) { if (b.p + 1 < b.end) { b.have |= le16(b.p) << b.n; b.p += 2; } else if (b.p < b.end) b.have |= (uint32_t)*b.p++ << b.n; b.n += 16; } }
static inline uint32_t take(bits &b, int k) { fill(b); uint32_t v = b.have & ((1u << k) - 1); b.have >>= k; b.n -= k; return v; } /* up to 16 */
/* A small tree, for bytes: a cell is a leaf's value, or JOINT and the cell for a 1 bit; the next cell is for a 0. */
enum { JOINT = 0x80000000u };
struct byte_tree { uint32_t cell[512]; int n; uint16_t quick[256]; }; /* quick: length << 8 | value, or 0 */
static bool grow(bits &b, byte_tree &t, int depth)
{
	if (depth > 40 || t.n >= 511) return false;
	int me = t.n++;
	if (!take(b, 1)) { t.cell[me] = take(b, 8); return true; }
	if (!grow(b, t, depth + 1)) return false;
	t.cell[me] = JOINT | t.n; return grow(b, t, depth + 1);
}
static bool read_byte_tree(bits &b, byte_tree &t)
{
	t.n = 0;
	if (take(b, 1)) { if (!grow(b, t, 0)) return false; take(b, 1); } else { t.cell[0] = 0; t.n = 1; }
	for (int i = 0; i < 256; i++) { int c = 0, k = 0; while (k < 8 && (t.cell[c] & JOINT)) { c = i >> k & 1 ? (int)(t.cell[c] & ~JOINT) : c + 1; k++; } t.quick[i] = t.cell[c] & JOINT ? 0xffff : (uint16_t)(k << 8 | t.cell[c]); }
	return true;
}
static inline int get(bits &b, const byte_tree &t)
{
	fill(b); int q = t.quick[b.have & 255]; if (q != 0xffff) { q >>= 8; int v = t.quick[b.have & 255] & 255; b.have >>= q; b.n -= q; return v; }
	int c = 0; while (t.cell[c] & JOINT) { fill(b); c = b.have & 1 ? (int)(t.cell[c] & ~JOINT) : c + 1; b.have >>= 1; b.n--; } return (int)t.cell[c];
}
/* The four trees of a film have words, made of two bytes that have small trees of their own. Three of the leaves are not
   values: they stand for the last three different ones. */
struct growing { bits *b; byte_tree lo, hi; int most; uint32_t escape[3]; smk_tree *t; };
static bool grow(growing &g, int depth)
{
	smk_tree &t = *g.t; if (depth > 500 || t.n >= g.most) return false;
	int me = t.n++;
	if (!take(*g.b, 1)) {
		uint32_t v = get(*g.b, g.lo); v |= (uint32_t)get(*g.b, g.hi) << 8;
		for (int i = 0; i < 3; i++) if (v == g.escape[i]) { t.last[i] = me; v = 0; break; }
		t.cell[me] = v; return true;
	}
	if (!grow(g, depth + 1)) return false;
	t.cell[me] = JOINT | t.n; return grow(g, depth + 1);
}
static bool read_tree(bits &b, smk_tree &t, uint32_t bytes)
{
	int most = (int)((bytes + 3) >> 2); if (most < 1 || most > 0x100000) return false; t.n = 0; t.last[0] = t.last[1] = t.last[2] = -1;
	t.cell = (uint32_t *)malloc((most + 4) * sizeof *t.cell); if (!t.cell) return false;
	if (take(b, 1)) {
		growing *g = (growing *)malloc(sizeof *g); if (!g) return false; g->b = &b; g->t = &t; g->most = most;
		bool ok = read_byte_tree(b, g->lo) && read_byte_tree(b, g->hi); for (int i = 0; i < 3; i++) g->escape[i] = take(b, 16);
		ok = ok && grow(*g, 0); free(g); if (!ok) return false; take(b, 1);
	} else { t.cell[0] = 0; t.n = 1; }
	for (int i = 0; i < 3; i++) if (t.last[i] < 0) { t.last[i] = t.n; t.cell[t.n++] = 0; }
	for (int i = 0; i < 1 << SMK_QUICK; i++) { uint32_t c = 0, k = 0; while (k < SMK_QUICK && (t.cell[c] & JOINT)) { c = i >> k & 1 ? t.cell[c] & ~JOINT : c + 1; k++; } t.quick[i] = c << 4 | k; }
	return true;
}
static inline uint32_t get(bits &b, smk_tree &t)
{
	fill(b); uint32_t q = t.quick[b.have & ((1 << SMK_QUICK) - 1)], h = b.have, *cell = t.cell, *at = cell + (q >> 4), v; int k = q & 15, n = b.n - k; h >>= k;
	if ((v = *at) & JOINT) for (;;) { /* the few long ones: one bit after another */
		if (!n) { b.have = h; b.n = n; fill(b); h = b.have; n = b.n; }
		at = h & 1 ? cell + (v & ~JOINT) : at + 1; h >>= 1; n--; if (!((v = *at) & JOINT)) break;
	}
	b.have = h; b.n = n;
	uint32_t *l = cell + t.last[0]; if (v != *l) { uint32_t *m = cell + t.last[1]; cell[t.last[2]] = *m; *m = *l; *l = v; }
	return v;
}
static void forget(smk_tree &t) { for (int i = 0; i < 3; i++) t.cell[t.last[i]] = 0; }
long smk_head_size(const uint8_t *h)
{
	if (memcmp(h, "SMK2", 4) && memcmp(h, "SMK4", 4)) return 0;
	uint32_t n = le32(h + 12) + (le32(h + 20) & 1), trees = le32(h + 52); if (n > 100000 || trees > 0x400000) return 0;
	return (long)(104 + n * 5 + trees);
}
int smk_open(struct smk *s, const uint8_t *h, long size)
{
	memset(s, 0, sizeof *s); long need = size >= 104 ? smk_head_size(h) : 0; if (!need || need > size) return 0;
	s->smk4 = h[3] == '4'; s->w = (int)le32(h + 4); s->h = (int)le32(h + 8); s->frames = (int)le32(h + 12); s->doubled = le32(h + 20) & 6 ? 1 : 0;
	int32_t f = (int32_t)le32(h + 16); s->us = f > 0 ? f * 1000u : f < 0 ? (uint32_t)-f * 10u : 100000u; int all = s->frames + (int)(le32(h + 20) & 1);
	if (s->w < 4 || s->w > 640 || s->h < 4 || s->h > 480 || (s->w & 3) || (s->h & 3) || !s->frames) return 0;
	uint32_t a = le32(h + 72); if ((a & 0xc0000000u) == 0xc0000000u && !(a & 0x0c000000u)) { s->rate = a & 0xffffff; s->bits = a >> 29 & 1 ? 16 : 8; s->stereo = a >> 28 & 1; }
	s->size = (uint32_t *)malloc(all * 4); s->type = (uint8_t *)malloc(all); s->px = (uint8_t *)calloc(s->w, s->h); s->x0 = (short *)calloc(s->h / 4 * 2, sizeof(short)); s->first = need;
	if (!s->size || !s->type || !s->px || !s->x0) { smk_close(s); return 0; }
	s->x1 = s->x0 + s->h / 4;
	for (int i = 0; i < all; i++) { s->size[i] = le32(h + 104 + i * 4) & ~3u; s->type[i] = h[104 + all * 4 + i]; }
	bits b = { h + 104 + all * 5, h + need, 0, 0 };
	if (!read_tree(b, s->mmap, le32(h + 56)) || !read_tree(b, s->mclr, le32(h + 60)) || !read_tree(b, s->full, le32(h + 64)) || !read_tree(b, s->kind, le32(h + 68))) { smk_close(s); return 0; }
	return 1;
}
void smk_close(struct smk *s) { free(s->size); free(s->type); free(s->px); free(s->x0); free(s->mmap.cell); free(s->mclr.cell); free(s->full.cell); free(s->kind.cell); memset(s, 0, sizeof *s); }
void smk_clean(struct smk *s) { for (int i = 0; i < s->h / 4; i++) s->x0[i] = s->x1[i] = 0; }
/* The parts of a packet: the palette, if there is one, the sound of up to seven tracks, and the picture. */
static const uint8_t *skip_palette(const struct smk *s, int f, const uint8_t *p, const uint8_t *end) { return s->type[f] & 1 && p < end ? p + *p * 4 : p; }
int smk_sound(const struct smk *s, int f, const uint8_t *p, long size, int16_t *out, int most)
{
	const uint8_t *end = p + size; p = skip_palette(s, f, p, end);
	if (!(s->type[f] & 2) || !s->rate || p + 8 > end) return 0;
	uint32_t n = le32(p); if (n < 9 || n > (uint32_t)(end - p)) return 0;
	uint32_t plain = le32(p + 4); bits b = { p + 8, p + n, 0, 0 }; if (!take(b, 1)) return 0;
	int two = (int)take(b, 1), wide = (int)take(b, 1), count = (int)(plain >> (two + wide)); static byte_tree t[4]; /* not on the stack */
	if (count > most) count = most; if (count < 1) return 0;
	for (int i = 0; i < 1 << (two + wide); i++) if (!read_byte_tree(b, t[i])) return 0;
	int v[2] = { 0, 0 };
	if (wide) {
		for (int i = two; i >= 0; i--) { int hi = (int)take(b, 8); v[i] = hi << 8 | (int)take(b, 8); }
		int16_t *o = out, *e = out + count;
		if (two) for (;;) {
			*o++ = (int16_t)(((int16_t)v[0] + (int16_t)v[1]) >> 1); if (o == e) break;
			int d = get(b, t[0]); v[0] += d | get(b, t[1]) << 8; d = get(b, t[2]); v[1] += d | get(b, t[3]) << 8;
		} else for (;;) { *o++ = (int16_t)v[0]; if (o == e) break; int d = get(b, t[0]); v[0] += d | get(b, t[1]) << 8; }
	} else {
		for (int i = two; i >= 0; i--) v[i] = (int)take(b, 8);
		for (int i = 0; i < count; i++) {
			if (i) { v[0] += get(b, t[0]); if (two) v[1] += get(b, t[1]); }
			out[i] = (int16_t)(two ? ((v[0] & 255) + (v[1] & 255) - 256) * 128 : ((v[0] & 255) - 128) * 256);
		}
	}
	return count;
}
static void new_palette(struct smk *s, const uint8_t *p, const uint8_t *end)
{
	uint8_t old[256][3]; memcpy(old, s->pal, sizeof old); if (end > p + *p * 4) end = p + *p * 4; p++;
	for (int i = 0; i < 256 && p < end;) {
		int c = *p++;
		if (c & 0x80) i += (c & 127) + 1;
		else if (c & 0x40) { int n = (c & 63) + 1, k = p < end ? *p++ : 0; for (; n > 0 && i < 256 && k < 256; n--, i++, k++) memcpy(s->pal[i], old[k], 3); }
		else { if (p + 2 > end) break; uint8_t *q = s->pal[i++]; c &= 63; q[0] = (uint8_t)(c << 2 | c >> 4); c = *p++ & 63; q[1] = (uint8_t)(c << 2 | c >> 4); c = *p++ & 63; q[2] = (uint8_t)(c << 2 | c >> 4); }
	}
	s->newpal = 1;
}
void smk_picture(struct smk *s, int f, const uint8_t *p, long size)
{
	const uint8_t *end = p + size; if (s->type[f] & 1 && p < end && *p) new_palette(s, p, end); p = skip_palette(s, f, p, end);
	for (int k = 0; k < 7; k++) if (s->type[f] >> (k + 1) & 1) { if (p + 4 > end) return; uint32_t n = le32(p); if (n < 4 || n > (uint32_t)(end - p)) return; p += n; }
	if (p >= end) return;
	bits b = { p, end, 0, 0 }; const int w = s->w, across = w >> 2, bands = s->h >> 2, skip = w * 3; int left = across, band = 0; uint8_t *o = s->px;
	forget(s->mmap); forget(s->mclr); forget(s->full); forget(s->kind);
	while (band < bands) {
		uint32_t kind = get(b, s->kind); int run = (kind >> 2 & 63) + 1; if (run > 59) run = 128 << (run - 60);
		const int what = kind & 3; int mode = 0; if (what == 1 && s->smk4) { if (take(b, 1)) mode = 1; else if (take(b, 1)) mode = 2; }
		while (run > 0 && band < bands) {
			int n = run < left ? run : left, at = across - left; run -= n; left -= n;
			if (what != 2) { short *a = s->x0 + band, *z = s->x1 + band; if (*a >= *z) { *a = (short)(at * 4); *z = (short)((at + n) * 4); } else { if (at * 4 < *a) *a = (short)(at * 4); if ((at + n) * 4 > *z) *z = (short)((at + n) * 4); } }
			switch (what) {
			case 0: /* two colours and which of them for each pixel */
				for (; n > 0; n--, o += 4) {
					uint32_t c = get(b, s->mclr), m = get(b, s->mmap); const uint8_t two[2] = { (uint8_t)c, (uint8_t)(c >> 8) }; uint8_t *q = o;
					for (int y = 0; y < 4; y++, q += w, m >>= 4) { q[0] = two[m & 1]; q[1] = two[m >> 1 & 1]; q[2] = two[m >> 2 & 1]; q[3] = two[m >> 3 & 1]; }
				}
				break;
			case 1:
				for (; n > 0; n--, o += 4) {
					uint8_t *q = o;
					if (mode == 0) for (int y = 0; y < 4; y++, q += w) { uint32_t c = get(b, s->full); q[2] = (uint8_t)c; q[3] = (uint8_t)(c >> 8); c = get(b, s->full); q[0] = (uint8_t)c; q[1] = (uint8_t)(c >> 8); }
					else if (mode == 1) for (int y = 0; y < 2; y++, q += w * 2) { uint32_t c = get(b, s->full); q[0] = q[1] = q[w] = q[w + 1] = (uint8_t)c; q[2] = q[3] = q[w + 2] = q[w + 3] = (uint8_t)(c >> 8); }
					else for (int y = 0; y < 2; y++, q += w * 2) { uint32_t c = get(b, s->full); q[2] = q[w + 2] = (uint8_t)c; q[3] = q[w + 3] = (uint8_t)(c >> 8); c = get(b, s->full); q[0] = q[w] = (uint8_t)c; q[1] = q[w + 1] = (uint8_t)(c >> 8); }
				}
				break;
			case 2: o += n * 4; break;
			default: { uint8_t *q = o; for (int y = 0; y < 4; y++, q += w) memset(q, (int)(kind >> 8), n * 4); o += n * 4; }
			}
			if (!left) { left = across; band++; o += skip; }
		}
	}
}
