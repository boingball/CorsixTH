/* The clock, events and picture for the Amiga side of the stand-in SDL. */
#include <SDL3/SDL.h>
#include <deque>
#include <cstdio>
#include "plat.h"
#include <SDL3_mixer/SDL_mixer.h>
extern Uint8 shim_pal[256][3]; extern bool shim_pal_new; extern Uint8 *shim_screen;
SDL_Window shim_window; SDL_Renderer shim_renderer; unsigned long shim_c2p_us, shim_game_us, shim_draw_us, shim_sound_us, shim_event_us; static unsigned long shim_wait_us;
unsigned long shim_micros(void) { return plat_micros(); } unsigned long shim_memory(void) { return plat_memory(); }
static std::deque<SDL_Event> queue;
static struct { SDL_TimerID id; Uint32 ms; Uint64 due; SDL_TimerCallback f; void *d; } timers[64]; static SDL_TimerID next_id;
Uint64 SDL_GetTicks(void) { return plat_millis(); }
bool SDL_PushEvent(SDL_Event *e) { queue.push_back(*e); return true; }
static const char *const names[128] = { "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "\\", 0, "Keypad 0", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "[", "]", 0, "Keypad 1", "Keypad 2", "Keypad 3",
	"A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'", "#", 0, "Keypad 4", "Keypad 5", "Keypad 6", "\\", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/", 0, "Keypad .", "Keypad 7", "Keypad 8", "Keypad 9",
	"Space", "Backspace", "Tab", "Keypad Enter", "Return", "Escape", "Delete", 0, 0, 0, "Keypad -", 0, "Up", "Down", "Right", "Left", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "Keypad (", "Keypad )", "Keypad /", "Keypad *", "Keypad +", "Help",
	"Left Shift", "Right Shift", "CapsLock", "Left Ctrl", "Left Alt", "Right Alt", "Left GUI", "Right GUI" };
const char *SDL_GetKeyName(SDL_Keycode k) { const char *n = k > 0 && k <= 128 ? names[k - 1] : 0; return n ? n : ""; }
SDL_Keymod SDL_GetModState(void) { int m = plat_mods(); return (SDL_Keymod)((m & 1 ? 1 : 0) | (m & 2 ? 0x40 : 0) | (m & 4 ? 0x100 : 0) | (m & 8 ? 0x400 : 0)); }
SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y) { int a, b; plat_mouse(&a, &b); if (x) *x = (float)a; if (y) *y = (float)b; return 0; }
static char texts[32][4]; static int nt;
static void pump(void)
{
	struct plat_event p; static int lx = 320, ly = 240;
	while (plat_event(&p)) {
		SDL_Event e; SDL_zero(e);
		switch (p.type) {
		case PLAT_MOVE:
			if (!queue.empty() && queue.back().type == SDL_EVENT_MOUSE_MOTION) { SDL_Event &b = queue.back(); b.motion.x = p.x; b.motion.y = p.y; b.motion.xrel += p.x - lx; b.motion.yrel += p.y - ly; lx = p.x; ly = p.y; continue; }
			e.motion.type = SDL_EVENT_MOUSE_MOTION; e.motion.x = p.x; e.motion.y = p.y; e.motion.xrel = p.x - lx; e.motion.yrel = p.y - ly; lx = p.x; ly = p.y; break;
		case PLAT_DOWN: case PLAT_UP: e.button.type = p.type == PLAT_DOWN ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP; e.button.button = p.key; e.button.x = p.x; e.button.y = p.y; e.button.down = p.type == PLAT_DOWN; break;
		default: e.key.type = p.type == PLAT_KEY ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP; e.key.key = p.key; e.key.mod = SDL_GetModState(); e.key.repeat = p.repeat; e.key.down = p.type == PLAT_KEY;
		}
		queue.push_back(e);
		if (p.type == PLAT_KEY && (unsigned char)p.text[0] >= 32) { char *t = texts[nt++ & 31]; memcpy(t, p.text, 4); SDL_zero(e); e.text.type = SDL_EVENT_TEXT_INPUT; e.text.text = t; queue.push_back(e); }
	}
	shim_sound_pump(0);
	Uint64 now = SDL_GetTicks();
	/* A slow frame makes up for lost time, but not for more than four ticks. */
	for (auto &t : timers) for (int k = 0; k < 4 && t.f && t.due <= now; k++) { SDL_TimerCallback f = t.f; SDL_TimerID id = t.id; Uint32 again = f(t.d, id, t.ms); if (!t.f || t.id != id) break; { if (again) { t.due += again; if (k == 3 && t.due < now) t.due = now; } else t.f = nullptr; } }
}
SDL_TimerID SDL_AddTimer(Uint32 ms, SDL_TimerCallback f, void *d) { for (auto &t : timers) if (!t.f) { t.id = ++next_id; t.ms = ms; t.due = SDL_GetTicks() + ms; t.f = f; t.d = d; return t.id; } return 0; }
bool SDL_RemoveTimer(SDL_TimerID id) { for (auto &t : timers) if (t.f && t.id == id) { t.f = nullptr; return true; } return false; }
static bool take(SDL_Event *e) { if (queue.empty()) return false; if (e) { *e = queue.front(); queue.pop_front(); } return true; }
bool SDL_PollEvent(SDL_Event *e) { static int k; if (queue.empty() || !(++k & 15)) { } return take(e); }
bool SDL_WaitEvent(SDL_Event *e) { for (;;) { pump(); if (take(e)) return true; unsigned long a = plat_micros(); plat_wait(); shim_wait_us += plat_micros() - a; } }
bool SDL_RenderPresent(SDL_Renderer *) { shim_finish(); unsigned long a = plat_micros(); 
	if (shim_film_pal && shim_film_small) { if (!plat_film(shim_film_px, shim_film_h, shim_film_x0, shim_film_x1, shim_film_pal, shim_film_pal_new, shim_film_whole)) shim_no_small = true; }
	else if (shim_film_pal) { if (shim_screen && (shim_nbox || shim_film_pal_new)) plat_present(shim_screen, shim_film_pal, shim_film_pal_new, shim_nbox, shim_box); plat_film(NULL, 0, NULL, NULL, NULL, 0, 0); }
	else if (shim_screen) { plat_present(shim_screen, shim_pal, shim_pal_new, shim_nbox, shim_box); shim_pal_new = false; plat_film(NULL, 0, NULL, NULL, NULL, 0, 0); } unsigned long b = plat_micros(); shim_c2p_us += b - a;
	static unsigned long start, n; if (!start) start = b; else if (++n == 50) { unsigned long d = shim_draw_us, g = shim_game_us; std::printf("50 frames: %lu ms each: game %lu, drawing %lu, screen %lu, sounds %lu, clicks %lu, waiting %lu\n", (b - start) / 50000, (g > shim_sound_us ? g - shim_sound_us : 0) / 50000, (d > shim_c2p_us ? d - shim_c2p_us : 0) / 50000, shim_c2p_us / 50000, shim_sound_us / 50000, shim_event_us / 50000, shim_wait_us / 50000); std::fflush(stdout); n = 0; start = b; shim_c2p_us = shim_game_us = shim_draw_us = shim_sound_us = shim_event_us = shim_wait_us = 0; }
	return true; }
/* A sprite has three colours, so the picture's are put in three groups (k-means). */
SDL_Cursor *SDL_CreateColorCursor(const Uint8 *p, int w, int h, int hx, int hy)
{
	static Uint8 px[64 * 64], half[64 * 32 * 4]; unsigned char rgb[3][3]; int c[3][3] = { { 0, 0, 0 }, { 128, 128, 128 }, { 255, 255, 255 } };
	if (w < 1 || h < 1 || w > 64 || h > 64) return NULL;
	/* AGA sprites have the lines of a screen without interlace: two of the picture's lines make one. */
	if (!plat_card()) { for (int y = 0; y < (h + 1) / 2; y++) for (int x = 0; x < w; x++) {
		const Uint8 *u = p + (y * 2 * w + x) * 4, *v = y * 2 + 1 < h ? u + w * 4 : u; Uint8 *q = half + (y * w + x) * 4; if (u[3] < 128) u = v; if (v[3] < 128) v = u;
		for (int k = 0; k < 4; k++) q[k] = (Uint8)((u[k] + v[k]) >> 1);
	}
	p = half; h = (h + 1) / 2; hy /= 2; }
	for (int turn = 0; turn < 12; turn++) {
		int sum[3][4] = {};
		for (int i = 0; i < w * h; i++) {
			const Uint8 *q = p + i * 4; long best = 0x7fffffff; int k = 0; if (q[3] < 128) { px[i] = 0; continue; }
			for (int j = 0; j < 3; j++) { long r = q[0] - c[j][0], g = q[1] - c[j][1], b = q[2] - c[j][2], d = 3 * r * r + 6 * g * g + b * b; if (d < best) { best = d; k = j; } }
			px[i] = (Uint8)(k + 1); for (int j = 0; j < 3; j++) sum[k][j] += q[j]; sum[k][3]++;
		}
		for (int k = 0; k < 3; k++) if (sum[k][3]) for (int j = 0; j < 3; j++) c[k][j] = sum[k][j] / sum[k][3];
	}
	for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) rgb[k][j] = (unsigned char)c[k][j];
	return (SDL_Cursor *)plat_pointer_new(px, w, h, hx, hy, rgb);
}
bool SDL_SetCursor(SDL_Cursor *c) { plat_pointer_use((plat_pointer *)c); return true; }
void SDL_DestroyCursor(SDL_Cursor *c) { plat_pointer_free((plat_pointer *)c); }
