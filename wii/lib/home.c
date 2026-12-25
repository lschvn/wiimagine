/* The way back to Wiimagine.
 *
 * Wiimagine leaves a copy of itself in memory before it starts a game (HOME_DOL), and a small loader
 * where the Homebrew Channel keeps its own (0x80001800). HOME, exit(), a crash and a frozen game all
 * end there: no SD card, no reset, a second later the player is back. */
#include <gccore.h>
#include <ogc/machine/processor.h>
#include <tuxedo/ppc/exception.h>
#include <tuxedo/thread.h>
#include <wiiuse/wpad.h>
#include "core.h"

#define STUB ((u8 *)0x80001800)
/* Past its signature: Dolphin puts its own exit at the very first word. */
#define JUMP() ((void (*)(void))(STUB + 0x14))()
extern const u8 stub_bin[], stub_bin_end[];

/* malloc() stops below the memory kept for Wiimagine. The app has its own, lower limit. */
__attribute__((weak)) void *__myArena2Hi = (void *)HOME_BASE;

static bool present, guarded;
static volatile u32 seen_frames;
static u32 still;
static syswd_t alarm_id;

static bool our_stub(void) { return !memcmp(STUB + 0x14, stub_bin + 0x14, stub_bin_end - stub_bin - 0x14); }

bool home_present(void)
{
	return present || (present = HOME->magic == HOME_MAGIC && HOME->end == END_NONE && our_stub());
}

void home_flush(void) { DCFlushRange(HOME, sizeof(Home)); }

static void install(const void *dol, const void *after)
{
	u32 size = stub_bin_end - stub_bin;
	memcpy(STUB, stub_bin, size);
	*(const void **)(STUB + 12) = dol;
	*(const void **)(STUB + 16) = after;
	DCFlushRange(STUB, 0x1800);
	ICInvalidateRange(STUB, 0x1800);
}

void home_restore_stub(void)
{
	if (!HOME->stub_kept)
		return;
	memcpy(STUB, HOME->stub, 0x1800);
	DCFlushRange(STUB, 0x1800);
	ICInvalidateRange(STUB, 0x1800);
	HOME->stub_kept = 0;
}

bool dol_ok(const void *dol, u32 size)
{
	const u32 *h = dol;
	bool entry = false;
	if (size < 0x100)
		return false;
	for (int i = 0; i < 18; i++) {
		u32 off = h[i], to = h[18 + i], n = h[36 + i];
		if (!n)
			continue;
		if (off < 0x100 || off > size || n > size - off || to < 0x80003000 || to >= 0x81700000 || n > 0x81700000 - to)
			return false;
		if (i < 7 && h[56] >= to && h[56] < to + n)
			entry = true;
	}
	return entry;
}

bool home_launch(void *dol, u32 size, const void *self, u32 self_size)
{
	if (!dol_ok(dol, size) || !dol_ok(self, self_size) || self_size > HOME_DOL_MAX)
		return false;
	if (!our_stub()) {
		memcpy(HOME->stub, STUB, 0x1800);
		HOME->stub_kept = 1;
	}
	if (self != (void *)HOME_DOL)
		memmove((void *)HOME_DOL, self, self_size);
	HOME->home_size = self_size;
	HOME->magic = HOME_MAGIC;
	HOME->end = END_NONE;
	HOME->played_ms = HOME->log_count = 0;
	DCFlushRange((void *)HOME_DOL, (self_size + 31) & ~31);
	DCFlushRange(dol, (size + 31) & ~31);
	home_flush();
	install(dol, (void *)HOME_DOL);
	SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
	u32 level;
	_CPU_ISR_Disable(level);
	(void)level;
	JUMP();
	return false;
}

static void close_book(u32 end)
{
	HOME->end = end;
	HOME->played_ms = (u32)(wm_time() * 1000);
	home_flush();
}

void home_leave(u32 end)
{
	audio_stop();
	if (guarded)
		SYS_RemoveAlarm(alarm_id);
	bool to_wiimagine = present && our_stub();
	if (present)
		close_book(end);
	pad_stop();
	VIDEO_SetBlack(true);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	if (to_wiimagine) {
		SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
		u32 level;
		_CPU_ISR_Disable(level);
		(void)level;
		JUMP();
	}
	exit(0); /* back to the Homebrew Channel */
}

/* A way out that asks nothing of the system: it may be broken. */
static void bail(u32 end)
{
	close_book(end);
	GX_AbortFrame();
	JUMP();
}

static bool in_ram(u32 a) { return a >= 0x80003000 && a < 0x81800000 && !(a & 3); }

static void walk(u32 sp)
{
	int n = 0;
	memset(HOME->trace, 0, sizeof HOME->trace);
	for (int i = 0; i < 16 && (in_ram(sp) || (sp >= 0x90000000 && sp < HOME_BASE && !(sp & 3))); i++) {
		u32 lr = ((u32 *)sp)[1];
		if (in_ram(lr))
			HOME->trace[n++] = lr;
		sp = *(u32 *)sp;
	}
}

static void crashed(unsigned id, PPCContext *c)
{
	HOME->exception = id;
	HOME->pc = c->pc;
	HOME->lr = c->lr;
	HOME->sp = c->gpr[1];
	HOME->dar = id == PPC_EXCPT_DSI ? mfspr(19) : 0;
	walk(c->gpr[1]);
	bail(END_CRASH);
}

static void watch(syswd_t id, void *arg)
{
	if (seen_frames != video_frames) {
		seen_frames = video_frames;
		still = 0;
		return;
	}
	if (++still < 10)
		return;
	PPCContext *c = &KThreadGetSelf()->ctx;
	HOME->exception = 0;
	HOME->pc = c->pc;
	HOME->lr = c->lr;
	HOME->sp = c->gpr[1];
	walk(c->gpr[1]);
	bail(END_FROZEN);
}

void home_guard(void)
{
	if (!home_present())
		return;
	guarded = true;
	PPCExcptCurPanicFn = crashed;
	struct timespec s = { 1, 0 };
	SYS_CreateAlarm(&alarm_id);
	SYS_SetPeriodicAlarm(alarm_id, &s, &s, watch, NULL);
}

/* ------------------------------------------------------------- what a game leaves behind */

void wm_event(const char *what)
{
	if (!what)
		return;
	if (bench_on)
		bench_event(what);
	if (!present)
		return;
	u32 i = HOME->log_count % 32;
	HOME->log[i].ms = wm_time() * 1000;
	snprintf(HOME->log[i].text, sizeof HOME->log[i].text, "%s", what);
	HOME->log_count++;
}

static s32 alone[16];
int wm_saved(int s) { return s < 0 || s > 15 ? 0 : present ? HOME->saved[s] : alone[s]; }

void wm_save(int s, int v)
{
	if (s >= 0 && s < 16)
		*(present ? &HOME->saved[s] : &alone[s]) = v;
}
