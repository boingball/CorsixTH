/* Sound effects and music: up to 33 sounds mixed at 22050 Hz, the rate of nearly all of the game's. On the Amiga a process of
   its own asks for the next piece (plat_sound.c); the PC build writes to the file named in SHIM_SOUND, if any. */
#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "plat.h"
#include "music.h"
#define RATE 22050
#define TRACKS 40
#define MUSIC_LEAVES (6ul << 20) /* what music leaves free for the game */
struct MIX_Mixer { int dummy; };
struct MIX_Audio { Sint16 *pcm; Uint32 len, rate; Score *score; }; /* a score: music, and no pcm */
struct MIX_Track {
	MIX_Audio *audio; volatile int state; /* 0 stopped, 1 playing, 2 paused */
	volatile bool over; Uint32 pos, frac, step, ratio; int gain, loops; /* 16.16; 256 is full volume; -1 is for ever */
	MIX_TrackStoppedCallback stopped; void *data;
};
void shim_film_mix(int *sum, int n); bool shim_film_sounds(void);
static MIX_Track track[TRACKS]; static int ntracks; static MIX_Mixer the_mixer;
#ifndef __amigaos__
static std::FILE *out; static int plat_sound_open(plat_mix) { const char *n = std::getenv("SHIM_SOUND"); if (n && !out) out = std::fopen(n, "wb"); return 1; }
static void plat_sound_close(void) { if (out) std::fclose(out); out = NULL; } static void plat_sound_lock(void) {} static void plat_sound_unlock(void) {}
#endif
/* Runs in the sound process: no library calls and no floating point in here. The upper eight bits go to one
   Paula channel and the next six to another, at 1/64 of the volume. */
static void mix(signed char *hi, signed char *lo, int n)
{
	static int sum[PLAT_SOUND_LEN]; int i, k; bool any = false;
	for (i = 0; i < n; i++) sum[i] = 0;
	for (k = 0; k < ntracks; k++) {
		MIX_Track *t = track + k; if (t->state != 1) continue;
		if (t->audio->score) { any = true; if (!music_mix(t->audio->score, sum, n, t->gain)) { if (t->loops && music_start(t->audio->score)) { if (t->loops > 0) t->loops--; } else { t->state = 0; t->over = true; } } continue; }
		const Sint16 *pcm = t->audio->pcm; const Uint32 len = t->audio->len, whole = t->step >> 16, part = t->step & 0xffff; const int gain = t->gain;
		Uint32 pos = t->pos, frac = t->frac; any = true;
		for (i = 0; i < n;) {
			if (pos >= len) {
				if (t->loops == 0) { t->state = 0; t->over = true; break; }
				if (t->loops > 0) t->loops--; pos -= len; if (pos >= len) pos = 0;
			}
			if (t->step == 0x10000) { int m = len - pos < (Uint32)(n - i) ? (int)(len - pos) : n - i; const Sint16 *p = pcm + pos; int *s = sum + i; pos += m; i += m; while (m--) *s++ += *p++ * gain; }
			else for (; i < n && pos < len; i++) { sum[i] += pcm[pos] * gain; frac += part; pos += whole + (frac >> 16); frac &= 0xffff; }
		}
		t->pos = pos; t->frac = frac;
	}
	if (shim_film_sounds()) { shim_film_mix(sum, n); any = true; }
	if (!any) { for (i = 0; i < n; i++) hi[i] = lo[i] = 0; return; }
	for (i = 0; i < n; i++) { int v = sum[i] >> 8; if (v > 32767) v = 32767; else if (v < -32768) v = -32768; hi[i] = (signed char)(v >> 8); lo[i] = (signed char)(v >> 2 & 63); }
}
static bool sound_on;
bool shim_sound_open(void) { return sound_on; } /* is there anybody to play the sound? */
MIX_Mixer *MIX_CreateMixerDevice(SDL_AudioDeviceID, const SDL_AudioSpec *) { ntracks = 0; sound_on = plat_sound_open(mix); return sound_on ? &the_mixer : NULL; }
void MIX_DestroyMixer(MIX_Mixer *) { plat_sound_close(); ntracks = 0; sound_on = false; }
MIX_Track *MIX_CreateTrack(MIX_Mixer *) { if (ntracks == TRACKS) return NULL; MIX_Track *t = track + ntracks; *t = MIX_Track(); t->gain = 256; t->ratio = 0x10000; ntracks++; return t; }
bool MIX_SetTrackStoppedCallback(MIX_Track *t, MIX_TrackStoppedCallback f, void *d) { t->stopped = f; t->data = d; return true; }
bool MIX_SetTrackGain(MIX_Track *t, float g) { t->gain = g <= 0 ? 0 : g >= 1 ? 256 : (int)(g * 256 + 0.5f); return true; }
bool MIX_SetTrackFrequencyRatio(MIX_Track *t, float r) { t->ratio = (Uint32)(r * 65536 + 0.5f); return true; }
bool MIX_SetTrackAudio(MIX_Track *t, MIX_Audio *a) { plat_sound_lock(); t->state = 0; t->over = false; MIX_Audio *old = t->audio; t->audio = a; plat_sound_unlock(); if (old && old != a && old->score) music_forget(old->score); return true; }
static Sint64 next_loops;
bool shim_set_loops(Sint64 n) { next_loops = n; return true; }
bool MIX_PlayTrack(MIX_Track *t, SDL_PropertiesID)
{
	if (!t->audio) return false;
	if (t->audio->score) { /* without the memory for its notes the game goes on in silence */
		plat_sound_lock(); t->state = 0; t->over = false; t->loops = (int)next_loops; plat_sound_unlock();
#ifdef __amigaos__
		if (plat_memory() < music_bytes(t->audio->score) + MUSIC_LEAVES) return true;
#endif
		if (music_start(t->audio->score)) t->state = 1;
		return true;
	}
	plat_sound_lock();
	t->pos = t->frac = 0; t->step = t->audio->rate == RATE ? t->ratio : (Uint32)((Uint64)t->ratio * t->audio->rate / RATE); t->loops = (int)next_loops; t->over = false; t->state = 1;
	plat_sound_unlock(); return true;
}
bool MIX_PauseTrack(MIX_Track *t) { plat_sound_lock(); if (t->state == 1) t->state = 2; plat_sound_unlock(); return true; }
bool MIX_ResumeTrack(MIX_Track *t) { if (t->state == 2) t->state = 1; return true; }
bool MIX_StopTrack(MIX_Track *t, Sint64) { plat_sound_lock(); t->state = 0; t->over = false; plat_sound_unlock(); if (t->audio && t->audio->score) music_forget(t->audio->score); return true; }
bool MIX_TrackPaused(MIX_Track *t) { return t->state == 2; }
/* A WAV file with 8 or 16 bits; two channels become one. */
static Uint32 le(const Uint8 *p, int n) { Uint32 v = 0; while (n--) v = v << 8 | p[n]; return v; }
MIX_Audio *MIX_LoadAudio_IO(MIX_Mixer *, SDL_IOStream *s, bool, bool close)
{
	const Uint8 *p = s->base, *end = p + s->size, *fmt = NULL, *data = NULL; Uint32 size = 0; MIX_Audio *a = NULL;
	if (s->size >= 12 && !std::memcmp(p, "RIFF", 4)) for (p += 12; p + 8 <= end;) {
		Uint32 n = le(p + 4, 4); if (n > (Uint32)(end - p - 8)) n = (Uint32)(end - p - 8);
		if (!std::memcmp(p, "fmt ", 4) && n >= 16) fmt = p + 8; else if (!std::memcmp(p, "data", 4)) { data = p + 8; size = n; break; }
		p += 8 + n + (n & 1);
	}
	if (fmt && data && le(fmt, 2) == 1) {
		const int ch = (int)le(fmt + 2, 2), bytes = (int)le(fmt + 14, 2) / 8;
		if ((ch == 1 || ch == 2) && (bytes == 1 || bytes == 2) && size >= (Uint32)(ch * bytes) && (a = (MIX_Audio *)std::malloc(sizeof *a))) {
			a->score = NULL; a->len = size / (ch * bytes); a->rate = le(fmt + 4, 4); a->pcm = (Sint16 *)std::malloc(a->len * 2);
			if (!a->pcm) { std::free(a); a = NULL; }
			else for (Uint32 i = 0; i < a->len; i++) { int v = 0; for (int c = 0; c < ch; c++, data += bytes) v += bytes == 1 ? (data[0] - 128) * 256 : (Sint16)(data[0] | data[1] << 8); a->pcm[i] = (Sint16)(v / ch); }
		}
	}
	if (close) SDL_CloseIO(s);
	return a;
}
void MIX_DestroyAudio(MIX_Audio *a)
{
	if (!a) return; plat_sound_lock();
	for (int k = 0; k < ntracks; k++) if (track[k].audio == a) { if (track[k].state) track[k].over = true; track[k].state = 0; track[k].audio = NULL; }
	plat_sound_unlock(); if (a->score) music_free(a->score); std::free(a->pcm); std::free(a);
}
static SDL_IOStream *next_file;
void shim_music_file(void *s) { next_file = (SDL_IOStream *)s; }
MIX_Audio *MIX_LoadAudioWithProperties(SDL_PropertiesID)
{
	SDL_IOStream *s = next_file; next_file = NULL; if (!s) return NULL;
	Score *m = music_load(s->base, (size_t)s->size); SDL_CloseIO(s); if (!m) return NULL;
	MIX_Audio *a = (MIX_Audio *)std::calloc(1, sizeof *a); if (!a) { music_free(m); return NULL; } a->score = m; return a;
}
unsigned long shim_audio_bytes(MIX_Audio *a) { return a->len * 2; }
bool shim_audio_busy(MIX_Audio *a) { for (int k = 0; k < ntracks; k++) if (track[k].audio == a && track[k].state) return true; return false; }
void shim_sound_pump(unsigned ms)
{
#ifndef __amigaos__
	static unsigned due; static signed char hi[PLAT_SOUND_LEN], lo[PLAT_SOUND_LEN];
	for (due += ms * RATE; due >= PLAT_SOUND_LEN * 1000u; due -= PLAT_SOUND_LEN * 1000u) { mix(hi, lo, PLAT_SOUND_LEN); if (out) for (int i = 0; i < PLAT_SOUND_LEN; i++) { Sint16 v = (Sint16)(hi[i] * 256 + lo[i] * 4); std::fwrite(&v, 2, 1, out); } }
#endif
	for (int k = 0; k < ntracks; k++) if (track[k].over) { track[k].over = false; if (track[k].stopped) track[k].stopped(track[k].data, track + k); }
}
