/* Music: plays a MIDI file with the sounds of an AdLib card, from the game's own instruments (SOUND/SAMPLE.AD, in the
   format of the Miles Sound System). Each different note of a tune is computed once, as it's first heard, and kept while
   the tune plays, so later notes are only mixed. No floating point: many of these Amigas have none. */
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
#include "music.h"
typedef unsigned char U8; typedef unsigned int U32; typedef unsigned long long U64; typedef short S16;
#define RATE 22050
#define STEP 16                      /* samples between two looks at the envelopes */
#define VOICES 24
/* ---- the instruments ---- */
struct Patch { U8 bank, number, note; U8 r[11]; }; /* r: the modulator's 20 40 60 80 E0, C0, the carrier's 20 40 60 80 E0 */
static std::vector<Patch> patches;
bool music_bank(const U8 *d, size_t n)
{
	std::vector<Patch> got;
	for (size_t i = 0; i + 6 <= n && d[i + 1] != 255; i += 6) {
		const U32 at = d[i + 2] | d[i + 3] << 8 | d[i + 4] << 16 | (U32)d[i + 5] << 24;
		if (n < 14 || at > n - 14 || d[at] != 14 || d[at + 1]) continue; /* others are for later cards */
		Patch p; p.bank = d[i + 1]; p.number = d[i]; p.note = d[at + 2]; std::memcpy(p.r, d + at + 3, 11); got.push_back(p);
	}
	if (got.empty()) return false; patches.swap(got); return true;
}
static const Patch *find_patch(int bank, int number) { for (const Patch &p : patches) if (p.bank == bank && p.number == number) return &p; return NULL; }
/* ---- tables ---- */
static S16 wave[4][1024]; static U32 level[512]; /* 2^15 at 0, and 0.1875 dB less each */
static U32 pitch[12]; /* of the notes 60 to 71, in 1/65536 Hz */
static void tables(void)
{
	static bool made; int i; if (made) return; made = true;
	/* a sine from its own recurrence, in 30 bits: s(n+1) = 2 cos(d) s(n) - s(n-1) */
	const long long twocos = 2147443222LL; /* 2 cos(pi / 512) * 2^30 */ long long a = 0, b = 6588356LL; /* sin(pi / 512) * 2^30 */
	for (i = 0; i <= 256; i++) { const S16 v = (S16)((a * 8168 + (1 << 29)) >> 30); wave[0][i] = v; wave[0][512 - i] = v; wave[0][512 + i] = -v; wave[0][(1024 - i) & 1023] = -v; const long long c = ((twocos * b) >> 30) - a; a = b; b = c; }
	wave[0][0] = 0;
	for (i = 0; i < 1024; i++) { const S16 v = wave[0][i]; wave[1][i] = i < 512 ? v : 0; wave[2][i] = v < 0 ? -v : v; wave[3][i] = i & 256 ? 0 : wave[0][i & 511]; }
	U64 l = (U64)1 << 47; for (i = 0; i < 512; i++) { level[i] = (U32)(l >> 32); l = l / 65536 * 64136; } /* 10^(-0.1875 / 20) */
	static const U32 hz[12] = { 17145893, 18165441, 19245614, 20390018, 21602472, 22887021, 24247954, 25689812, 27217409, 28835840, 30550508, 32367136 }; std::memcpy(pitch, hz, sizeof pitch);
}
/* ---- a note, as the chip makes it ---- */
struct Op { U32 phase, step; const S16 *wave; int env, stage, sustain, base; U32 due; int rate[4]; bool hold, tremolo, vibrato; }; /* stage 0 attack, 1 decay, 2 sustain */
struct Tone { const Patch *p; int note; bool wheel; Op m, c; int fb, last[2]; bool both; U32 clock, len, made; S16 *pcm; U32 fade; };
static int envelope_rate(int r, int scale) { return r ? std::min(63, r * 4 + scale) : 0; }
/* What a rate adds to the attenuation in STEP samples, in 1/65536: 2^(g - 13) times 4 to 7 quarters for each of the chip's
   49716 samples a second */
static U32 rate_step(int rate) { if (rate < 4) return 0; const int g = rate >> 2; return (U32)(((U64)(4 + (rate & 3)) << g) * 4617 / 64 * STEP / 16); }
static void start_op(Op &o, const U8 *r, int wave_reg, int note, bool wheel)
{
	static const U8 mult[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };
	static const U8 ksl[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 }; static const U8 shift[4] = { 8, 1, 2, 0 };
	const int octave = note / 12 - 2, half = note % 12; int block = std::max(0, std::min(7, octave)), fnum;
	const U32 f = octave >= 3 ? pitch[half] << (octave - 3) : pitch[half] >> (3 - octave); /* 1/65536 Hz */
	while ((fnum = (int)(((U64)f << (20 - block)) / 49716 >> 16)) > 1023 && block < 7) block++;
	fnum = std::min(1023, fnum);
	const int code = block << 1 | fnum >> 9, scale = r[0] & 16 ? code : code >> 2;
	o.phase = 0; o.step = (U32)(((U64)f * mult[r[0] & 15] << 15) / RATE); /* f / 65536 * mult / 2 * 2^32 / RATE */
	o.wave = wave[wave_reg & 3]; o.env = 511; o.stage = 0; o.due = 0; o.hold = r[0] & 32; o.tremolo = r[0] & 128 || wheel; o.vibrato = r[0] & 64 || wheel;
	o.sustain = (r[3] >> 4) == 15 ? 31 * 16 : (r[3] >> 4) * 16;
	o.rate[0] = envelope_rate(r[2] >> 4, scale); o.rate[1] = envelope_rate(r[2] & 15, scale); o.rate[2] = o.hold ? 0 : envelope_rate(r[3] & 15, scale); o.rate[3] = envelope_rate(r[3] & 15, scale);
	o.base = std::max(0, (ksl[fnum >> 6] << 2) - ((8 - block) << 5)) >> shift[r[1] >> 6];
	if (o.rate[0] >= 60) { o.env = 0; o.stage = 1; }
}
static void start_tone(Tone &t)
{
	const U8 *r = t.p->r; const int note = std::max(12, std::min(127, t.note));
	start_op(t.m, r, r[4], note, t.wheel); start_op(t.c, r + 6, r[10], note, t.wheel);
	t.fb = r[5] >> 1 & 7; t.both = r[5] & 1; t.last[0] = t.last[1] = 0; t.clock = 0; t.made = 0; t.fade = rate_step(t.c.rate[3]);
	/* The carrier is computed at its loudest: how loud a note is, is up to the mixer. */
	if (t.both) t.m.base = std::max(0, t.m.base + ((r[1] & 63) - (r[7] & 63)) * 4); else t.m.base += (r[1] & 63) * 4;
}
static void envelope(Op &o)
{
	if (o.stage == 0) {
		o.due += rate_step(o.rate[0]); while (o.due >= 65536 && o.env > 0) { o.due -= 65536; o.env += ~o.env >> 3; }
		if (o.env <= 0) { o.env = 0; o.stage = 1; o.due = 0; }
		return;
	}
	if (o.stage == 1 && o.env >= o.sustain) o.stage = 2;
	o.due += rate_step(o.rate[o.stage]); o.env = std::min(511, o.env + (int)(o.due >> 16)); o.due &= 65535;
	if (o.stage == 1 && o.env > o.sustain) o.env = o.sustain;
}
static void make_tone(Tone &t, U32 upto)
{
	static const signed char wobble[8] = { 0, 4, 8, 4, 0, -4, -8, -4 }; /* deep vibrato is 14 cents: a 124th */
	upto = std::min((upto + STEP - 1) & ~(STEP - 1), t.len);
	while (t.made < upto) {
		if (t.c.env >= 511 && t.c.stage && (!t.both || t.m.env >= 511)) { std::memset(t.pcm + t.made, 0, (t.len - t.made) * sizeof(S16)); t.made = t.len; return; } /* it has died away */
		envelope(t.m); envelope(t.c); t.clock += STEP;
		const int q = t.clock % (RATE * 10 / 37) * 52 / (RATE * 10 / 37), tremolo = q < 26 ? q : 52 - q, v = wobble[t.clock / (RATE * 10 / 61 / 8) & 7];
		const int mg = level[std::min(511, t.m.env + t.m.base + (t.m.tremolo ? tremolo : 0))], cg = level[std::min(511, t.c.env + t.c.base + (t.c.tremolo ? tremolo : 0))];
		const U32 ms = t.m.vibrato ? t.m.step + (int)(t.m.step >> 10) * v : t.m.step, cs = t.c.vibrato ? t.c.step + (int)(t.c.step >> 10) * v : t.c.step;
		const S16 *mw = t.m.wave, *cw = t.c.wave; U32 mp = t.m.phase, cp = t.c.phase; int a = t.last[0], b = t.last[1]; const int fb = t.fb ? 10 - t.fb : 0;
		S16 *to = t.pcm + t.made, *const end = to + STEP;
		if (t.both) do { const int o = mw[(mp >> 22) + (fb ? (a + b) >> fb : 0) & 1023] * mg >> 15; mp += ms; a = b; b = o; *to++ = (S16)(o + (cw[cp >> 22] * cg >> 15)); cp += cs; } while (to < end);
		else if (fb) do { const int o = mw[(mp >> 22) + ((a + b) >> fb) & 1023] * mg >> 15; mp += ms; a = b; b = o; *to++ = (S16)(cw[(cp >> 22) + (o >> 1) & 1023] * cg >> 15); cp += cs; } while (to < end);
		else do { const int o = mw[mp >> 22] * mg >> 15; mp += ms; *to++ = (S16)(cw[(cp >> 22) + (o >> 1) & 1023] * cg >> 15); cp += cs; } while (to < end);
		t.m.phase = mp; t.c.phase = cp; t.last[0] = a; t.last[1] = b; t.made += STEP;
	}
}
/* ---- a tune ---- */
struct Note { U32 start, end; unsigned short tone, down; }; /* down: how much quieter, in steps of the envelope */
struct Voice { Tone *t; U32 at, held; U32 down; bool on; };
struct Score { std::vector<Note> notes; std::vector<Tone> tones; U32 end, bytes; S16 *memory; U32 now; size_t next; Voice voice[VOICES]; };
struct Reader { const U8 *p, *end; bool bad; int byte(void) { if (p >= end) { bad = true; return 0; } return *p++; } U32 number(int n) { U32 v = 0; while (n--) v = v << 8 | byte(); return v; } U32 length(void) { U32 v = 0; int c, n = 0; do { c = byte(); v = v << 7 | (c & 127); } while (c & 128 && ++n < 4); return v; } };
struct Event { U32 tick; int what, a, b; }; /* what: the status byte, or 0x100 for the tempo in a */
Score *music_load(const U8 *data, size_t size)
{
	Reader in = { data, data + size, false }; std::vector<Event> ev;
	if (patches.empty() || size < 14 || std::memcmp(data, "MThd", 4)) return NULL;
	in.p += 4; U32 head = in.number(4); in.number(2); int tracks = in.number(2); const U32 beat = in.number(2); if (head > size - 8 || !beat || beat & 0x8000) return NULL; in.p = data + 8 + head;
	while (tracks-- > 0 && in.end - in.p >= 8) {
		const bool ours = !std::memcmp(in.p, "MTrk", 4); in.p += 4; U32 n = in.number(4); if (n > (U32)(in.end - in.p)) n = in.end - in.p;
		Reader t = { in.p, in.p + n, false }; in.p += n; U32 tick = 0; int status = 0;
		while (ours && t.p < t.end && !t.bad) {
			tick += t.length(); int c = t.byte();
			if (c == 0xff) { const int kind = t.byte(); const U32 l = t.length(); if (l > (U32)(t.end - t.p)) break; if (kind == 0x51 && l == 3) { ev.push_back({ tick, 0x100, t.p[0] << 16 | t.p[1] << 8 | t.p[2], 0 }); } t.p += l; if (kind == 0x2f) { ev.push_back({ tick, 0x200, 0, 0 }); break; } continue; }
			if (c >= 0xf0) { const U32 l = t.length(); if (l > (U32)(t.end - t.p)) break; t.p += l; continue; }
			int a; if (c & 128) { status = c; a = t.byte(); } else a = c; if (!status) break;
			const int kind = status >> 4, b = kind == 12 || kind == 13 ? 0 : t.byte(); if (!t.bad) ev.push_back({ tick, status, a & 127, b & 127 });
		}
	}
	std::stable_sort(ev.begin(), ev.end(), [](const Event &x, const Event &y) { return x.tick < y.tick; });
	tables(); Score *s = new Score(); s->memory = NULL; s->bytes = 0; s->end = 0;
	static const U8 touch[16] = { 82, 85, 88, 91, 94, 97, 100, 103, 106, 109, 112, 115, 118, 121, 124, 127 }; /* as the Miles driver has it */
	int program[16] = { 0 }, volume[16], expression[16], wheel[16] = { 0 }, open[16][128]; for (int i = 0; i < 16; i++) { volume[i] = 100; expression[i] = 127; for (int k = 0; k < 128; k++) open[i][k] = -1; }
	U32 tempo = 500000, tick = 0; U64 time = 0; /* 1/65536 of a sample */
	for (const Event &e : ev) {
		time += (U64)(e.tick - tick) * tempo / beat * 144507 / 100; tick = e.tick; const U32 at = (U32)(time >> 16); s->end = at; /* 22050 * 65536 / 1000000 = 1445.07 */
		if (e.what == 0x100) { if (e.a) tempo = e.a; continue; } if (e.what >= 0x200) continue;
		const int kind = e.what >> 4, ch = e.what & 15;
		if (kind == 12) program[ch] = e.a;
		else if (kind == 11) { if (e.a == 7) volume[ch] = e.b; else if (e.a == 11) expression[ch] = e.b; else if (e.a == 1) wheel[ch] = e.b; }
		else if (kind == 8 || kind == 9) {
			int &was = open[ch][e.a]; if (was >= 0) { s->notes[was].end = std::max(at, s->notes[was].start + 1); was = -1; } if (kind == 8 || !e.b) continue;
			const Patch *p = ch == 9 ? find_patch(127, e.a) : find_patch(0, program[ch]); if (!p) continue;
			const int note = ch == 9 ? p->note : e.a + (signed char)p->note; const bool deep = wheel[ch] >= 64; size_t k;
			for (k = 0; k < s->tones.size(); k++) if (s->tones[k].p == p && s->tones[k].note == note && s->tones[k].wheel == deep) break;
			if (k == s->tones.size()) { Tone t = Tone(); t.p = p; t.note = note; t.wheel = deep; t.pcm = NULL; start_tone(t); s->tones.push_back(t); }
			int v = volume[ch] * expression[ch] / 127; if (v) v++; v = std::min(127, v) * touch[e.b >> 3] / 127; if (v) v = std::min(127, v + 1);
			was = (int)s->notes.size(); s->notes.push_back({ at, at + 1, (unsigned short)k, (unsigned short)((63 - (63 - (p->r[7] & 63)) * v / 127) * 4) });
		}
	}
	for (int i = 0; i < 16; i++) for (int k = 0; k < 128; k++) if (open[i][k] >= 0) s->notes[open[i][k]].end = s->end;
	for (const Note &n : s->notes) { /* the longest it's held, and what it takes to fade by 60 dB, half a second at most */
		Tone &t = s->tones[n.tone]; const U32 fade = t.fade ? std::min<U32>(RATE / 2, (320u << 16) / t.fade * STEP) : RATE / 2; t.len = std::max(t.len, (n.end - n.start + fade + 2 * STEP) & ~(STEP - 1));
	}
	for (const Tone &t : s->tones) s->bytes += t.len * sizeof(S16);
	if (s->notes.empty()) { delete s; return NULL; }
	return s;
}
bool music_start(Score *s) /* with the sound process held */
{
	if (!s->memory && !(s->memory = (S16 *)std::malloc(s->bytes))) return false;
	S16 *p = s->memory; for (Tone &t : s->tones) { if (!t.pcm) { t.pcm = p; } p += t.len; }
	s->now = 0; s->next = 0; for (Voice &v : s->voice) v.on = false; return true;
}
void music_forget(Score *s) { std::free(s->memory); s->memory = NULL; for (Tone &t : s->tones) { t.pcm = NULL; start_tone(t); } }
void music_free(Score *s) { std::free(s->memory); delete s; }
unsigned long music_bytes(Score *s) { return s->bytes; }
bool music_mix(Score *s, int *sum, int n, int gain) /* false at the end of the tune */
{
	static int part[1024]; const U32 from = s->now, to = from + n; bool any = false; if (n > 1024) return false; /* PLAT_SOUND_LEN */
	for (; s->next < s->notes.size() && s->notes[s->next].start < to; s->next++) {
		const Note &e = s->notes[s->next]; Voice *v = NULL, *old = s->voice;
		for (Voice &k : s->voice) if (!k.on) { v = &k; break; } else if (k.at > old->at) old = &k;
		if (!v) v = old; v->on = true; v->t = &s->tones[e.tone]; v->down = (U32)e.down << 16; v->held = e.end - e.start; v->at = 0 - (e.start - from); /* below 0: later in this piece */
	}
	for (Voice &v : s->voice) if (v.on) {
		Tone &t = *v.t; int i = 0; if (!any) { any = true; std::memset(part, 0, n * sizeof(int)); } if ((int)v.at < 0) { i = -(int)v.at; v.at = 0; }
		if (t.made < v.at + (n - i)) make_tone(t, v.at + (n - i));
		while (i < n) {
			if (v.at >= t.len || v.down >= 511u << 16) { v.on = false; break; }
			U32 m = std::min<U32>(n - i, t.len - v.at); int down = v.down >> 16;
			if (v.at < v.held) m = std::min(m, v.held - v.at); else { m = std::min<U32>(m, STEP); v.down += t.fade; if (v.at + 128 > t.len) v.down += 60 << 16; }
			const int g = level[down] >> 3; const S16 *p = t.pcm + v.at; int *q = part + i; v.at += m; i += m; if (g) do *q++ += *p++ * g; while (--m);
		}
	}
	if (any && gain) for (int i = 0; i < n; i++) sum[i] += (part[i] >> 12) * gain;
	s->now = to; return to < s->end + RATE / 2;
}
