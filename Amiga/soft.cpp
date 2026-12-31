/* Draws CorsixTH's sprites into an 8 bit picture of 640x480, one fixed palette. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <cmath>
#include <zlib.h>
#include "plat.h"
enum { W = 640, H = 480, CLEAR = 255 };
Uint8 shim_pal[256][3]; bool shim_pal_new; Uint8 *shim_screen;
unsigned long shim_draws, shim_fills, shim_textures, shim_pixels; /* whole numbers: this is counted for every row */
static Uint8 *mix; /* half of each colour with half of another */
static SDL_Texture *target; static SDL_Rect clip = {0, 0, W, H}; static Uint8 dr, dg, db, da;
static bool all = true; /* the next picture is drawn whole */
int shim_filming; static Uint8 (*shown_pal)[3] = shim_pal; /* a film has colours of its own */
int shim_pointer_base; /* colours base + 1 to 3 belong to the mouse pointer */
/* The full-screen books and boards have palettes of their own. Each palette of the game is a set of colours here, the main
   one is number 0, and a texture is made in the colours it came with. When a picture that fills the screen covers all
   else, the screen takes its colours, and what is drawn over it in others is changed to the nearest of them. */
struct Colours {
	Uint8 rgb[256][3], from[256][3]; /* from: as the game has them */
	int ncol; Uint8 order[255], place[256]; Sint16 green[255]; /* by green, and where to start for each green */
	Uint32 ckey[4096]; Uint8 cval[4096];
};
enum { SETS = 48 };
static Colours *set[SETS], *now_in; static int nset, scene, making; /* the screen's colours, and those of the texture that is made next */
static Uint8 change[SETS][256]; static bool change_ok[SETS]; /* from each set to that of the screen */
/* The nearest colour, 3 * dr^2 + 6 * dg^2 + db^2, and of equally near ones the first. Looks from the
   same green outwards and stops once green alone is further away than the best so far. */
static Uint8 nearest(int r, int g, int b)
{
	Colours &s = *now_in; Uint32 key = (Uint32)(r | g << 8 | b << 16) + 1; int h = (int)((key * 2654435761u) >> 20);
	if (s.ckey[h] == key) return s.cval[h];
	int best = 0, up = s.place[g], down = up - 1; long bd = 1L << 30;
	for (int side = 0; up < s.ncol || down >= 0; side ^= 1) {
		int k; if (side) { if (up >= s.ncol) continue; k = up++; } else { if (down < 0) continue; k = down--; }
		long y = g - s.green[k], d = 6 * y * y; if (d > bd) { if (side) up = s.ncol; else down = -1; continue; }
		int i = s.order[k]; long x = r - s.rgb[i][0], z = b - s.rgb[i][2]; d += 3 * x * x + z * z;
		if (d < bd || (d == bd && i < best)) { bd = d; best = i; }
	}
	s.ckey[h] = key; s.cval[h] = (Uint8)best; return (Uint8)best;
}
static bool pointers(int i) { return i > shim_pointer_base && i <= shim_pointer_base + 3; }
static void sort_colours(Colours &s)
{
	int n = 0; for (int g = 0; g < 256; g++) { s.place[g] = (Uint8)n; for (int i = 0; i < 255; i++) if (s.rgb[i][1] == g && !pointers(i)) { s.order[n] = (Uint8)i; s.green[n++] = (Sint16)g; } }
	s.ncol = n; memset(s.ckey, 0, sizeof s.ckey);
}
static long apart(const Uint8 *a, const Uint8 *b) { long x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return 3 * x * x + 6 * y * y + z * z; }
static void forget_keeps(void);
static Uint8 mixed[256]; /* which rows of mix are made */
void shim_palette(const Uint8 *p) /* 256 x 3, 6 bit */
{
	long least = 0x7fffffff; if (!set[0]) { set[0] = (Colours *)calloc(1, sizeof(Colours)); nset = 1; } now_in = set[0];
	for (int i = 0; i < 256; i++) for (int k = 0; k < 3; k++) shim_pal[i][k] = (Uint8)((p[i * 3 + k] & 63) * 255 / 63);
	memcpy(set[0]->from, shim_pal, sizeof shim_pal);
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
#ifdef __amigaos__
	if (plat_card() && shim_pointer_base != 16) { /* graphics card drivers know only the usual place: swap the two groups */
		for (int i = 1; i <= 3; i++) for (int k = 0; k < 3; k++) { Uint8 c = shim_pal[16 + i][k]; shim_pal[16 + i][k] = shim_pal[shim_pointer_base + i][k]; shim_pal[shim_pointer_base + i][k] = c; }
		shim_pointer_base = 16;
	}
#endif
	memcpy(set[0]->rgb, shim_pal, sizeof shim_pal); sort_colours(*set[0]); scene = 0; forget_keeps(); memset(change_ok, 0, sizeof change_ok); memset(mixed, 0, sizeof mixed); shim_pal_new = true; all = true;
}
/* The next texture comes from a picture with these colours (as pixels of 32 bits; NULL: the main ones). */
void shim_texture_colours(const Uint32 *c)
{
	making = 0; if (!c || !nset) return; Uint8 rgb[256][3];
	for (int i = 0; i < 256; i++) { rgb[i][0] = c[i] & 255; rgb[i][1] = c[i] >> 8 & 255; rgb[i][2] = c[i] >> 16 & 255; }
	for (int k = 0; k < nset; k++) { int i = 0; for (; i < 255; i++) if (c[i] >> 24 && (abs(set[k]->from[i][0] - rgb[i][0]) > 4 || abs(set[k]->from[i][1] - rgb[i][1]) > 4 || abs(set[k]->from[i][2] - rgb[i][2]) > 4)) break; if (i == 255) { making = k; return; } }
	int i = 0; now_in = set[0]; for (; i < 255; i++) if (c[i] >> 24 && apart(set[0]->rgb[nearest(rgb[i][0], rgb[i][1], rgb[i][2])], rgb[i]) > 160) break;
	now_in = set[scene]; if (i == 255 || nset == SETS) return; /* only the main colours in another order */
	Colours *s = (Colours *)calloc(1, sizeof(Colours)); if (!s) return;
	memcpy(s->from, rgb, sizeof rgb); memcpy(s->rgb, rgb, sizeof rgb); memset(s->rgb[255], 0, 3);
	for (int g = shim_pointer_base + 1; g <= shim_pointer_base + 3; g++) { /* the pointer's three places get the colours that are missed least */
		long least = 0x7fffffff; int which = g;
		for (int i = 0; i < 255; i++) if (!pointers(i) || i >= g) {
			long near = 0x7fffffff; for (int j = 0; j < 255; j++) if (j != i && (!pointers(j) || j > g)) { long d = apart(s->rgb[i], s->rgb[j]); if (d < near) near = d; }
			if (near < least) { least = near; which = i; }
		}
		for (int k = 0; k < 3; k++) { Uint8 v = s->rgb[g][k]; s->rgb[g][k] = s->rgb[which][k]; s->rgb[which][k] = v; }
	}
	sort_colours(*s); making = nset; set[nset++] = s;
}
static const Uint8 *change_from(int k)
{
	Uint8 *t = change[k]; if (change_ok[k]) return t; change_ok[k] = true;
	for (int i = 0; i < 255; i++) t[i] = nearest(set[k]->rgb[i][0], set[k]->rgb[i][1], set[k]->rgb[i][2]);
	t[255] = CLEAR; return t;
}
static void mix_row(int a)
{
	Uint8 *m = mix + (a << 8);
	for (int b = 0; b < 256; b++) m[b] = nearest((shim_pal[a][0] + shim_pal[b][0]) >> 1, (shim_pal[a][1] + shim_pal[b][1]) >> 1, (shim_pal[a][2] + shim_pal[b][2]) >> 1);
	mixed[a] = 1;
}
static inline const Uint8 *mix_with(int a) { if (!mixed[a]) mix_row(a); return mix + (a << 8); }
static void need_mix(void) { if (!mix) mix = (Uint8 *)malloc(65536); }
/* The picture is not drawn at once: the draws are noted down. At the end each block of 32 x 16 pixels has a sum
   over all draws that touch it, and only the blocks whose sum is not that of the last picture are drawn again. */
enum { BX = W / 32, BY = H / 16 };
enum { BLIT, SCALED, FILL, LINE };
struct Draw { SDL_Texture *t; Uint32 serial; Uint8 kind, flip, half, c; Sint16 x0, y0, x1, y1; union { struct { int sx, sy, sw, sh, X, Y, dW, dH; }; float f[4]; }; }; /* x0 to y1: what can be seen of it */
static Draw *list, *before; static int nlist, maxlist, nbefore, maxbefore; /* before: the draws of the last picture */
static int viewx, viewy, movex, movey; static bool seen, before_ok; /* where the map is, and how far it moved since the last picture */
void shim_view(int x, int y) { if (seen) { movex += viewx - x; movey += viewy - y; } viewx = x; viewy = y; seen = true; }
static Uint8 *spare; static bool noting, direct; /* direct: this picture is drawn at once after all */
static Uint32 sums[2][BX * BY], *sum = sums[0], *last = sums[1];  static Uint32 serial, picture = 1;
static SDL_Texture *gone, *gone_before; /* deleted, but this picture may still need them, or the next one if it moves this one along */
int shim_slidx, shim_slidy; /* how far the map in the picture moved, if the rest of it is what it was */
int shim_nbox; short shim_box[64][4]; /* what the last picture changed: x0, y0, x1, y1 */
static void paint(int from, int x0, int y0, int x1, int y1);
static void flush_direct(void) { if (noting && !direct) { direct = all = true; paint(0, 0, 0, W, H); nlist = 0; } }
static Uint8 *screen(void) { if (!shim_screen) { shim_screen = (Uint8 *)malloc(W * H + 64); memset(shim_screen, 0, W * H); } return shim_screen; }
SDL_Texture *SDL_CreateTexture(SDL_Renderer *, SDL_PixelFormat, SDL_TextureAccess a, int w, int h)
{
	SDL_Texture *t = new SDL_Texture; memset(t, 0, sizeof *t); t->w = w; t->h = h; t->alpha = t->r = t->g = t->b = 255; t->serial = ++serial; t->target = a == SDL_TEXTUREACCESS_TARGET; t->set = (Uint8)scene;
	t->px = (Uint8 *)malloc((size_t)w * h); if (t->px) memset(t->px, CLEAR, (size_t)w * h); shim_textures++; return t;
}
static bool floor_ok; /* the noted draws of the floor can be used again: see shim_floor_again */
static void drop(SDL_Texture *t) { if (t->floor) floor_ok = false; if (t->kept) forget_keeps(); if (t->mirror) drop(t->mirror); if (t->conv) drop(t->conv); free(t->px); free(t->rows); delete t; }
static void drop_gone(void) { while (gone_before) { SDL_Texture *n = gone_before->next; drop(gone_before); gone_before = n; } gone_before = gone; gone = NULL; }
void SDL_DestroyTexture(SDL_Texture *t) { if (t) { if (target == t) target = NULL; if (t->floor) floor_ok = false; if (t->kept) forget_keeps(); if (noting ? !direct : before_ok && t->used + 1 >= picture) { t->next = gone; gone = t; } else drop(t); } }
static void renew(SDL_Texture *t) { if (t->floor) floor_ok = false; if (t->kept) forget_keeps(); if (t->used == picture) flush_direct(); t->serial = ++serial; } /* its pixels change */
bool SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *, const void *p, int pitch)
{
	int holes = 0; renew(t); t->set = (Uint8)making; now_in = set[making]; making = 0;
	if (!t->rows) t->rows = (Sint16 *)malloc(t->h * 3 * sizeof(Sint16));
	if (t->mirror) { drop(t->mirror); t->mirror = NULL; } if (t->conv) { drop(t->conv); t->conv = NULL; }
	const bool whole = t->w == W && t->h == H; /* a few of the pictures of the whole screen have stray holes in them */
	for (int y = 0; y < t->h; y++) {
		const Uint32 *s = (const Uint32 *)((const Uint8 *)p + y * pitch); Uint8 *d = t->px + y * t->w; int first = t->w, last = 0, n = 0;
		for (int x = 0; x < t->w; x++) { Uint32 c = s[x]; if ((c >> 24) < 96) { d[x] = CLEAR; holes++; } else { d[x] = nearest(c & 255, c >> 8 & 255, c >> 16 & 255); if (x < first) first = x; last = x + 1; n++; } }
		t->rows[y * 3] = (Sint16)first; t->rows[y * 3 + 1] = (Sint16)last; t->rows[y * 3 + 2] = n == last - first; /* no holes */
	}
	if (whole && holes && holes < 1000) {
		const Uint8 black = nearest(0, 0, 0); for (int i = 0; i < W * H; i++) if (t->px[i] == CLEAR) t->px[i] = black;
		for (int y = 0; y < H; y++) { t->rows[y * 3] = 0; t->rows[y * 3 + 1] = W; t->rows[y * 3 + 2] = 1; } holes = 0;
	}
	t->solid = !holes; now_in = set[scene]; return true;
}
/* A texture in the screen's colours */
static SDL_Texture *in_scene(SDL_Texture *t)
{
	if (t->conv) { if (t->conv->set == scene) return t->conv; drop(t->conv); }
	SDL_Texture *m = new SDL_Texture; *m = *t; m->mirror = m->next = m->conv = NULL; m->set = (Uint8)scene; m->floor = m->kept = false; const size_t n = (size_t)t->w * t->h;
	m->px = (Uint8 *)malloc(n); m->rows = NULL; if (t->rows) { m->rows = (Sint16 *)malloc(t->h * 3 * sizeof(Sint16)); memcpy(m->rows, t->rows, t->h * 3 * sizeof(Sint16)); }
	const Uint8 *c = change_from(t->set), *s = t->px; for (Uint8 *d = m->px, *e = d + n; d < e;) *d++ = c[*s++];
	return t->conv = m;
}
/* A PNG picture (8 bits, red green blue, with or without a fourth) in the game's colours, with a pattern of 4 x 4 dots
   for what lies between two of them. Line by line, so that the whole is never there in full colour. */
SDL_Surface *SDL_LoadPNG_IO(SDL_IOStream *in, bool close)
{
	static const Sint8 dots[16] = { -15, 1, -11, 5, 9, -7, 13, -3, -9, 7, -13, 3, 15, -1, 11, -5 };
	const Uint8 *p = in->base, *end = p + in->size; SDL_Surface *t = new SDL_Surface; memset(t, 0, sizeof *t); t->w = W; t->h = H; t->pitch = W;
	now_in = set[0]; int n = 0, y = 0; Uint8 *a = NULL, *b = NULL; z_stream z; memset(&z, 0, sizeof z); bool open = false;
	if (in->size > 33 && !memcmp(p, "\211PNG\r\n\032\n", 8)) for (p += 8; p + 12 <= end;) {
		Uint32 size = (Uint32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; const Uint8 *d = p + 8; if (size > (Uint32)(end - d - 4)) break; p = d + size + 4;
		if (!memcmp(d - 4, "IHDR", 4) && size >= 13) {
			int w = d[2] << 8 | d[3], h = d[6] << 8 | d[7]; if (d[0] | d[1] | d[4] | d[5] || !w || !h || d[8] != 8 || (d[9] != 2 && d[9] != 6) || d[12]) break;
			n = d[9] == 6 ? 4 : 3; t->w = t->pitch = w; t->h = h; t->pixels = malloc((size_t)w * h); a = (Uint8 *)calloc(w * n + 1, 1); b = (Uint8 *)calloc(w * n + 1, 1);
			if (!t->pixels || !a || !b || inflateInit(&z) != Z_OK) break; memset(t->pixels, 0, (size_t)w * h); open = true; z.next_out = a; z.avail_out = w * n + 1;
		} else if (!memcmp(d - 4, "IDAT", 4) && open) {
			z.next_in = (Bytef *)d; z.avail_in = size; const int len = t->w * n;
			while (y < t->h) {
				int e = inflate(&z, Z_NO_FLUSH); if (z.avail_out) { if (e != Z_OK || !z.avail_in) break; continue; }
				Uint8 *c = a + 1, *u = b + 1; int i = 0;
				switch (a[0]) { /* how the line was foretold from its neighbours */
				case 1: for (i = n; i < len; i++) c[i] += c[i - n]; break;
				case 2: for (; i < len; i++) c[i] += u[i]; break;
				case 3: for (; i < len; i++) c[i] += ((i >= n ? c[i - n] : 0) + u[i]) >> 1; break;
				case 4: for (; i < len; i++) { int l = i >= n ? c[i - n] : 0, o = u[i], q = i >= n ? u[i - n] : 0, x = abs(o - q), v = abs(l - q), r = abs(l + o - 2 * q); c[i] += x <= v && x <= r ? l : v <= r ? o : q; }
				}
				Uint8 *o = (Uint8 *)t->pixels + y * t->w; const Sint8 *dot = dots + (y & 3) * 4;
				for (int x = 0; x < t->w; x++, c += n) {
					int k = dot[x & 3], r = c[0] + k, g = c[1] + k, l = c[2] + k; r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; l = l < 0 ? 0 : l > 255 ? 255 : l;
					o[x] = n == 4 && c[3] < 128 ? (Uint8)CLEAR : nearest(r & 0xf8 | 4, g & 0xf8 | 4, l & 0xf8 | 4);
				}
				y++; c = a; a = b; b = c; z.next_out = a; z.avail_out = len + 1;
			}
		}
	}
	if (open) inflateEnd(&z); free(a); free(b); if (close) SDL_CloseIO(in);
	now_in = set[scene]; return t;
}
SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *r, SDL_Surface *s)
{
	SDL_Texture *t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, s->w, s->h); t->set = 0; if (!s->pixels || !t->px) return t;
	memcpy(t->px, s->pixels, (size_t)s->w * s->h); t->rows = (Sint16 *)malloc(t->h * 3 * sizeof(Sint16)); t->solid = true;
	for (int y = 0; y < t->h; y++) {
		const Uint8 *q = t->px + y * t->w; int first = t->w, last = 0, n = 0; for (int x = 0; x < t->w; x++) if (q[x] != CLEAR) { if (x < first) first = x; last = x + 1; n++; }
		t->rows[y * 3] = (Sint16)first; t->rows[y * 3 + 1] = (Sint16)last; t->rows[y * 3 + 2] = n == last - first; if (n < t->w) t->solid = false;
	}
	return t;
}
bool SDL_SetTextureAlphaMod(SDL_Texture *t, Uint8 a) { t->alpha = a; return true; }
bool SDL_SetTextureColorMod(SDL_Texture *t, Uint8 r, Uint8 g, Uint8 b) { t->r = r; t->g = g; t->b = b; return true; }
bool SDL_SetRenderTarget(SDL_Renderer *, SDL_Texture *t)
{
	if (t) { renew(t); if (t->set != scene) { const Uint8 *c = change_from(t->set); for (Uint8 *d = t->px, *e = d + (size_t)t->w * t->h; d < e; d++) *d = c[*d]; t->set = (Uint8)scene; } } else if (target) renew(target);
	target = t; return true;
}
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
static void add_sums(const Draw &d, int mx, int my, Uint32 *sum);
static void note(const Draw &d)
{
	if (nlist == maxlist) { maxlist = maxlist ? maxlist * 2 : 2048; list = (Draw *)realloc(list, maxlist * sizeof *list); }
	Draw &e = list[nlist++]; e = d; if (d.t) { d.t->used = picture; e.serial = d.t->serial; } else e.serial = 0;
	add_sums(e, 0, 0, sum);
}
/* The sums for a large draw (more than 64 wide: not the many pieces of the map). In a block that it covers wholly nothing of what is below can be seen, so the sum starts anew:
   the panel and the windows stay as they are when the map moves below them. X, Y: where the texture's first pixel would be. */
static void add_large(const Draw &d, int X, int Y, int x0, int y0, int x1, int y1, Uint32 h, Uint32 *sum)
{
	for (int y = y0 >> 4; y <= (y1 - 1) >> 4; y++) {
		int from = x0, to = x1; const int top = y * 16; /* what is covered in all of the block's lines */
		if (top < y0 || top + 16 > y1) to = from;
		else if (d.kind == BLIT && !d.t->solid) for (const Sint16 *r = d.t->rows + (top - Y) * 3, *e = r + 48; r < e; r += 3) { if (!r[2]) { to = from; break; } if (r[0] + X > from) from = r[0] + X; if (r[1] + X < to) to = r[1] + X; }
		Uint32 *q = sum + y * BX;
		for (int x = x0 >> 5; x <= (x1 - 1) >> 5; x++) if (x * 32 >= from && x * 32 + 32 <= to) q[x] = h; else { Uint32 v = q[x]; q[x] = (v << 5) + v + h; }
	}
}
/* The panel is made of solid strips side by side. Those that follow each other and have the same height count as one here. */
static struct { int n, x0, x1, y0, y1; const Uint32 *of; struct { int x0, x1; Uint32 h; } s[64]; } row;
static void add_solid(int x0, int y0, int x1, int y1, Uint32 h, Uint32 *sum)
{
	if (!row.n || row.n == 64 || row.of != sum || y0 != row.y0 || y1 != row.y1 || x0 > row.x1 || x1 < row.x0) { row.n = 0; row.x0 = x0; row.x1 = x1; row.y0 = y0; row.y1 = y1; row.of = sum; }
	if (x0 < row.x0) row.x0 = x0; if (x1 > row.x1) row.x1 = x1; row.s[row.n].x0 = x0; row.s[row.n].x1 = x1; row.s[row.n++].h = h;
	for (int x = x0 >> 5; x <= (x1 - 1) >> 5; x++) {
		const int a = x * 32, b = a + 32; Uint32 all = 0; const bool whole = a >= row.x0 && b <= row.x1;
		if (whole) for (int i = 0; i < row.n; i++) if (row.s[i].x0 < b && row.s[i].x1 > a) all = (all << 5) + all + row.s[i].h;
		Uint32 *q = sum + (y0 >> 4) * BX + x; for (int y = y0 & ~15; y < y1; y += 16, q += BX) if (whole && y >= y0 && y + 16 <= y1) *q = all; else { Uint32 v = *q; *q = (v << 5) + v + h; }
	}
}
/* Adds a draw, moved by mx and my, to the sums of its blocks. What the edge of the screen cuts off does not count, so
   that a block has the same sum as before when all in it has moved with the map. */
static void add_sums(const Draw &d, int mx, int my, Uint32 *sum)
{
	Uint32 h = (Uint32)d.kind | d.flip << 8 | d.half << 16 | (Uint32)d.c << 24; const Uint32 K = 2654435761u;
	#define MIX(v) h = ((h << 13 | h >> 19) ^ (Uint32)(v)) * K
	int x0 = d.x0, y0 = d.y0, x1 = d.x1, y1 = d.y1; bool cut;
	MIX(d.serial);
	if (d.kind == BLIT || d.kind == SCALED) {
		int w = d.kind == BLIT ? d.sw : d.dW, g = d.kind == BLIT ? d.sh : d.dH, a = d.X, b = d.Y, c = a + w, e = b + g;
		cut = x0 != (a > 0 ? a : 0) || y0 != (b > 0 ? b : 0) || x1 != (c < W ? c : W) || y1 != (e < H ? e : H);
	} else cut = x0 > 0 || y0 > 0 || x1 < W || y1 < H;
	if (cut) { MIX((Uint32)(x0 + mx) << 16 | (Uint16)(y0 + my)); MIX((Uint32)(x1 + mx) << 16 | (Uint16)(y1 + my)); }
	else if (d.kind == FILL) mx = my = 0; /* all of the screen */
	if (d.kind == LINE) { MIX(mx); MIX(my); for (int i = 0; i < 4; i++) MIX(((const Uint32 *)&d.sx)[i]); }
	else if (d.kind != FILL) { MIX((Uint32)(d.X + mx) << 16 ^ (Uint16)(d.Y + my)); MIX((Uint32)d.sx << 16 ^ (Uint16)d.sy); MIX((Uint32)d.sw << 16 ^ (Uint16)d.sh); if (d.kind == SCALED) MIX((Uint32)d.dW << 16 ^ (Uint16)d.dH); }
	#undef MIX
	h ^= h >> 15;
	if (mx | my) { x0 += mx; y0 += my; x1 += mx; y1 += my; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > W) x1 = W; if (y1 > H) y1 = H; if (x0 >= x1 || y0 >= y1) return; }
	if (d.kind == BLIT && !d.half && d.t->solid && y1 - y0 >= 16) { add_solid(x0, y0, x1, y1, h, sum); return; }
	row.n = 0;
	if (x1 - x0 > 64 && y1 - y0 >= 16 && !d.half && (d.kind == FILL || (d.kind == BLIT && !d.flip))) { add_large(d, (int)((Uint32)d.X + mx - d.sx), (int)((Uint32)d.Y + my - d.sy) /* (a fill has none of these) */, x0, y0, x1, y1, h, sum); return; }
	int a = x0 >> 5, b = (x1 - 1) >> 5; Uint32 *q = sum + (y0 >> 4) * BX;
	for (int n = ((y1 - 1) >> 4) - (y0 >> 4); n >= 0; n--, q += BX) for (int x = a; x <= b; x++) { Uint32 v = q[x]; q[x] = (v << 5) + v + h; }
}
/* The floor is the first that is drawn of the map, a third of all draws, and seldom changes while the map stays where it is.
   shim_floor_keep notes its draws and the sums after them; shim_floor_again puts them in the next picture. */
static Draw *floors; static int nfloor, maxfloor; static Uint32 floor_sums[BX * BY]; static Uint8 floor_under;
static bool floor_first(void) { return noting && !direct && !target && nlist == 1; } /* only the empty picture is drawn */
bool shim_floor_start(void) { floor_ok = false; return floor_first(); }
void shim_floor_keep(void)
{
	if (direct || target || nlist < 2) return;
	nfloor = nlist - 1; if (nfloor > maxfloor) { maxfloor = nfloor + 256; floors = (Draw *)realloc(floors, maxfloor * sizeof *floors); }
	memcpy(floors, list + 1, nfloor * sizeof *floors); memcpy(floor_sums, sum, sizeof floor_sums); floor_under = list[0].c;
	for (int i = 0; i < nfloor; i++) if (floors[i].t) floors[i].t->floor = true;
	floor_ok = true;
}
bool shim_floor_again(void)
{
	if (!floor_ok || !floor_first() || list[0].c != floor_under) return false;
	if (nfloor + 1 > maxlist) { maxlist = nfloor + 1024; list = (Draw *)realloc(list, maxlist * sizeof *list); }
	memcpy(list + 1, floors, nfloor * sizeof *floors); nlist = nfloor + 1; memcpy(sum, floor_sums, sizeof floor_sums);
	for (Draw *d = floors, *e = d + nfloor; d < e; d++) if (d->t) d->t->used = picture;
	return true;
}
#ifdef SHIM_CHECK
void shim_floor_check(bool after) /* before and after drawing it anew: is it the same? */
{
	static Uint32 have[BX * BY]; static int n; static long looked, wrong;
	if (!after) { memcpy(have, sum, sizeof have); n = nlist; nlist = 1; memset(sum, 0, sizeof sums[0]); add_sums(list[0], 0, 0, sum); return; }
	if (n != nlist || memcmp(have, sum, sizeof have)) if (++wrong < 5) fprintf(stderr, "FLOOR IS WRONG\n");
	if (++looked % 100 == 0) fprintf(stderr, "checked %ld floors, %ld wrong\n", looked, wrong);
}
#endif
/* The same for the parts of a window that seldom change: its draws from shim_keep_start to shim_keep_end are noted under a
   number, and shim_keep_again puts them in another picture. The caller knows whether it would draw the same. */
static struct Kept { Draw *d; int n, max; unsigned stamp; Uint32 used; SDL_Rect clip; } keeps[12]; static int keep_from = -1; static unsigned stamps;
#ifdef SHIM_CHECK
static Kept *expected; static long kept_looked, kept_wrong;
#endif
static void forget_keeps(void) { for (auto &k : keeps) k.stamp = 0; }
bool shim_keep_start(void) { keep_from = noting && !direct && !target ? nlist : -1; return keep_from >= 0; }
unsigned shim_keep_end(void)
{
	const int from = keep_from; keep_from = -1; if (from < 0 || !noting || direct || target || nlist < from) return 0;
	Kept *k = keeps; for (auto &i : keeps) { if (!i.stamp) { k = &i; break; } if (i.used < k->used) k = &i; }
#ifdef SHIM_CHECK
	if (expected) { /* what would have been used is compared with what was drawn */
		const Kept &e = *expected; bool ok = e.n == nlist - from; for (int i = 0; ok && i < e.n; i++) { const Draw &a = e.d[i], &b = list[from + i]; ok = a.t == b.t && a.serial == b.serial && a.kind == b.kind && a.flip == b.flip && a.half == b.half && a.c == b.c && a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1 && (a.kind == FILL || !memcmp(&a.sx, &b.sx, 6 * sizeof(int)) || a.kind == LINE); }
		if (!ok && ++kept_wrong < 9) fprintf(stderr, "A KEPT PART IS WRONG\n"); if (++kept_looked % 1000 == 0) fprintf(stderr, "checked %ld kept parts, %ld wrong\n", kept_looked, kept_wrong);
		const unsigned was = e.stamp; expected = NULL; if (ok) return was;
	}
#endif
	k->n = nlist - from; if (k->n > k->max) { k->max = k->n + 16; k->d = (Draw *)realloc(k->d, k->max * sizeof *k->d); }
	memcpy(k->d, list + from, k->n * sizeof *k->d); for (int i = 0; i < k->n; i++) if (k->d[i].t) k->d[i].t->kept = true;
	k->clip = clip; k->used = picture; if (!++stamps) stamps = 1; return k->stamp = stamps;
}
bool shim_keep_again(unsigned stamp)
{
	if (!stamp || !noting || direct || target) return false;
	Kept *k = keeps, *end = keeps + sizeof keeps / sizeof *keeps; while (k < end && k->stamp != stamp) k++;
	if (k == end || k->clip.x != clip.x || k->clip.y != clip.y || k->clip.w != clip.w || k->clip.h != clip.h) return false;
	k->used = picture;
#ifdef SHIM_CHECK
	expected = k; return false;
#endif
	if (nlist + k->n > maxlist) { maxlist = nlist + k->n + 1024; list = (Draw *)realloc(list, maxlist * sizeof *list); }
	memcpy(list + nlist, k->d, k->n * sizeof *list);
	for (Draw *d = list + nlist, *e = d + k->n; d < e; d++) { if (d->t) d->t->used = picture; add_sums(*d, 0, 0, sum); }
	nlist += k->n; return true;
}
static void do_fill(Uint8 *p, int dw, const Draw &c, int x0, int y0, int x1, int y1)
{
	if (!c.half) for (int y = y0; y < y1; y++) memset(p + y * dw + x0, c.c, x1 - x0);
	else { need_mix(); const Uint8 *m = mix_with(c.c); for (int y = y0; y < y1; y++) for (Uint8 *q = p + y * dw + x0, *e = q + (x1 - x0); q < e; q++) *q = m[*q]; }
}
static void do_line(Uint8 *p, int dw, const Draw &c, int x0, int y0, int x1, int y1)
{
	float ax = c.f[0], ay = c.f[1], dx = c.f[2] - ax, dy = c.f[3] - ay; int n = (int)fmaxf(fabsf(dx), fabsf(dy)); if (n > 4000) n = 4000;
	for (int i = 0; i <= n; i++) { int x = (int)(ax + (n ? dx * i / n : 0)), y = (int)(ay + (n ? dy * i / n : 0)); if (x >= x0 && x < x1 && y >= y0 && y < y1) p[y * dw + x] = c.c; }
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
static void do_blit(Uint8 *p, int dw, const Draw &c, int fx, int fy, int lx, int ly)
{
	SDL_Texture *t = c.t; int sx = c.sx, sy = c.sy; if (t->set != scene) t = in_scene(t);
	if (c.flip & 1) { sx = t->w - sx - c.sw; t = t->mirror ? t->mirror : mirrored(t); }
	if (c.half) need_mix();
	int row = c.flip & 2 ? sy + c.sh - 1 - (fy - c.Y) : sy + (fy - c.Y), step = c.flip & 2 ? -1 : 1, off = c.X - sx, tw = t->w;
	const Sint16 *r = t->rows + row * 3; const Uint8 *q = t->px + row * tw - off; Uint8 *o = p + fy * dw;
	for (int y = fy; y < ly; y++, r += step * 3, q += step * tw, o += dw) {
		int a = r[0] + off, b = r[1] + off; if (a < fx) a = fx; if (b > lx) b = lx; int n = b - a; if (n <= 0) continue;
		const Uint8 *u = q + a; Uint8 *d = o + a, *e = d + n; shim_pixels += n;
		if (c.half) { do { Uint8 v = *u++; if (v != CLEAR) *d = mix_with(v)[*d]; } while (++d < e); }
		else if (r[2]) {
			while (((size_t)d & 3) && d < e) *d++ = *u++;
			for (n = (int)(e - d) >> 4; n > 0; n--) { ((Uint32 *)d)[0] = ((const Uint32 *)u)[0]; ((Uint32 *)d)[1] = ((const Uint32 *)u)[1]; ((Uint32 *)d)[2] = ((const Uint32 *)u)[2]; ((Uint32 *)d)[3] = ((const Uint32 *)u)[3]; d += 16; u += 16; }
			while (d + 4 <= e) { *(Uint32 *)d = *(const Uint32 *)u; d += 4; u += 4; }
			while (d < e) *d++ = *u++;
		} else do { Uint8 v = *u++; if (v != CLEAR) *d = v; } while (++d < e);
	}
}
static void do_scaled(Uint8 *p, int dw, const Draw &c, int fx, int fy, int lx, int ly)
{
	SDL_Texture *t = c.t; if (t->set != scene) t = in_scene(t); int stepx = (c.sw << 16) / c.dW, stepy = (c.sh << 16) / c.dH; if (c.half) need_mix(); shim_pixels += (unsigned long)((lx - fx) * (ly - fy));
	for (int y = fy; y < ly; y++) {
		int v = (y - c.Y) * stepy >> 16; if (c.flip & 2) v = c.sh - 1 - v; const Uint8 *q = t->px + (c.sy + v) * t->w + c.sx; Uint8 *o = p + y * dw;
		for (int x = fx, u = (fx - c.X) * stepx; x < lx; x++, u += stepx) { int k = u >> 16; if (c.flip & 1) k = c.sw - 1 - k; Uint8 i = q[k]; if (i != CLEAR) o[x] = c.half ? mix_with(i)[o[x]] : i; }
	}
}
static void draw_one(Uint8 *p, int dw, const Draw &c, int x0, int y0, int x1, int y1)
{
	switch (c.kind) { case BLIT: do_blit(p, dw, c, x0, y0, x1, y1); break; case SCALED: do_scaled(p, dw, c, x0, y0, x1, y1); break; case FILL: do_fill(p, dw, c, x0, y0, x1, y1); break; default: do_line(p, dw, c, x0, y0, x1, y1); }
}
static void paint(int from, int x0, int y0, int x1, int y1)
{
	Uint8 *p = screen();
	for (const Draw *c = list + from, *e = list + nlist; c < e; c++) {
		if (c->x0 >= x1 || c->x1 <= x0 || c->y0 >= y1 || c->y1 <= y0) continue;
		draw_one(p, W, *c, c->x0 > x0 ? c->x0 : x0, c->y0 > y0 ? c->y0 : y0, c->x1 < x1 ? c->x1 : x1, c->y1 < y1 ? c->y1 : y1);
	}
}
/* c.x0 to c.y1 are set and not empty */
static void add(const Draw &c, Uint8 *p, int dw)
{
	if (!target && noting && !direct) { note(c); return; }
	if (!target) all = true;
	draw_one(p, dw, c, c.x0, c.y0, c.x1, c.y1);
}
bool SDL_RenderClear(SDL_Renderer *)
{
	if (target) { memset(target->px, da ? nearest(dr, dg, db) : CLEAR, (size_t)target->w * target->h); return true; }
	/* a picture starts here: what was drawn before is not seen */
	noting = true; direct = false; nlist = 0; memset(sum, 0, sizeof sums[0]);
	Draw c; c.t = NULL; c.kind = FILL; c.flip = c.half = 0; c.c = nearest(dr, dg, db); c.x0 = c.y0 = 0; c.x1 = W; c.y1 = H; note(c); return true;
}
bool SDL_RenderFillRect(SDL_Renderer *, const SDL_FRect *r)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1);
	if (r) { int a = (int)floorf(r->x), b = (int)floorf(r->y), c = (int)floorf(r->x + r->w), d = (int)floorf(r->y + r->h); if (a > x0) x0 = a; if (b > y0) y0 = b; if (c < x1) x1 = c; if (d < y1) y1 = d; }
	if (x1 <= x0 || y1 <= y0 || da < 64) return true;
	shim_fills++; Draw c; c.t = NULL; c.kind = FILL; c.flip = 0; c.half = da < 192; c.c = nearest(dr, dg, db); c.x0 = x0; c.y0 = y0; c.x1 = x1; c.y1 = y1; add(c, p, dw); return true;
}
bool SDL_RenderLine(SDL_Renderer *, float ax, float ay, float bx, float by)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1);
	int a = (int)floorf(fminf(ax, bx)), b = (int)floorf(fminf(ay, by)), e = (int)floorf(fmaxf(ax, bx)) + 1, f = (int)floorf(fmaxf(ay, by)) + 1; if (a > x0) x0 = a; if (b > y0) y0 = b; if (e < x1) x1 = e; if (f < y1) y1 = f;
	if (x1 <= x0 || y1 <= y0) return true;
	Draw c; c.t = NULL; c.kind = LINE; c.flip = c.half = 0; c.c = nearest(dr, dg, db); c.x0 = x0; c.y0 = y0; c.x1 = x1; c.y1 = y1; c.f[0] = ax; c.f[1] = ay; c.f[2] = bx; c.f[3] = by; add(c, p, dw); return true;
}
bool shim_blit(SDL_Texture *t, int sx, int sy, int sw, int sh, int X, int Y, int flip, bool half)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1); shim_draws++;
	if (!t->rows) return false;
	if (X > x0) x0 = X; if (Y > y0) y0 = Y; if (X + sw < x1) x1 = X + sw; if (Y + sh < y1) y1 = Y + sh; if (x0 >= x1 || y0 >= y1) return true;
	Draw c; c.t = t; c.kind = BLIT; c.flip = flip; c.half = half; c.c = 0; c.x0 = x0; c.y0 = y0; c.x1 = x1; c.y1 = y1; c.sx = sx; c.sy = sy; c.sw = sw; c.sh = sh; c.X = X; c.Y = Y; add(c, p, dw); return true;
}
static bool blit(SDL_Texture *t, const SDL_FRect *s, const SDL_FRect *d, int flip)
{
	int dw, x0, y0, x1, y1; Uint8 *p = dest(dw, x0, y0, x1, y1);
	int sx = s ? (int)s->x : 0, sy = s ? (int)s->y : 0, sw = s ? (int)s->w : t->w, sh = s ? (int)s->h : t->h;
	int X, Y, dW, dH;
	if (d) { X = (int)floorf(d->x + 0.5f); Y = (int)floorf(d->y + 0.5f); dW = (int)(d->w + 0.5f); dH = (int)(d->h + 0.5f); } else { X = Y = 0; dW = W; dH = H; }
	if (!t->px || sw <= 0 || sh <= 0 || dW <= 0 || dH <= 0) return true;
	if (dW == sw && dH == sh && t->rows) return shim_blit(t, sx, sy, sw, sh, X, Y, flip, t->alpha < 192);
	shim_draws++; if (X > x0) x0 = X; if (Y > y0) y0 = Y; if (X + dW < x1) x1 = X + dW; if (Y + dH < y1) y1 = Y + dH; if (x0 >= x1 || y0 >= y1) return true;
	Draw c; c.t = t; c.kind = SCALED; c.flip = flip; c.half = t->alpha < 192; c.c = 0; c.x0 = x0; c.y0 = y0; c.x1 = x1; c.y1 = y1; c.sx = sx; c.sy = sy; c.sw = sw; c.sh = sh; c.X = X; c.Y = Y; c.dW = dW; c.dH = dH; add(c, p, dw); return true;
}
bool SDL_RenderTexture(SDL_Renderer *, SDL_Texture *t, const SDL_FRect *s, const SDL_FRect *d) { return blit(t, s, d, 0); }
bool SDL_RenderTextureRotated(SDL_Renderer *, SDL_Texture *t, const SDL_FRect *s, const SDL_FRect *d, double, const SDL_FPoint *, SDL_FlipMode f) { return blit(t, s, d, (int)f); }
/* The changed blocks as boxes. Each box goes through the whole list, so two are made one if that adds little. */
static void find_boxes(void)
{
	shim_nbox = 0;
	for (int y = 0, i = 0; y < BY; y++) for (int x = 0; x < BX; x++, i++) {
		if (sum[i] == last[i]) continue;
		int a = x * 32, b = a + 32, c = y * 16, d = c + 16; for (; x + 1 < BX && sum[i + 1] != last[i + 1]; x++, i++) b += 32;
		int best = -1, cost = shim_nbox < 64 ? 4096 : 0x7fffffff;
		for (int k = shim_nbox - 1; k >= 0; k--) {
			const short *o = shim_box[k]; int e = o[0] < a ? o[0] : a, f = o[1] < c ? o[1] : c, g = o[2] > b ? o[2] : b, h = o[3] > d ? o[3] : d;
			int more = (g - e) * (h - f) - (o[2] - o[0]) * (o[3] - o[1]) - (b - a) * (d - c); if (more < cost) { cost = more; best = k; if (more <= 0) break; }
		}
		if (best < 0) { short *o = shim_box[shim_nbox++]; o[0] = a; o[1] = c; o[2] = b; o[3] = d; }
		else { short *o = shim_box[best]; if (a < o[0]) o[0] = a; if (c < o[1]) o[1] = c; if (b > o[2]) o[2] = b; if (d > o[3]) o[3] = d; }
	}
}
#ifdef SHIM_CHECK
static void check(void)
{
	static Uint8 have[W * H]; static long n, wrong, area; if (direct) return; memcpy(have, shim_screen, W * H); for (int i = 0; i < shim_nbox; i++) area += (shim_box[i][2] - shim_box[i][0]) * (shim_box[i][3] - shim_box[i][1]);
	paint(0, 0, 0, W, H); if (memcmp(have, shim_screen, W * H)) { wrong++; if (wrong < 5) fprintf(stderr, "PICTURE %ld IS WRONG\n", n); }
	if (++n % 100 == 0) fprintf(stderr, "checked %ld pictures, %ld wrong, %ld%% drawn, %d boxes, %d draws\n", n, wrong, area / (W * H / 100) / 100, shim_nbox, nlist), area = 0;
}
#endif
/* The map has moved: moves the last picture along. After this, last has the sums of what is in each block now. */
static void move_picture(int mx, int my)
{
	if (!spare) spare = (Uint8 *)malloc(W * H + 64);
	static Uint32 there[BX * BY]; memcpy(there, last, sizeof there); /* the sums where they were: the panel and the windows do not move */
	memset(last, 0, sizeof sums[0]); for (const Draw *c = before, *e = before + nbefore; c < e; c++) add_sums(*c, mx, my, last);
	/* Only blocks that were all on the screen can be used. */
	int ax = mx > 0 ? (mx + 31) >> 5 : 0, bx = mx < 0 ? (W + mx) >> 5 : BX, ay = my > 0 ? (my + 15) >> 4 : 0, by = my < 0 ? (H + my) >> 4 : BY;
	for (int y = 0, i = 0; y < BY; y++) for (int x = 0; x < BX; x++, i++) {
		if (there[i] == sum[i]) {
			int n = 1; while (x + n < BX && there[i + n] == sum[i + n]) n++;
			for (int r = 0, o = y * 16 * W + x * 32; r < 16; r++, o += W) memcpy(spare + o, shim_screen + o, n * 32);
			for (int k = 0; k < n; k++) last[i + k] = sum[i + k]; x += n - 1; i += n - 1; continue;
		}
		if (x < ax || x >= bx || y < ay || y >= by) { last[i] = ~sum[i]; continue; }
		if (last[i] != sum[i]) continue;
		int n = 1; while (x + n < bx && last[i + n] == sum[i + n] && there[i + n] != sum[i + n]) n++;
		Uint8 *d = spare + y * 16 * W + x * 32; const Uint8 *s = shim_screen + (y * 16 - my) * W + x * 32 - mx;
		for (int r = 0; r < 16; r++, d += W, s += W) { Uint32 *o = (Uint32 *)d; const Uint32 *u = (const Uint32 *)s; for (int k = n * 2; k > 0; k--) { o[0] = u[0]; o[1] = u[1]; o[2] = u[2]; o[3] = u[3]; o += 4; u += 4; } }
		x += n - 1; i += n - 1;
	}
	Uint8 *t = shim_screen; shim_screen = spare; spare = t;
}
/* ---- films ---- */
static struct { const Uint8 *px; int w, h, x, y, dw, dh; Uint8 (*pal)[3]; bool newpal, fresh, on; const short *x0, *x1; } film;
const Uint8 *shim_film_px; int shim_film_h; const short *shim_film_x0, *shim_film_x1; bool shim_film_whole, shim_no_small; /* that screen did not open */
static Uint8 over_lut[256], under_lut[256]; static bool on_small, over_known; static int was_over;
Uint8 (*shim_film_pal)[3]; bool shim_film_pal_new; bool shim_film_small; /* for SDL_RenderPresent */
void shim_film(const Uint8 *px, int w, int h, Uint8 (*pal)[3], bool newpal, const short *x0, const short *x1, bool fresh, int x, int y, int dw, int dh)
{
	film.px = px; film.w = w; film.h = h; film.pal = pal; film.newpal |= newpal; film.fresh |= fresh; film.x0 = x0; film.x1 = x1;
	film.x = x; film.y = y; film.dw = dw; film.dh = dh; film.on = true;
}
/* The film's lines into a picture of PW x PH, in dw x dh at x, y: only those that changed, or whole. Sets the boxes. */
static void film_lines(Uint8 *p, int PW, int PH, int X, int Y, int dw, int dh, bool whole, const Uint8 *lut)
{
	int from = -1, before = -1; shim_nbox = 0;
	if (X < 0 || Y < 0 || X + dw > PW || Y + dh > PH) return;
	for (int y = 0; y <= dh; y++) {
		int s = y < dh ? y * film.h / dh : 0; bool changed = y < dh && (whole || film.x0[s >> 2] < film.x1[s >> 2]);
		if (changed && from < 0) from = y;
		if (!changed && from >= 0) { if (shim_nbox < 64) { short *o = shim_box[shim_nbox++]; o[0] = (short)(X & ~31); o[1] = (short)(Y + from); o[2] = (short)((X + dw + 31) & ~31); } shim_box[shim_nbox - 1][3] = (short)(Y + y); from = before = -1; }
		if (!changed) continue;
		Uint8 *d = p + (Y + y) * PW + X; const Uint8 *q = film.px + s * film.w;
		if (s == before) { memcpy(d, d - PW, dw); continue; }
		before = s;
		if (dw == film.w && !lut) memcpy(d, q, dw);
		else if (dw == film.w * 2 && !lut) { Uint16 *o = (Uint16 *)d; for (int n = film.w >> 2; n > 0; n--) { Uint32 v = *(const Uint32 *)q; q += 4; const Uint8 *b = (const Uint8 *)&v; o[0] = (Uint16)(b[0] * 257); o[1] = (Uint16)(b[1] * 257); o[2] = (Uint16)(b[2] * 257); o[3] = (Uint16)(b[3] * 257); o += 4; } }
		else for (int x = 0; x < dw; x++) { Uint8 c = q[x * film.w / dw]; d[x] = lut ? lut[c] : c; }
	}
}
static Uint8 film_nearest(int r, int g, int b)
{
	long least = 0x7fffffff; int best = 0;
	for (int i = 0; i < 256; i++) { if (i > shim_pointer_base && i <= shim_pointer_base + 3) continue; long x = film.pal[i][0] - r, y = film.pal[i][1] - g, z = film.pal[i][2] - b, d = 3 * x * x + 6 * y * y + z * z; if (d < least) { least = d; best = i; } }
	return (Uint8)best;
}
static void finish_film(void)
{
	static bool first = true; const int over = nlist > 1; bool start = !shim_filming && !on_small; if (start) first = true;
	shim_nbox = 0; shim_film_small = false; shim_film_pal = film.pal;
	if (film.newpal) over_known = false;
#ifdef __amigaos__
	if (!over && !was_over && film.w == 320 && film.h <= 240 && !shim_no_small && !plat_card()) {
		shim_film_px = film.px; shim_film_h = film.h; shim_film_x0 = film.x0; shim_film_x1 = film.x1; shim_film_whole = first; shim_film_pal_new = film.newpal || first; shim_film_small = on_small = true; first = false; return;
	}
#endif
	bool same = !film.fresh && !first && over == was_over && !on_small && !memcmp(sum, last, sizeof sums[0]);
	if (!same) {
		bool whole = first || over || was_over || on_small; Uint8 *p = screen();
		if (whole) memset(p, 0, W * H);
		if (over && !over_known) {
			for (int i = 0; i < 256; i++) { over_lut[i] = film_nearest(shim_pal[i][0], shim_pal[i][1], shim_pal[i][2]); under_lut[i] = i > shim_pointer_base && i <= shim_pointer_base + 3 ? film_nearest(film.pal[i][0], film.pal[i][1], film.pal[i][2]) : (Uint8)i; }
			over_known = true;
		}
		film_lines(p, W, H, film.x, film.y, film.dw, film.dh, whole, over ? under_lut : NULL);
		if (over) { /* what the game draws over the film, in the nearest of the film's colours */
			if (!spare) spare = (Uint8 *)malloc(W * H + 64);
			memset(spare, CLEAR, W * H); shim_screen = spare; paint(1, 0, 0, W, H); shim_screen = p;
			for (int i = 0; i < W * H; i += 4) if (*(Uint32 *)(spare + i) != 0xffffffffu) for (int k = i; k < i + 4; k++) if (spare[k] != CLEAR) p[k] = over_lut[spare[k]];
		}
		if (whole) { shim_nbox = 1; short *o = shim_box[0]; o[0] = o[1] = 0; o[2] = W; o[3] = H; }
	}
	shim_film_pal_new = film.newpal || first || on_small || over != was_over; shim_filming = over ? 2 : 1; on_small = first = false; was_over = over; shown_pal = film.pal;
}
/* Is there a picture that covers all before it? Then that isn't drawn, and the screen takes the picture's colours. */
static bool covered; bool shim_covered(void) { return covered; }
static void find_cover(void)
{
	int k = nlist - 1; for (; k > 0; k--) { const Draw &d = list[k]; if (d.kind == BLIT && !d.half && d.t->solid && d.x0 == 0 && d.y0 == 0 && d.x1 == W && d.y1 == H) break; }
	covered = k > 0; const int want = covered ? list[k].t->set : 0;
	if (covered) {
		memmove(list, list + k, (nlist - k) * sizeof *list); nlist -= k; movex = movey = 0;
		memset(sum, 0, sizeof sums[0]); row.n = 0; for (const Draw *d = list, *e = list + nlist; d < e; d++) add_sums(*d, 0, 0, sum);
	}
	if (want == scene) return;
	const Colours *old = set[scene]; scene = want; now_in = set[scene]; memcpy(shim_pal, now_in->rgb, sizeof shim_pal);
	memset(change_ok, 0, sizeof change_ok); memset(mixed, 0, sizeof mixed); floor_ok = false; forget_keeps(); shim_pal_new = all = true;
	for (Draw *d = list, *e = d + nlist; d < e; d++) if (d->kind == FILL || d->kind == LINE) d->c = nearest(old->rgb[d->c][0], old->rgb[d->c][1], old->rgb[d->c][2]);
}
/* Ends the picture: shim_box has what changed. */
void shim_finish(void)
{
	if (!noting) return; shim_slidx = shim_slidy = 0;
	if (film.on) {
		if (!direct) finish_film(); film.on = film.newpal = film.fresh = false;
		Uint32 *t = sum; sum = last; last = t; noting = direct = false; nlist = 0; before_ok = false; all = true; picture++;
		drop_gone();
		return;
	}
	shim_film_pal = NULL; if (shim_filming || on_small) { shim_filming = 0; on_small = false; was_over = 0; shim_pal_new = all = true; shown_pal = shim_pal; }
	screen(); if (!direct) find_cover(); else covered = false;
	if (direct || all) { shim_nbox = 1; short *o = shim_box[0]; o[0] = o[1] = 0; o[2] = W; o[3] = H; if (!direct) paint(0, 0, 0, W, H); all = direct; }
	else {
		bool moved = (movex | movey) && before_ok && abs(movex) < W && abs(movey) < H; if (moved) move_picture(movex, movey);
		find_boxes(); for (int i = 0; i < shim_nbox; i++) paint(0, shim_box[i][0], shim_box[i][1], shim_box[i][2], shim_box[i][3]);
#ifdef SHIM_CHECK
		check();
#endif
		if (moved) { shim_slidx = movex; shim_slidy = movey; shim_nbox = 1; short *o = shim_box[0]; o[0] = o[1] = 0; o[2] = W; o[3] = H; }
	}
	Draw *l = before; int m = maxbefore; before = list; nbefore = nlist; maxbefore = maxlist; list = l; maxlist = m; before_ok = !direct; movex = movey = 0;
	Uint32 *t = sum; sum = last; last = t; noting = false; direct = false; nlist = 0; picture++;
	drop_gone();
}
bool shim_shot(const char *name)
{
	FILE *f = fopen(name, "wb"); if (!f) return false; shim_finish(); fprintf(f, "P6\n%d %d\n255\n", W, H);
	static Uint8 l[W * 3]; for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) memcpy(l + x * 3, shown_pal[screen()[y * W + x]], 3); fwrite(l, 3, W, f); } fclose(f); return true;
}
