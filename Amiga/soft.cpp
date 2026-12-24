/* Draws CorsixTH's sprites into an 8 bit picture of 640x480, one fixed palette. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <cmath>
enum { W = 640, H = 480, CLEAR = 255 };
Uint8 shim_pal[256][3]; bool shim_pal_new; Uint8 *shim_screen;
unsigned long shim_draws, shim_fills, shim_textures, shim_pixels; /* whole numbers: this is counted for every row */
static Uint8 *mix; /* half of each colour with half of another */
static SDL_Texture *target; static SDL_Rect clip = {0, 0, W, H}; static Uint8 dr, dg, db, da;
static Uint32 ckey[4096]; static Uint8 cval[4096];
int shim_pointer_base; /* colours base + 1 to 3 belong to the mouse pointer */
static int ncol; static Uint8 order[255], place[256]; static Sint16 green[255]; /* the palette by green, and where to start for each green */
/* The nearest colour, 3 * dr^2 + 6 * dg^2 + db^2, and of equally near ones the first. Looks from the
   same green outwards and stops once green alone is further away than the best so far. */
static Uint8 nearest(int r, int g, int b)
{
	Uint32 key = (Uint32)(r | g << 8 | b << 16) + 1; int h = (int)((key * 2654435761u) >> 20);
	if (ckey[h] == key) return cval[h];
	int best = 0, up = place[g], down = up - 1; long bd = 1L << 30;
	for (int side = 0; up < ncol || down >= 0; side ^= 1) {
		int k; if (side) { if (up >= ncol) continue; k = up++; } else { if (down < 0) continue; k = down--; }
		long y = g - green[k], d = 6 * y * y; if (d > bd) { if (side) up = ncol; else down = -1; continue; }
		int i = order[k]; long x = r - shim_pal[i][0], z = b - shim_pal[i][2]; d += 3 * x * x + z * z;
		if (d < bd || (d == bd && i < best)) { bd = d; best = i; }
	}
	ckey[h] = key; cval[h] = (Uint8)best; return (Uint8)best;
}
static Uint8 mixed[256]; /* which rows of mix are made */
void shim_palette(const Uint8 *p) /* 256 x 3, 6 bit */
{
	int n = 0; long least = 0x7fffffff;
	for (int i = 0; i < 256; i++) for (int k = 0; k < 3; k++) shim_pal[i][k] = (Uint8)((p[i * 3 + k] & 63) * 255 / 63);
	/* A sprite takes its three colours from places 1 to 3 of a group of 16: the group whose three the picture misses least. */
	for (int g = 0; g < 256; g += 16) {
		long miss = 0;
		for (int i = g + 1; i <= g + 3; i++) {
			long near = 0x7fffffff;
			for (int j = 0; j < 255; j++) if (j <= g || j > g + 3) { long x = shim_pal[i][0] - shim_pal[j][0], y = shim_pal[i][1] - shim_pal[j][1], z = shim_pal[i][2] - shim_pal[j][2], d = 3 * x * x + 6 * y * y + z * z; if (d < near) near = d; }
			miss += near;
		}
		if (miss < least) { least = miss; shim_pointer_base = g; }
	}
	for (int g = 0; g < 256; g++) { place[g] = (Uint8)n; for (int i = 0; i < 255; i++) if (shim_pal[i][1] == g && (i <= shim_pointer_base || i > shim_pointer_base + 3)) { order[n] = (Uint8)i; green[n++] = (Sint16)g; } }
	ncol = n; memset(ckey, 0, sizeof ckey); memset(mixed, 0, sizeof mixed); shim_pal_new = true;
}
static void mix_row(int a)
{
	Uint8 *m = mix + (a << 8);
	for (int b = 0; b < 256; b++) m[b] = nearest((shim_pal[a][0] + shim_pal[b][0]) >> 1, (shim_pal[a][1] + shim_pal[b][1]) >> 1, (shim_pal[a][2] + shim_pal[b][2]) >> 1);
	mixed[a] = 1;
}
static inline const Uint8 *mix_with(int a) { if (!mixed[a]) mix_row(a); return mix + (a << 8); }
static void need_mix(void) { if (!mix) mix = (Uint8 *)malloc(65536); }
static Uint8 *screen(void) { if (!shim_screen) { shim_screen = (Uint8 *)malloc(W * H + 64); memset(shim_screen, 0, W * H); } return shim_screen; }
SDL_Texture *SDL_CreateTexture(SDL_Renderer *, SDL_PixelFormat, SDL_TextureAccess a, int w, int h)
{
	SDL_Texture *t = new SDL_Texture; memset(t, 0, sizeof *t); t->w = w; t->h = h; t->alpha = t->r = t->g = t->b = 255; t->target = a == SDL_TEXTUREACCESS_TARGET;
	t->px = (Uint8 *)malloc((size_t)w * h); if (t->px) memset(t->px, CLEAR, (size_t)w * h); shim_textures++; return t;
}
void SDL_DestroyTexture(SDL_Texture *t) { if (t) { if (target == t) target = NULL; if (t->mirror) SDL_DestroyTexture(t->mirror); free(t->px); free(t->rows); delete t; } }
bool SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *, const void *p, int pitch)
{
	bool solid = true;
	if (!t->rows) t->rows = (Sint16 *)malloc(t->h * 3 * sizeof(Sint16));
	if (t->mirror) { SDL_DestroyTexture(t->mirror); t->mirror = NULL; }
	for (int y = 0; y < t->h; y++) {
		const Uint32 *s = (const Uint32 *)((const Uint8 *)p + y * pitch); Uint8 *d = t->px + y * t->w; int first = t->w, last = 0, n = 0;
		for (int x = 0; x < t->w; x++) { Uint32 c = s[x]; if ((c >> 24) < 96) { d[x] = CLEAR; solid = false; } else { d[x] = nearest(c & 255, c >> 8 & 255, c >> 16 & 255); if (x < first) first = x; last = x + 1; n++; } }
		t->rows[y * 3] = (Sint16)first; t->rows[y * 3 + 1] = (Sint16)last; t->rows[y * 3 + 2] = n == last - first; /* no holes */
	}
	t->solid = solid; return true;
}
bool SDL_SetTextureAlphaMod(SDL_Texture *t, Uint8 a) { t->alpha = a; return true; }
bool SDL_SetTextureColorMod(SDL_Texture *t, Uint8 r, Uint8 g, Uint8 b) { t->r = r; t->g = g; t->b = b; return true; }
bool SDL_SetRenderTarget(SDL_Renderer *, SDL_Texture *t) { target = t; return true; }
bool SDL_SetRenderDrawColor(SDL_Renderer *, Uint8 r, Uint8 g, Uint8 b, Uint8 a) { dr = r; dg = g; db = b; da = a; return true; }
bool SDL_SetRenderClipRect(SDL_Renderer *, const SDL_Rect *r)
{
	if (!r) { clip.x = clip.y = 0; clip.w = 4096; clip.h = 4096; } else clip = *r;
	return true;
}
static Uint8 *dest(int &dw, int &x0, int &y0, int &x1, int &y1)
{
	int dh; Uint8 *p; if (target) { p = target->px; dw = target->w; dh = target->h; } else { p = screen(); dw = W; dh = H; }
	x0 = clip.x < 0 ? 0 : clip.x; y0 = clip.y < 0 ? 0 : clip.y; x1 = clip.x + clip.w; y1 = clip.y + clip.h; if (x1 > dw) x1 = dw; if (y1 > dh) y1 = dh; return p;
}
bool SDL_RenderClear(SDL_Renderer *) { if (target) memset(target->px, da ? nearest(dr, dg, db) : CLEAR, (size_t)target->w * target->h); else memset(screen(), nearest(dr, dg, db), W * H); return true; }
bool SDL_RenderFillRect(SDL_Renderer *, const SDL_FRect *r)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1);
	if (r) { int a = (int)floorf(r->x), b = (int)floorf(r->y), c = (int)floorf(r->x + r->w), d = (int)floorf(r->y + r->h); if (a > x0) x0 = a; if (b > y0) y0 = b; if (c < x1) x1 = c; if (d < y1) y1 = d; }
	if (x1 <= x0 || y1 <= y0 || da < 64) return true;
	shim_fills++; Uint8 c = nearest(dr, dg, db);
	if (da >= 192) for (int y = y0; y < y1; y++) memset(p + y * dw + x0, c, x1 - x0);
	else { need_mix(); const Uint8 *m = mix_with(c); for (int y = y0; y < y1; y++) for (Uint8 *q = p + y * dw + x0, *e = q + (x1 - x0); q < e; q++) *q = m[*q]; }
	return true;
}
bool SDL_RenderLine(SDL_Renderer *, float ax, float ay, float bx, float by)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1), c = nearest(dr, dg, db); float dx = bx - ax, dy = by - ay; int n = (int)fmaxf(fabsf(dx), fabsf(dy)); if (n > 4000) n = 4000;
	for (int i = 0; i <= n; i++) { int x = (int)(ax + (n ? dx * i / n : 0)), y = (int)(ay + (n ? dy * i / n : 0)); if (x >= x0 && x < x1 && y >= y0 && y < y1) p[y * dw + x] = c; }
	return true;
}
static SDL_Texture *mirrored(SDL_Texture *t)
{
	SDL_Texture *m = new SDL_Texture; memset(m, 0, sizeof *m); m->w = t->w; m->h = t->h; m->alpha = 255; m->px = (Uint8 *)malloc((size_t)t->w * t->h); m->rows = (Sint16 *)malloc(t->h * 3 * sizeof(Sint16));
	for (int y = 0; y < t->h; y++) {
		const Uint8 *s = t->px + y * t->w + t->w; Uint8 *d = m->px + y * t->w, *e = d + t->w; while (d < e) *d++ = *--s;
		m->rows[y * 3] = (Sint16)(t->w - t->rows[y * 3 + 1]); m->rows[y * 3 + 1] = (Sint16)(t->w - t->rows[y * 3]); m->rows[y * 3 + 2] = t->rows[y * 3 + 2];
	}
	return t->mirror = m;
}
/* A picture, or a part of one, in its own size: each row has its first and last pixel and whether there are holes between. */
bool shim_blit(SDL_Texture *t, int sx, int sy, int sw, int sh, int X, int Y, int flip, bool half)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1); shim_draws++;
	if (!t->rows) return false;
	int fx = X > x0 ? X : x0, fy = Y > y0 ? Y : y0, lx = X + sw < x1 ? X + sw : x1, ly = Y + sh < y1 ? Y + sh : y1;
	if (fx >= lx || fy >= ly) return true;
	if (flip & 1) { sx = t->w - sx - sw; t = t->mirror ? t->mirror : mirrored(t); }
	if (half) need_mix();
	int row = flip & 2 ? sy + sh - 1 - (fy - Y) : sy + (fy - Y), step = flip & 2 ? -1 : 1, off = X - sx, tw = t->w;
	const Sint16 *r = t->rows + row * 3; const Uint8 *q = t->px + row * tw - off; Uint8 *o = p + fy * dw;
	for (int y = fy; y < ly; y++, r += step * 3, q += step * tw, o += dw) {
		int a = r[0] + off, b = r[1] + off; if (a < fx) a = fx; if (b > lx) b = lx; int n = b - a; if (n <= 0) continue;
		const Uint8 *u = q + a; Uint8 *d = o + a, *e = d + n; shim_pixels += n;
		if (half) { do { Uint8 c = *u++; if (c != CLEAR) *d = mix_with(c)[*d]; } while (++d < e); }
		else if (r[2]) {
			while (((size_t)d & 3) && d < e) *d++ = *u++;
			for (n = (int)(e - d) >> 4; n > 0; n--) { ((Uint32 *)d)[0] = ((const Uint32 *)u)[0]; ((Uint32 *)d)[1] = ((const Uint32 *)u)[1]; ((Uint32 *)d)[2] = ((const Uint32 *)u)[2]; ((Uint32 *)d)[3] = ((const Uint32 *)u)[3]; d += 16; u += 16; }
			while (d + 4 <= e) { *(Uint32 *)d = *(const Uint32 *)u; d += 4; u += 4; }
			while (d < e) *d++ = *u++;
		} else do { Uint8 c = *u++; if (c != CLEAR) *d = c; } while (++d < e);
	}
	return true;
}
static bool blit(SDL_Texture *t, const SDL_FRect *s, const SDL_FRect *d, int flip)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1);
	int sx = s ? (int)s->x : 0, sy = s ? (int)s->y : 0, sw = s ? (int)s->w : t->w, sh = s ? (int)s->h : t->h;
	int X, Y, dW, dH;
	if (d) { X = (int)floorf(d->x + 0.5f); Y = (int)floorf(d->y + 0.5f); dW = (int)(d->w + 0.5f); dH = (int)(d->h + 0.5f); } else { X = Y = 0; dW = W; dH = H; }
	shim_draws++; if (!t->px || sw <= 0 || sh <= 0 || dW <= 0 || dH <= 0 || X >= x1 || Y >= y1 || X + dW <= x0 || Y + dH <= y0) return true;
	int fx = X > x0 ? X : x0, fy = Y > y0 ? Y : y0, lx = X + dW < x1 ? X + dW : x1, ly = Y + dH < y1 ? Y + dH : y1;
	shim_pixels += (unsigned long)((lx - fx) * (ly - fy));
	bool half = t->alpha < 192; if (half) need_mix();
	if (dW == sw && dH == sh && t->rows) { shim_draws--; return shim_blit(t, sx, sy, sw, sh, X, Y, flip, half); }
	int stepx = (sw << 16) / dW, stepy = (sh << 16) / dH;
	for (int y = fy; y < ly; y++) {
		int v = (y - Y) * stepy >> 16; if (flip & 2) v = sh - 1 - v; const Uint8 *q = t->px + (sy + v) * t->w + sx; Uint8 *o = p + y * dw;
		for (int x = fx, u = (fx - X) * stepx; x < lx; x++, u += stepx) { int k = u >> 16; if (flip & 1) k = sw - 1 - k; Uint8 c = q[k]; if (c != CLEAR) o[x] = half ? mix_with(c)[o[x]] : c; }
	}
	return true;
}
bool SDL_RenderTexture(SDL_Renderer *, SDL_Texture *t, const SDL_FRect *s, const SDL_FRect *d) { return blit(t, s, d, 0); }
bool SDL_RenderTextureRotated(SDL_Renderer *, SDL_Texture *t, const SDL_FRect *s, const SDL_FRect *d, double, const SDL_FPoint *, SDL_FlipMode f) { return blit(t, s, d, (int)f); }
bool shim_shot(const char *name)
{
	FILE *f = fopen(name, "wb"); if (!f) return false; fprintf(f, "P6\n%d %d\n255\n", W, H);
	static Uint8 l[W * 3]; for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) memcpy(l + x * 3, shim_pal[screen()[y * W + x]], 3); fwrite(l, 3, W, f); } fclose(f); return true;
}
