/* Plays a game without a player, on the PC, inside an emulator with no network.
 *
 * Only when the SD card holds wiimagine/essai.txt and the game was not started by Wiimagine:
 *     bot 3            random hands, seed 3
 *     frames 3600      how long
 *     real             60 pictures a second, for what waits on the network; otherwise as fast as it goes
 *     shot 600 a       a picture after 600 frames, as a.px
 *     at 60 0 aim 400 200 | at 60 0 press A 5 | at 90 0 home | at 90 0 off      a script instead of the bot
 * Everything learnt goes to wiimagine/rapport.txt. After a crash the program is started again by the
 * loader, finds the notes left in memory and writes the report from there. */
#include <fat.h>
#include <malloc.h>
#include <unistd.h>
#include "core.h"

bool bench_on;
bool bench_home;
static struct { int at, pad; unsigned hold; int frames; float x, y; bool aim, home, on; } step[256];
static bool real;
static int steps, bot, last = 3600, frame, shots;
static struct { int at; char name[32]; } shot[32];
static FILE *report;
static u64 slow, total_draw, began;
static u32 heap_before;
static int drawn; /* minus the pictures skipped */

#define DIR "sd:/wiimagine/"

/* The app stops its own threads here. */
__attribute__((weak)) void bench_closing(void) { audio_stop(); }

static void quit(void)
{
	if (report)
		fclose(report);
	bench_closing();
	fatUnmount("sd");
	SYS_ResetSystem(SYS_POWEROFF, 0, 0);
	while (1)
		;
}

static unsigned named(const char *s)
{
	static const struct { const char *n; unsigned b; } N[] = { { "A", WM_A }, { "B", WM_B }, { "1", WM_1 }, { "2", WM_2 }, { "+", WM_PLUS }, { "-", WM_MINUS },
		{ "up", WM_UP }, { "down", WM_DOWN }, { "left", WM_LEFT }, { "right", WM_RIGHT }, { "C", WM_C }, { "Z", WM_Z } };
	for (unsigned i = 0; i < sizeof N / sizeof *N; i++)
		if (!strcmp(N[i].n, s))
			return N[i].b;
	return 0;
}

static bool script(const char *path)
{
	FILE *f = fopen(path, "r");
	char l[128], what[16], arg[32];
	if (!f)
		return false;
	while (fgets(l, sizeof l, f)) {
		int at, pad, n;
		float x, y;
		if (!strncmp(l, "real", 4))
			real = true;
		else if (sscanf(l, "bot %d", &n) == 1)
			bot = n;
		else if (sscanf(l, "frames %d", &n) == 1)
			last = n;
		else if (sscanf(l, "shot %d %31s", &n, arg) == 2 && shots < 32) {
			shot[shots].at = n;
			strcpy(shot[shots++].name, arg);
		} else if (sscanf(l, "at %d %d %15s", &at, &pad, what) == 3 && steps < 256) {
			step[steps].at = at;
			step[steps].pad = pad & 3;
			if (!strcmp(what, "aim") && sscanf(l, "at %*d %*d aim %f %f", &x, &y) == 2) {
				step[steps].aim = true;
				step[steps].x = x;
				step[steps].y = y;
			} else if (!strcmp(what, "press") && sscanf(l, "at %*d %*d press %31s %d", arg, &n) == 2) {
				step[steps].hold = named(arg);
				step[steps].frames = n;
			} else if (!strcmp(what, "home"))
				step[steps].home = true;
			steps++;
		}
	}
	fclose(f);
	return true;
}

static void *whole(const char *path, u32 *size)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	*size = ftell(f);
	rewind(f);
	void *d = memalign(32, (*size + 63) & ~31);
	if (d && fread(d, 1, *size, f) != *size) {
		free(d);
		d = NULL;
	}
	fclose(f);
	return d;
}

/* Reads the script. The game kit uses essai.txt; the app has a second one for when a game sends it back. */
bool bench_open(const char *name)
{
	char path[64];
	snprintf(path, sizeof path, DIR "%s", name);
	if (!script(path))
		return false;
	report = fopen(DIR "rapport.txt", "w");
	bench_on = true;
	video_fast = !real;
	began = gettime();
	heap_before = mallinfo().uordblks;
	return true;
}

/* The first start puts a copy of the program where Wiimagine would be, then starts it "for real":
 * a crash, a frozen loop or HOME brings a fresh copy back, which writes the report. */
void bench_start(void)
{
	bool trial = HOME->magic == HOME_MAGIC && !strcmp(HOME->game, "essai");
	if ((home_present() && !trial) || !fatInitDefault())
		return;
	if (trial && HOME->end != END_NONE) {
		report = fopen(DIR "rapport.txt", "w");
		if (report) {
			fprintf(report, "end %s\nplayed_ms %u\n", HOME->end == END_HOME ? "home" : HOME->end == END_CRASH ? "crash" : "frozen", (unsigned)HOME->played_ms);
			if (HOME->end != END_HOME) {
				fprintf(report, "exception %u\npc %08x\nlr %08x\ndar %08x\ntrace", (unsigned)HOME->exception, (unsigned)HOME->pc, (unsigned)HOME->lr, (unsigned)HOME->dar);
				for (int i = 0; i < 16 && HOME->trace[i]; i++)
					fprintf(report, " %08x", (unsigned)HOME->trace[i]);
				fprintf(report, "\n");
			}
			for (u32 i = HOME->log_count > 32 ? HOME->log_count - 32 : 0; i < HOME->log_count; i++)
				fprintf(report, "event %u %s\n", (unsigned)HOME->log[i % 32].ms, HOME->log[i % 32].text);
		}
		HOME->magic = 0;
		home_flush();
		quit();
	}
	if (trial) {
		bench_open("essai.txt");
		return;
	}
	u32 size;
	void *self = access(DIR "essai.txt", F_OK) ? NULL : whole(DIR "essai.dol", &size);
	if (!self)
		return;
	memset(HOME, 0, sizeof(Home));
	HOME->scale = 100;
	strcpy(HOME->game, "essai");
	fatUnmount("sd");
	home_launch(self, size, self, size); /* returns only if that file is not a program */
	free(self);
}

static int busy[4];
static unsigned held_by_bot[4];

static unsigned rnd(void)
{
	static unsigned s;
	if (!s)
		s = 2654435761u * (bot + 1);
	s ^= s << 13;
	s ^= s >> 17;
	s ^= s << 5;
	return s;
}

void bench_pads(wm_pad_t *pads)
{
	static float tx[4], ty[4];
	static bool aims[4];
	static unsigned before[4]; /* pad_update() forgets the buttons of a Wiimote that is not there */
	bench_home = false;
	for (int i = 0; i < 4; i++) {
		wm_pad_t *p = pads + i;
		unsigned was = before[i];
		p->held = 0;
		p->shake = false;
		if (bot) {
			p->on = i < 2;
			if (!p->on)
				continue;
			p->aim = true;
			if (busy[i]-- <= 0) {
				/* Hold something for a while: a direction more often than not, and a button. */
				static const unsigned D[] = { WM_LEFT, WM_RIGHT, WM_RIGHT, WM_UP, WM_DOWN, WM_RIGHT, WM_LEFT, 0 }, B[] = { WM_A, WM_2, WM_1, WM_B, WM_A, WM_2, 0, WM_Z };
				held_by_bot[i] = D[rnd() % 8] | B[rnd() % 8];
				if (frame % 900 < 40)
					held_by_bot[i] = WM_A | WM_2;
				busy[i] = 6 + rnd() % 50;
				tx[i] = rnd() % WM_W;
				ty[i] = rnd() % WM_H;
				p->shake = rnd() % 6 == 0;
			}
			/* A held button is let go now and then: many games wait for a new press. */
			p->held = frame % 16 < 11 ? held_by_bot[i] : held_by_bot[i] & (WM_LEFT | WM_RIGHT | WM_UP | WM_DOWN);
			p->x = wm_lerp(p->x, tx[i], .1f);
			p->y = wm_lerp(p->y, ty[i], .1f);
			p->roll = wm_lerp(p->roll, (tx[i] / WM_W - .5f) * 120, .08f);
			p->pitch = wm_lerp(p->pitch, (.5f - ty[i] / WM_H) * 80, .08f);
		} else {
			for (int s = 0; s < steps; s++) {
				if (step[s].pad != i || step[s].at > frame)
					continue;
				p->on = true;
				if (step[s].aim && step[s].at == frame) {
					aims[i] = true;
					p->x = step[s].x;
					p->y = step[s].y;
				}
				if (frame < step[s].at + step[s].frames)
					p->held |= step[s].hold;
				if (step[s].home && step[s].at == frame)
					bench_home = true;
			}
			p->aim = aims[i]; /* there is no Wiimote to keep it */
		}
		before[i] = p->held;
		p->pressed = p->held & ~was;
		p->released = was & ~p->held;
		p->dx = ((p->held & WM_RIGHT) != 0) - ((p->held & WM_LEFT) != 0);
		p->dy = ((p->held & WM_DOWN) != 0) - ((p->held & WM_UP) != 0);
	}
}

void bench_event(const char *what) { SYS_Report("[event %d] %s\n", frame, what); }

static u64 mark;

/** The picture is what takes long without a real console: only one in four is drawn, and those to keep. */
bool bench_skip(void)
{
	if (!bench_on || real || frame % 4 == 0 || frame + 1 >= last)
		return false;
	for (int i = 0; i < shots; i++)
		if (shot[i].at == frame)
			return false;
	frame++;
	drawn--;
	mark = gettime();
	return true;
}

void bench_frame(void)
{
	if (!bench_on)
		return;
	u64 now = gettime();
	if (mark && frame > 30) {
		u64 t = now - mark;
		total_draw += t;
		if (t > slow)
			slow = t;
	}
	for (int i = 0; i < shots; i++)
		if (shot[i].at == frame) {
			char path[64];
			snprintf(path, sizeof path, DIR "%s.px", shot[i].name);
			video_shot(path);
		}
	if (++frame >= last) {
		if (report) {
			fprintf(report, "frames %d\nmean_us %u\nworst_us %u\nseconds %u\nmemory %d\n", frame, (unsigned)ticks_to_microsecs(total_draw / (frame + drawn > 9 ? frame + drawn - 8 : 1)),
				(unsigned)ticks_to_microsecs(slow), (unsigned)ticks_to_secs(gettime() - began), (int)mallinfo().uordblks - (int)heap_before);
			fprintf(report, "end ok\n");
		}
		HOME->magic = 0;
		home_flush();
		quit();
	}
	mark = gettime();
}
