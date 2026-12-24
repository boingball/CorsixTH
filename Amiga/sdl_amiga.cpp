/* The clock, events and picture for the Amiga side of the stand-in SDL. */
#include <SDL3/SDL.h>
#include <deque>
#include <cstdio>
#include "plat.h"
extern Uint8 shim_pal[256][3]; extern bool shim_pal_new; extern Uint8 *shim_screen;
SDL_Window shim_window; SDL_Renderer shim_renderer; unsigned long shim_c2p_us;
static std::deque<SDL_Event> queue;
static struct { SDL_TimerID id; Uint32 ms; Uint64 due; SDL_TimerCallback f; void *d; } timers[64]; static SDL_TimerID next_id;
Uint64 SDL_GetTicks(void) { return plat_micros() / 1000; }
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
	Uint64 now = SDL_GetTicks();
	/* A slow frame makes up for lost time, but not for more than four ticks. */
	for (auto &t : timers) for (int k = 0; k < 4 && t.f && t.due <= now; k++) { SDL_TimerCallback f = t.f; SDL_TimerID id = t.id; Uint32 again = f(t.d, id, t.ms); if (!t.f || t.id != id) break; { if (again) { t.due += again; if (k == 3 && t.due < now) t.due = now; } else t.f = nullptr; } }
}
SDL_TimerID SDL_AddTimer(Uint32 ms, SDL_TimerCallback f, void *d) { for (auto &t : timers) if (!t.f) { t.id = ++next_id; t.ms = ms; t.due = SDL_GetTicks() + ms; t.f = f; t.d = d; return t.id; } return 0; }
bool SDL_RemoveTimer(SDL_TimerID id) { for (auto &t : timers) if (t.f && t.id == id) { t.f = nullptr; return true; } return false; }
static bool take(SDL_Event *e) { if (queue.empty()) return false; if (e) { *e = queue.front(); queue.pop_front(); } return true; }
bool SDL_PollEvent(SDL_Event *e) { static int k; if (queue.empty() || !(++k & 15)) { } return take(e); }
bool SDL_WaitEvent(SDL_Event *e) { for (;;) { pump(); if (take(e)) return true; plat_wait(); } }
bool SDL_RenderPresent(SDL_Renderer *) { unsigned long a = plat_micros(); if (shim_screen) plat_present(shim_screen, shim_pal, shim_pal_new); shim_pal_new = false; unsigned long b = plat_micros(); shim_c2p_us += b - a;
	static unsigned long start, n; if (!start) start = b; else if (++n == 50) { std::printf("50 frames: %lu ms each, c2p %lu ms\n", (b - start) / 50000, shim_c2p_us / 50000); std::fflush(stdout); n = 0; start = b; shim_c2p_us = 0; }
	return true; }
