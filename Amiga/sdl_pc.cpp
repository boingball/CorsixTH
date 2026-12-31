#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <deque>
#include <cstdio>
#include <cstdlib>
/* Time is the game's own: one timer tick after another, as fast as they go. */
SDL_Window shim_window; SDL_Renderer shim_renderer;
static std::deque<SDL_Event> queue;
static struct { SDL_TimerID id; Uint32 ms; Uint64 due; SDL_TimerCallback f; void *d; } timers[64];
static Uint64 now; static SDL_TimerID next_id;
Uint64 SDL_GetTicks(void) { return now; }
bool SDL_PushEvent(SDL_Event *e) { queue.push_back(*e); return true; }
bool SDL_PollEvent(SDL_Event *e) { if (queue.empty()) return false; if (e) { *e = queue.front(); queue.pop_front(); } return true; }
SDL_TimerID SDL_AddTimer(Uint32 ms, SDL_TimerCallback f, void *d) { for (auto &t : timers) if (!t.f) { t.id = ++next_id; t.ms = ms; t.due = now + ms; t.f = f; t.d = d; return t.id; } return 0; }
bool SDL_RemoveTimer(SDL_TimerID id) { for (auto &t : timers) if (t.f && t.id == id) { t.f = nullptr; return true; } return false; }
bool SDL_WaitEvent(SDL_Event *e)
{
	while (queue.empty()) {
		int best = -1;
		for (int i = 0; i < 64; i++) if (timers[i].f && (best < 0 || timers[i].due < timers[best].due)) best = i;
		if (best < 0) return false;
		if (timers[best].due > now) shim_sound_pump((unsigned)(timers[best].due - now));
		now = timers[best].due;
		SDL_TimerCallback f = timers[best].f; SDL_TimerID id = timers[best].id;
		Uint32 again = f(timers[best].d, id, timers[best].ms);
		if (timers[best].f && timers[best].id == id) { if (again) timers[best].due = now + again; else timers[best].f = nullptr; }
	}
	return SDL_PollEvent(e);
}
#ifndef __amigaos__
bool SDL_RenderPresent(SDL_Renderer *) { static const bool rec = std::getenv("SHIM_SOUND") != NULL; shim_finish(); if (rec) shim_sound_pump(54); /* a picture for each three ticks, as in the tests */ return true; }
SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y) { if (x) *x = 320; if (y) *y = 240; return 0; }
const char *SDL_GetKeyName(SDL_Keycode) { return ""; }
SDL_Keymod SDL_GetModState(void) { return 0; }
#endif
SDL_Cursor *SDL_CreateColorCursor(const Uint8 *, int, int, int, int) { return NULL; }
bool SDL_SetCursor(SDL_Cursor *) { return true; }
void SDL_DestroyCursor(SDL_Cursor *) {}
unsigned long shim_game_us, shim_draw_us, shim_sound_us, shim_event_us; unsigned long shim_micros(void) { return (unsigned long)(SDL_GetTicks() * 1000); } unsigned long shim_memory(void) { return 256ul << 20; }
#ifndef __amigaos__
#endif
