/* Theme Hospital's films (Smacker), in place of CorsixTH's own player, which needs FFmpeg. SPDX-License-Identifier: MIT
   All of it happens in refresh(), once for each picture the game draws: reading ahead, the sound for the next few
   seconds, and the film's pictures that are due. Each picture builds on the one before, so none can be left out. */
#include "th_movie.h"
#include "lua_sdl.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include "plat.h"
#include "smacker.h"
enum { AHEAD = 64, MOST = 1 << 20, RING = 1 << 17, RATE = 22050, LATENCY = 70 /* ms from the mixer to the ear */ };
static struct smk film; static FILE *file; static char error[96];
static struct { uint8_t *p; long size; } packet[AHEAD]; static int nread, shown; static long held; /* packets read, pictures shown, bytes waiting */
static bool loaded, playing, paused, silent, fresh, newpal, shown_it; static Uint64 base, pause_began, began; static int seen; /* pictures that got to the screen */
static Sint16 *ring; static volatile Uint32 wr, rd; static volatile bool sounding; /* the film's sound at 22050 Hz */

/* Called by the sound process. Adds the film's sound to the sums. */
void shim_film_mix(int *sum, int n)
{
	if (!sounding) return;
	Uint32 at = rd; int have = (int)(wr - at); if (have < n) n = have;
	for (int i = 0; i < n; i++) sum[i] += ring[at++ & (RING - 1)] << 8;
	rd = at;
}
bool shim_film_sounds(void) { return sounding && wr != rd; }
static void let_go(void)
{
	sounding = false; playing = paused = loaded = shown_it = false;
	for (auto &q : packet) { std::free(q.p); q.p = NULL; q.size = 0; }
	if (file) std::fclose(file); file = NULL; smk_close(&film); nread = shown = 0; held = 0; wr = rd = 0;
}
static bool read_one(void)
{
	if (nread >= film.frames || nread - shown >= AHEAD) return false;
	long size = (long)film.size[nread]; auto &q = packet[nread % AHEAD];
	if (held && held + size > MOST) return false;
	if (!silent && film.rate && RING - (int)(wr - rd) < RATE) return false; /* the first packet has a second of sound */
	q.p = (uint8_t *)std::malloc(size + 8); if (!q.p) { film.frames = nread; return false; }
	std::memset(q.p + size, 0, 8); q.size = size; held += size;
	if ((long)std::fread(q.p, 1, size, file) != size) { std::free(q.p); q.p = NULL; held -= size; film.frames = nread; return false; } /* cut short */
	if (!silent && film.rate) {
		static Sint16 pcm[RATE * 4]; int n = smk_sound(&film, nread, q.p, size, pcm, RATE * 4); Uint32 to = wr, step = (Uint32)(((Uint64)film.rate << 16) / RATE);
		if (step == 0x10000) for (int i = 0; i < n; i++) ring[to++ & (RING - 1)] = pcm[i];
		else for (Uint32 at = 0; (int)(at >> 16) < n; at += step) ring[to++ & (RING - 1)] = pcm[at >> 16];
		wr = to;
	}
	nread++; return true;
}
static void next_picture(void)
{
	auto &q = packet[shown % AHEAD]; film.newpal = 0; smk_picture(&film, shown, q.p, q.size); if (film.newpal) newpal = true;
	std::free(q.p); q.p = NULL; held -= q.size; shown++; fresh = true;
}
static double at_ms(int frame) { return frame * (film.us / 1000.0); }
static void over(void)
{
	const unsigned ms = (unsigned)(SDL_GetTicks() - began); if (seen > 1 && ms > 1000) { std::printf("Film: %d of its %d pictures were shown in %u seconds, %u.%u a second\n", seen, shown, ms / 1000, seen * 1000u / ms, seen * 10000u / ms % 10); std::fflush(stdout); }
	SDL_Event e; SDL_zero(e); e.type = SDL_USEREVENT_MOVIE_OVER; playing = false; sounding = false; SDL_PushEvent(&e);
}

static movie_player *owner; /* a player that Lua throws away later must not take the film of the next one with it */
movie_player::movie_player() {}
movie_player::~movie_player() noexcept { if (owner == this) { let_go(); owner = NULL; } }
void movie_player::set_renderer(SDL_Renderer *) {}
bool movie_player::movies_enabled() const { return true; }
static bool open_film(const char *name)
{
	uint8_t head[104]; let_go(); error[0] = 0;
	if (!(file = std::fopen(name, "rb"))) { std::snprintf(error, sizeof error, "The film was not found."); return false; }
	long n = std::fread(head, 1, sizeof head, file) == sizeof head ? smk_head_size(head) : 0; uint8_t *all = n ? (uint8_t *)std::malloc(n) : NULL;
	if (all) { std::memcpy(all, head, sizeof head); if ((long)std::fread(all + sizeof head, 1, n - sizeof head, file) == n - (long)sizeof head) loaded = smk_open(&film, all, n); std::free(all); }
	if (loaded && film.w == 320 && film.h == 100) film.doubled = 1; /* INTRO.SM2 does not say so itself */
	if (!loaded) { let_go(); std::snprintf(error, sizeof error, "The film cannot be read."); }
	return loaded;
}
bool movie_player::load(const char *name)
{
	owner = this;
	/* The introduction is there twice: SM4 has all of its lines, SM2 every other one and half the size:
	   the one an Amiga keeps up with, a 68060 too. */
	if (!std::strncmp(name, "file:", 5)) name += 5; /* as FFmpeg likes it */
	size_t n = std::strlen(name);
	if (n > 4 && !strcasecmp(name + n - 4, ".sm4")) { std::string half(name); half[n - 1] = '2'; if (open_film(half.c_str())) return true; }
	return open_film(name);
}
void movie_player::unload() { let_go(); }
void movie_player::play()
{
	if (!loaded) return;
	if (film.rate && !ring) ring = (Sint16 *)std::malloc(RING * sizeof(Sint16));
	silent = !film.rate || !ring || !shim_sound_open(); playing = fresh = newpal = true; paused = false;
	for (int i = 0; i < 10 && read_one(); i++) ;
	if (nread) next_picture(); else { over(); return; }
	base = began = SDL_GetTicks(); seen = 0; sounding = !silent;
}
void movie_player::stop() { if (playing) over(); }
void movie_player::togglePause()
{
	if (!playing) return; paused = !paused;
	if (paused) { pause_began = SDL_GetTicks(); sounding = false; } else { base += SDL_GetTicks() - pause_began; sounding = !silent; }
}
void movie_player::skip_to(double ms)
{
	if (!playing || at_ms(shown) >= ms) return;
	sounding = false; silent = true; int last = film.frames - 1;
	while (at_ms(shown) < ms && shown <= last) { if (nread == shown && !read_one()) break; next_picture(); }
	base = SDL_GetTicks() - (Uint64)at_ms(shown - 1); pause_began = SDL_GetTicks();
}
int movie_player::get_native_height() const { return loaded ? film.h << film.doubled : 0; }
int movie_player::get_native_width() const { return loaded ? film.w : 0; }
bool movie_player::has_audio_track() const { return loaded && film.rate; }
double movie_player::get_movie_length() const { return loaded ? at_ms(film.frames) : 0; }
const char *movie_player::get_last_error() const { return error; }
void movie_player::clear_last_error() { error[0] = 0; }
double movie_player::refresh(const SDL_Rect &to)
{
	if (!loaded) return 0;
	if (shown_it) { smk_clean(&film); shown_it = false; }
	if (playing && !paused) {
		Uint64 now = SDL_GetTicks(), stop = now + 150;
		if (!silent && nread < film.frames) { /* the picture keeps to the sound */
			long heard = (long)((Uint64)rd * 1000 / RATE) - LATENCY, t = (long)(now - base);
			if (heard > 0 && (t - heard > 90 || heard - t > 90)) base = now - heard;
		}
		double t = (double)(now - base);
		do {
			if (shown >= film.frames || at_ms(shown) > t) break;
			if (nread == shown && !read_one()) break;
			next_picture();
		} while (SDL_GetTicks() < stop);
		if (at_ms(film.frames) <= t && shown >= film.frames) over();
		else for (int i = 0; i < 4 && nread - shown < AHEAD && (i == 0 || at_ms(shown) > (double)(SDL_GetTicks() - base) + 15); i++) if (!read_one()) break;
	}
	shim_film(film.px, film.w, film.h, film.pal, newpal, film.x0, film.x1, fresh, to.x, to.y, to.w, to.h);
	if (fresh) seen++; shown_it = fresh; fresh = newpal = false; /* what changed is still needed until the picture is on the screen */
	return at_ms(shown > 0 ? shown - 1 : 0);
}
void movie_player::deallocate_picture_buffer() {}
void movie_player::allocate_picture_buffer() {}
void movie_player::read_streams() {}
void movie_player::run_video() {}
void movie_player::copy_audio_to_stream(SDL_AudioStream *, std::size_t) {}
