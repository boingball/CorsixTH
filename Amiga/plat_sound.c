/* Plays the mixed sound effects on all four of Paula's channels, from a process of its own, so that it goes on
   while the game draws or reads a file. Two channels hold the upper eight bits, two the next six at volume 1. */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <devices/audio.h>
#include <graphics/gfxbase.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/graphics.h>
#include "plat.h"
#define N PLAT_SOUND_LEN
static plat_mix mixer; static struct Task *parent; static struct Process *proc; static BYTE sig = -1; static volatile int works;
static void begin(struct IORequest *r) /* not SendIO: it clears ADIOF_PERVOL */
{
	register struct IORequest *a1 __asm("a1") = r; register struct Device *a6 __asm("a6") = r->io_Device;
	__asm volatile ("jsr %1@(-30:W)" : "+r"(a1) : "a"(a6) : "d0", "d1", "a0", "cc", "memory");
}
static struct IOAudio io[2][4]; static int lost;
static void play(signed char *chip, int b) { int c; signed char *p = chip + b * 2 * N; mixer(p, p + N, N); for (c = 0; c < 4; c++) begin((struct IORequest *)&io[b][c]); }
static void sound_process(void)
{
	static UBYTE want[] = { 15 }; struct MsgPort *port = CreateMsgPort(); struct IOAudio *a = port ? (struct IOAudio *)CreateIORequest(port, sizeof *a) : NULL;
	signed char *chip = NULL; int open = 0, b, c, left[2] = { 4, 4 }; struct IOAudio *r;
	if (a) {
		a->ioa_Request.io_Message.mn_Node.ln_Pri = 50; a->ioa_Request.io_Command = ADCMD_ALLOCATE; a->ioa_Request.io_Flags = ADIOF_NOWAIT; a->ioa_AllocKey = 0; a->ioa_Data = want; a->ioa_Length = 1;
		open = !OpenDevice((STRPTR)AUDIONAME, 0, (struct IORequest *)a, 0);
		if (open) chip = AllocVec(4 * N, MEMF_CHIP | MEMF_CLEAR);
	}
	works = chip ? 1 : -1; Signal(parent, 1UL << sig);
	if (chip) {
		const struct Unit *all = a->ioa_Request.io_Unit; lost = 0;
		for (b = 0; b < 2; b++) for (c = 0; c < 4; c++) {
			r = &io[b][c]; *r = *a; r->ioa_Request.io_Command = CMD_WRITE; r->ioa_Request.io_Flags = ADIOF_PERVOL; r->ioa_Request.io_Unit = (struct Unit *)(1UL << c);
			r->ioa_Data = (UBYTE *)chip + b * 2 * N + (c >= 2 ? N : 0); r->ioa_Length = N; r->ioa_Cycles = 1; r->ioa_Volume = c >= 2 ? 1 : 64; /* 0 and 3 are left, 1 and 2 right */
			r->ioa_Period = (GfxBase->DisplayFlags & REALLY_PAL ? 3546895 : 3579545) / 22050;
		}
		a->ioa_Request.io_Command = CMD_STOP; a->ioa_Request.io_Flags = 0; DoIO((struct IORequest *)a);
		play(chip, 0); play(chip, 1);
		a->ioa_Request.io_Unit = (struct Unit *)all; a->ioa_Request.io_Command = CMD_START; DoIO((struct IORequest *)a);
		for (;;) {
			ULONG got = Wait(1UL << port->mp_SigBit | SIGBREAKF_CTRL_C);
			while ((r = (struct IOAudio *)GetMsg(port))) {
				b = r >= io[1]; if (r->ioa_Request.io_Error) lost = 1; /* another program took the channels: stay silent */
				if (--left[b] == 0 && !lost && !(got & SIGBREAKF_CTRL_C)) { left[b] = 4; play(chip, b); }
			}
			if (got & SIGBREAKF_CTRL_C) break;
		}
		for (b = 0; b < 2; b++) for (c = 0; c < 4; c++) if (!CheckIO((struct IORequest *)&io[b][c])) { AbortIO((struct IORequest *)&io[b][c]); WaitIO((struct IORequest *)&io[b][c]); }
		while (GetMsg(port)) ;
		FreeVec(chip);
	}
	if (open) CloseDevice((struct IORequest *)a); if (a) DeleteIORequest((struct IORequest *)a); if (port) DeleteMsgPort(port);
	Forbid(); proc = NULL; Signal(parent, 1UL << sig); /* the end of the process breaks the Forbid() */
}
int plat_sound_open(plat_mix f)
{
	if (proc) return 1; mixer = f; parent = FindTask(NULL); works = 0;
	if (sig < 0 && (sig = AllocSignal(-1)) < 0) return 0;
	SetSignal(0, 1UL << sig); Forbid(); proc = CreateNewProcTags(NP_Entry, (ULONG)sound_process, NP_Name, (ULONG)"CorsixTH sound", NP_Priority, 5, NP_StackSize, 8192, TAG_DONE); Permit();
	if (!proc) return 0;
	while (!works) Wait(1UL << sig);
	if (works < 0) { while (proc) Wait(1UL << sig); return 0; }
	return 1;
}
void plat_sound_close(void)
{
	if (sig < 0) return; Forbid(); if (proc) Signal(&proc->pr_Task, SIGBREAKF_CTRL_C); Permit();
	while (proc) Wait(1UL << sig); FreeSignal(sig); sig = -1;
}
void plat_sound_lock(void) { Forbid(); }
void plat_sound_unlock(void) { Permit(); }
