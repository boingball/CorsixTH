/* Screen (AGA, or 8 bits on a graphics card), mouse, keys and clock for CorsixTH. */
#include <exec/types.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/pointerclass.h>
#include <graphics/gfxbase.h>
#include <graphics/videocontrol.h>
#include <devices/timer.h>
#include <devices/inputevent.h>
#include <dos/dosextens.h>
#include <exec/execbase.h>
#include <proto/dos.h>
#include <unistd.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/timer.h>
#include <proto/keymap.h>
#include <proto/cybergraphics.h>
#include <cybergraphx/cybergraphics.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include "amiga_c2p8.h"
#include "plat.h"
#define W 640
#define H 480
struct Library *KeymapBase, *CyberGfxBase; struct Device *TimerBase;
static struct Screen *scr; static struct Window *win; static struct BitMap *bm; static UBYTE *shadow;
/* Scrolling: two bitmaps, each larger than the screen. While the map stays, one of them is changed in place. When it moves,
   the other one is brought up to date for the new place, where most of it is right already, and then the display goes there:
   the panel and the windows do not shake, and only what is new goes to Chip RAM. */
static struct BitMap *side[2]; static UBYTE *side_shadow[2]; static int bw = W, bh = 512, atx, aty, front; static UWORD *nopointer;
static struct timerequest tr; static struct EClockVal t0; static ULONG efreq;
static int mx = 320, my = 240, mods, ox, oy = 16; /* ox, oy: where the picture is on the screen */
/* Which screen? CORSIXTH_DISPLAY says AGA or RTG. Without it: the graphics card if Workbench is on it
   or there is no AGA. The answer is the card's smallest 8-bit mode that holds the picture. */
static ULONG card_mode = INVALID_ID;
int plat_card(void)
{
	static int known, card; char want[8] = ""; int force; ULONG id = INVALID_ID; long least = 0x7fffffff;
	if (known) return card; known = 1;
	GetVar((STRPTR)"CORSIXTH_DISPLAY", (STRPTR)want, sizeof want, 0); force = !strcasecmp(want, "RTG");
	if (!strcasecmp(want, "AGA")) return 0;
	if (!(CyberGfxBase = OpenLibrary((STRPTR)CYBERGFXNAME, 40))) { if (force) printf("No graphics card software (cybergraphics.library) was found: using AGA.\n"); return 0; }
	if (!force && (GfxBase->ChipRevBits0 & GFXF_AA_LISA)) {
		struct Screen *wb = LockPubScreen(NULL); ULONG on = 0;
		if (wb) { on = GetCyberMapAttr(wb->RastPort.BitMap, CYBRMATTR_ISCYBERGFX); UnlockPubScreen(NULL, wb); }
		if (!on) return 0;
	}
	while ((id = NextDisplayInfo(id)) != INVALID_ID) {
		long w, h; if (!IsCyberModeID(id) || GetCyberIDAttr(CYBRIDATTR_DEPTH, id) != 8) continue;
		w = GetCyberIDAttr(CYBRIDATTR_WIDTH, id); h = GetCyberIDAttr(CYBRIDATTR_HEIGHT, id);
		if (w >= W && h >= H && w * h < least) { least = w * h; card_mode = id; }
	}
	card = card_mode != INVALID_ID; if (!card) printf("The graphics card has no 8-bit mode of 640x480 or more: using AGA.\n");
	return card;
}
extern void *stdout_dummy;
/* The normal build uses the FPU everywhere. Without one its first floating-point instruction is
   a line-F crash (8000000B), so check first. Integer code only in here. */
#ifdef __HAVE_68881__
#define FPUBITS (AFF_68881 | AFF_68882 | AFF_FPU40)
#else
#define FPUBITS 0xffff
#endif
static void __attribute__((constructor(101))) check_processor(void)
{
	UWORD a = SysBase->AttnFlags;
	static const char msg[] = "This CorsixTH needs a 68020 or better with an FPU (floating-point unit),\n"
		"and none was found. Use the version called CorsixTH.nofpu.\n";
	if ((a & AFF_68020) && (a & FPUBITS)) return;
	if (Output()) Write(Output(), (APTR)msg, sizeof msg - 1);
	else {
		struct Library *IntuitionBase = OpenLibrary((STRPTR)"intuition.library", 37);
		struct EasyStruct es = { sizeof es, 0, (STRPTR)"CorsixTH", (STRPTR)msg, (STRPTR)"OK" };
		if (IntuitionBase) { EasyRequestArgs(NULL, &es, NULL, NULL); CloseLibrary(IntuitionBase); }
	}
	_exit(20);
}
/* No "volume is write protected" requesters behind the game's screen: a failed write
   comes back as an error. The Shell's process outlives the program, so put it back. */
static APTR oldwinptr;
static void requesters_back(void) { ((struct Process *)FindTask(NULL))->pr_WindowPtr = oldwinptr; }
static void __attribute__((constructor)) requesters_off(void)
{
	struct Process *me = (struct Process *)FindTask(NULL);
	oldwinptr = me->pr_WindowPtr; me->pr_WindowPtr = (APTR)-1; atexit(requesters_back);
}
static void clock_open(void) { if (TimerBase) return; if (OpenDevice((STRPTR)"timer.device", UNIT_ECLOCK, (struct IORequest *)&tr, 0)) exit(20); TimerBase = tr.tr_node.io_Device; efreq = ReadEClock(&t0); }
#ifndef CLOCK_START
#define CLOCK_START 0 /* seconds; for testing hours of play */
#endif
static unsigned long long clock_now(void) { struct EClockVal t; clock_open(); ReadEClock(&t); return ((unsigned long long)t.ev_hi << 32 | t.ev_lo) - ((unsigned long long)t0.ev_hi << 32 | t0.ev_lo) + (unsigned long long)CLOCK_START * efreq; }
unsigned long plat_micros(void) { return (unsigned long)(clock_now() * 1000000ULL / efreq); } /* starts again after 71 minutes: only for measuring */
unsigned long plat_memory(void) { return AvailMem(MEMF_FAST); }
unsigned long long plat_millis(void) { return clock_now() * 1000ULL / efreq; }
/* The pointer is a sprite that Intuition moves, so it follows the mouse however long a picture takes. */
struct plat_pointer { struct BitMap *bm; Object *o; UBYTE rgb[3][3]; struct plat_pointer *next; };
static struct plat_pointer *pointers, *current;
static void pointer_show(void)
{
	int i, k; if (!win || !current) return;
	for (i = 0; i < 3; i++) { ULONG c[3]; for (k = 0; k < 3; k++) c[k] = current->rgb[i][k] * 0x01010101UL; SetRGB32(&scr->ViewPort, shim_pointer_base + 1 + i, c[0], c[1], c[2]); }
	SetWindowPointer(win, WA_Pointer, (ULONG)current->o, TAG_DONE);
}
struct plat_pointer *plat_pointer_new(const unsigned char *px, int w, int h, int hx, int hy, unsigned char (*rgb)[3])
{
	int x, y, wide = w > 32 ? 64 : w > 16 ? 32 : 16; struct plat_pointer *p = calloc(1, sizeof *p); if (!p) return 0;
	p->bm = AllocBitMap(wide, h, 2, BMF_CLEAR | BMF_DISPLAYABLE, 0); if (!p->bm) { free(p); return 0; }
	for (y = 0; y < h; y++) for (x = 0; x < w; x++) { int c = px[y * w + x], at = y * p->bm->BytesPerRow + (x >> 3), bit = 0x80 >> (x & 7); if (c & 1) p->bm->Planes[0][at] |= bit; if (c & 2) p->bm->Planes[1][at] |= bit; }
	p->o = NewObject(NULL, (STRPTR)"pointerclass", POINTERA_BitMap, (ULONG)p->bm, POINTERA_XOffset, -hx, POINTERA_YOffset, -hy, POINTERA_WordWidth, wide / 16, POINTERA_XResolution, POINTERXRESN_SCREENRES, POINTERA_YResolution, POINTERYRESN_DEFAULT, TAG_DONE);
	if (!p->o) { FreeBitMap(p->bm); free(p); return 0; }
	memcpy(p->rgb, rgb, 9); p->next = pointers; pointers = p; return p;
}
void plat_pointer_use(struct plat_pointer *p) { if (p && p != current) { current = p; pointer_show(); } }
void plat_pointer_free(struct plat_pointer *p)
{
	struct plat_pointer **q = &pointers; if (!p) return;
	while (*q && *q != p) q = &(*q)->next; if (!*q) return; /* already gone with the window */
	*q = p->next; if (p == current) { current = 0; if (win && nopointer) SetPointer(win, nopointer, 1, 16, 0, 0); }
	DisposeObject(p->o); WaitBlit(); FreeBitMap(p->bm); free(p);
}
static void film_shut(void);
static void shut(void)
{
	film_shut();
	if (win) { ClearPointer(win); CloseWindow(win); win = 0; } while (pointers) plat_pointer_free(pointers); if (scr) { if (side[1]) { WaitTOF(); scr->ViewPort.RasInfo->BitMap = side[0]; scr->ViewPort.RasInfo->RxOffset = scr->ViewPort.RasInfo->RyOffset = 0; } CloseScreen(scr); } if (side[1]) { WaitBlit(); FreeBitMap(side[0]); FreeBitMap(side[1]); free(side_shadow[0]); free(side_shadow[1]); side[0] = side[1] = 0; } else { if (bm) { WaitBlit(); FreeBitMap(bm); } free(shadow); } if (nopointer) FreeVec(nopointer); if (TimerBase) CloseDevice((struct IORequest *)&tr); if (CyberGfxBase) CloseLibrary(CyberGfxBase); if (KeymapBase) CloseLibrary(KeymapBase);
	win = 0; scr = 0; bm = 0; shadow = 0; nopointer = 0; TimerBase = 0; KeymapBase = 0; CyberGfxBase = 0;
}
/* The largest pair that leaves enough Chip RAM for the films, the sound and the system. */
static int sides_open(void)
{
	static const short size[][2] = { { 960, 720 }, { 896, 672 }, { 832, 640 }, { 768, 592 } }; int i, k; char no[4] = "";
	GetVar((STRPTR)"CORSIXTH_SCROLL", (STRPTR)no, sizeof no, 0); if (no[0] == '0') return 0;
	for (i = 0; i < 4; i++) {
		bw = size[i][0]; bh = size[i][1];
		for (k = 0; k < 2; k++) { side[k] = AllocBitMap(bw, bh, 8, BMF_CLEAR | BMF_DISPLAYABLE | BMF_INTERLEAVED, 0); side_shadow[k] = calloc(bw, bh); }
		if (side[0] && side[1] && side_shadow[0] && side_shadow[1] && AvailMem(MEMF_CHIP | MEMF_LARGEST) > 250000) {
			bm = side[0]; shadow = side_shadow[0]; front = 0; atx = (bw - W) / 2; aty = (bh - 512) / 2; printf("Scrolling: two pictures of %dx%d\n", bw, bh); return 1;
		}
		for (k = 0; k < 2; k++) { if (side[k]) FreeBitMap(side[k]); free(side_shadow[k]); side[k] = 0; side_shadow[k] = 0; }
	}
	bw = W; bh = 512; return 0;
}
static void display_at(void)
{
	struct RasInfo *r = scr->ViewPort.RasInfo; if (!side[1] || (r->BitMap == bm && r->RxOffset == atx && r->RyOffset == aty)) return;
	r->BitMap = bm; r->RxOffset = atx; r->RyOffset = aty; ScrollVPort(&scr->ViewPort);
}
static void put(const UBYTE *px, int x, int y, int w, int h) /* y may be in the borders above and below the picture */
{
	int i; UBYTE *chip[8]; for (i = 0; i < 8; i++) chip[i] = bm->Planes[i];
	amiga_c2p8_update(px, W, shadow, bw, chip, bm->BytesPerRow, atx + x, aty + 16 + y, w, h);
}
/* The place for the next picture. At an edge it goes to the other one, so there is room to go on. */
static void slide(int dx, int dy)
{
	static const UBYTE black[W * 16];
	atx -= dx; aty -= dy; if (atx < 0) atx = bw - W; else if (atx > bw - W) atx = 0; if (aty < 0) aty = bh - 512; else if (aty > bh - 512) aty = 0;
	front ^= 1; bm = side[front]; shadow = side_shadow[front];
	put(black, 0, -16, W, 16); put(black, 0, H, W, 16);
}
static int plat_open(void)
{
	if (win) return 1;
	int sw = W, sh = 512, card = plat_card();
	atexit(shut); atexit(plat_sound_close); KeymapBase = OpenLibrary((STRPTR)"keymap.library", 37);
	if (card) {
		sw = GetCyberIDAttr(CYBRIDATTR_WIDTH, card_mode); sh = GetCyberIDAttr(CYBRIDATTR_HEIGHT, card_mode); ox = (sw - W) / 2; oy = (sh - H) / 2;
		static const UWORD every[] = { 0xffff }; nopointer = AllocVec(16, MEMF_CHIP | MEMF_CLEAR);
		scr = OpenScreenTags(NULL, SA_DisplayID, card_mode, SA_Width, sw, SA_Height, sh, SA_Depth, 8, SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Title, (ULONG)"CorsixTH", SA_Pens, (ULONG)every, TAG_DONE);
		if (!scr) { printf("The graphics card's screen of %dx%d did not open.\n", sw, sh); return 0; }
		printf("Graphics card, %dx%d\n", sw, sh);
		SetRast(&scr->RastPort, 0);
	} else {
	ULONG mode = BestModeID(BIDTAG_NominalWidth, 640, BIDTAG_NominalHeight, 512, BIDTAG_Depth, 8, BIDTAG_MonitorID, PAL_MONITOR_ID, TAG_DONE);
	if (mode == INVALID_ID) mode = HIRESLACE_KEY;
	if (!sides_open()) {
	bm = AllocBitMap(W, 512, 8, BMF_CLEAR | BMF_DISPLAYABLE | BMF_INTERLEAVED, 0); if (!bm) bm = AllocBitMap(W, 512, 8, BMF_CLEAR | BMF_DISPLAYABLE, 0);
	if (!bm) { printf("Not enough Chip RAM for the picture.\n"); return 0; }
	shadow = calloc(W, 512);
	}
	nopointer = AllocVec(16, MEMF_CHIP | MEMF_CLEAR);
	scr = OpenScreenTags(NULL, SA_DisplayID, mode, SA_Width, W, SA_Height, 512, SA_Depth, 8, SA_BitMap, (ULONG)bm, SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Title, (ULONG)"CorsixTH", TAG_DONE);
	if (!scr) { printf("The AGA screen did not open.\n"); return 0; }
	}
	win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Left, 0, WA_Top, 0, WA_Width, sw, WA_Height, sh, WA_Backdrop, TRUE, WA_Borderless, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_NoCareRefresh, TRUE, WA_ReportMouse, TRUE, WA_IDCMP, IDCMP_RAWKEY | IDCMP_MOUSEMOVE | IDCMP_MOUSEBUTTONS, TAG_DONE);
	if (!win) return 0;
	mx = win->MouseX - ox; my = win->MouseY - oy; if (mx < 0) mx = 0; if (mx >= W) mx = W - 1; if (my < 0) my = 0; if (my >= H) my = H - 1;
	if (nopointer) SetPointer(win, nopointer, 1, 16, 0, 0);
	if (!card) { /* the group of colours for the pointer's sprite; the system counts them in ones or in 16s */
		static struct TagItem get[] = { { VTAG_SPEVEN_BASE_GET, 0 }, { VTAG_END_CM, 0 } }, set[] = { { VTAG_SPEVEN_BASE_SET, 0 }, { VTAG_END_CM, 0 } };
		VideoControl(scr->ViewPort.ColorMap, get); set[0].ti_Data = get[0].ti_Data == 1 ? shim_pointer_base >> 4 : shim_pointer_base;
		if (VideoControl(scr->ViewPort.ColorMap, set)) printf("The pointer keeps its own colours.\n");
		MakeScreen(scr); RethinkDisplay(); if (getenv("CORSIXTH_DEBUG")) printf("pointer colours: %d, before %ld\n", shim_pointer_base, (long)get[0].ti_Data);
	}
	pointer_show();
	return 1;
}
static void load_colours(unsigned char (*pal)[3]) /* NULL: all black */
{
	static ULONG t[1 + 768 + 1]; int i; t[0] = 256UL << 16; for (i = 0; i < 768; i++) t[1 + i] = pal ? pal[i / 3][i % 3] * 0x01010101UL : 0; t[769] = 0; LoadRGB32(&scr->ViewPort, t);
}
void plat_present(const unsigned char *px, unsigned char (*pal)[3], int newpal, int nbox, short (*box)[4])
{
	if (!plat_open()) exit(20);
	/* Other colours come with another picture: neither is seen with those of the other. */
	const int dark = newpal && nbox > 0 && shim_filming != 1; if (dark) load_colours(NULL); else if (newpal) load_colours(pal);
	{ static int hidden; int hide = shim_filming == 1; if (hide != hidden) { hidden = hide; if (hide) { if (nopointer) SetPointer(win, nopointer, 1, 16, 0, 0); } else pointer_show(); } }
	if (!bm) for (; nbox > 0; nbox--, box++) { int x = (*box)[0], y = (*box)[1]; WriteChunkyPixels(win->RPort, x + ox, y + oy, (*box)[2] + ox - 1, (*box)[3] + oy - 1, (UBYTE *)px + y * W + x, W); }
	else {
		if (side[1] && nbox > 0 && (shim_slidx | shim_slidy)) slide(shim_slidx, shim_slidy);
		for (; nbox > 0; nbox--, box++) { int x = (*box)[0], y = (*box)[1]; put(px + y * W + x, x, y, (*box)[2] - x, (*box)[3] - y); }
		display_at();
	}
	if (dark) load_colours(pal); if (newpal && shim_filming != 1) pointer_show();
}
/* The screen for films */
static struct Screen *film; static struct Window *film_win; static struct BitMap *film_bm; static UBYTE *film_shadow; static int film_front;
static void film_shut(void)
{
	if (film_win) { ClearPointer(film_win); CloseWindow(film_win); } if (film) CloseScreen(film); if (film_bm) { WaitBlit(); FreeBitMap(film_bm); } free(film_shadow);
	film_win = 0; film = 0; film_bm = 0; film_shadow = 0; film_front = 0;
}
int plat_film(const unsigned char *px, int h, const short *x0, const short *x1, unsigned char (*pal)[3], int newpal, int whole)
{
	int i; UBYTE *chip[8];
	if (!px) { if (film) { ScreenToFront(scr); ActivateWindow(win); film_shut(); } return 0; }
	if (!plat_open()) exit(20); if (card_mode != INVALID_ID) return 0;
	if (!film) {
		ULONG mode = BestModeID(BIDTAG_NominalWidth, 320, BIDTAG_NominalHeight, 256, BIDTAG_Depth, 8, BIDTAG_MonitorID, PAL_MONITOR_ID, TAG_DONE); if (mode == INVALID_ID) mode = LORES_KEY;
		film_bm = AllocBitMap(320, 256, 8, BMF_CLEAR | BMF_DISPLAYABLE | BMF_INTERLEAVED, 0); film_shadow = calloc(320, 256);
		if (film_bm && film_shadow) film = OpenScreenTags(NULL, SA_DisplayID, mode, SA_Width, 320, SA_Height, 256, SA_Depth, 8, SA_BitMap, (ULONG)film_bm, SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Behind, TRUE, SA_Title, (ULONG)"CorsixTH film", TAG_DONE);
		if (film) film_win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)film, WA_Left, 0, WA_Top, 0, WA_Width, 320, WA_Height, 256, WA_Backdrop, TRUE, WA_Borderless, TRUE, WA_RMBTrap, TRUE, WA_NoCareRefresh, TRUE, WA_IDCMP, IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS, TAG_DONE);
		if (!film_win) { film_shut(); return 0; }
		if (nopointer) SetPointer(film_win, nopointer, 1, 16, 0, 0); newpal = whole = 1;
	}
	if (newpal) { static ULONG t[1 + 768 + 1]; t[0] = 256UL << 16; for (i = 0; i < 768; i++) t[1 + i] = pal[i / 3][i % 3] * 0x01010101UL; t[769] = 0; LoadRGB32(&film->ViewPort, t); }
	for (i = 0; i < 8; i++) chip[i] = film_bm->Planes[i] + 8 * film_bm->BytesPerRow;
	for (i = 0; i < h; i++) {
		int a = x0[i >> 2], b = x1[i >> 2], y = (i * 240 + h - 1) / h, z = ((i + 1) * 240 + h - 1) / h; if (whole) a = 0, b = 320;
		if (a < b) amiga_c2p8_line(px + i * 320, film_shadow + i * 320, chip, film_bm->BytesPerRow, a, b, y, z - y, whole);
	}
	if (!film_front) { film_front = 1; ScreenToFront(film); ActivateWindow(film_win); }
	return 1;
}
void plat_mouse(int *x, int *y) { *x = mx; *y = my; }
int plat_mods(void) { return mods; }
int plat_event(struct plat_event *e)
{
	struct IntuiMessage *m;
	int small = 0; if (!win) return 0;
	while ((m = (struct IntuiMessage *)GetMsg(win->UserPort)) || (film_win && (small = 1) && (m = (struct IntuiMessage *)GetMsg(film_win->UserPort)))) {
		ULONG c = m->Class; UWORD code = m->Code, q = m->Qualifier; int x = m->MouseX - ox, y = m->MouseY - oy; struct InputEvent ie; memset(&ie, 0, sizeof ie);
		if (c == IDCMP_RAWKEY) { ie.ie_Class = IECLASS_RAWKEY; ie.ie_Code = code & 127; ie.ie_Qualifier = q & ~(IEQUALIFIER_CONTROL | IEQUALIFIER_LALT | IEQUALIFIER_RALT); ie.ie_EventAddress = *(APTR *)m->IAddress; }
		ReplyMsg((struct Message *)m);
		if (small) { x = mx; y = my; } /* a film: where the mouse is does not matter */
		if (y < 0) y = 0; if (y >= H) y = H - 1; if (x < 0) x = 0; if (x >= W) x = W - 1;
		mods = (q & 3 ? 1 : 0) | (q & 8 ? 2 : 0) | (q & 0x30 ? 4 : 0) | (q & 0xc0 ? 8 : 0);
		e->x = mx = x; e->y = my = y; e->text[0] = 0; e->key = 0; e->repeat = 0;
		if (c == IDCMP_MOUSEMOVE) { e->type = PLAT_MOVE; return 1; }
		if (c == IDCMP_MOUSEBUTTONS) { e->type = code & IECODE_UP_PREFIX ? PLAT_UP : PLAT_DOWN; code &= 127; e->key = code == SELECTDOWN ? 1 : code == MENUDOWN ? 3 : 2; return 1; }
		if (c == IDCMP_RAWKEY) { e->type = code & 128 ? PLAT_KEYUP : PLAT_KEY; e->key = (code & 127) + 1; e->repeat = !!(q & IEQUALIFIER_REPEAT); if (KeymapBase) { char b[8]; int n = MapRawKey(&ie, (STRPTR)b, 8, NULL); if (n == 1) { e->text[0] = b[0]; e->text[1] = 0; } } return 1; }
	}
	return 0;
}
void plat_wait(void) { WaitTOF(); }
