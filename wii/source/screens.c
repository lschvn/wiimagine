/* Every screen: what it shows, and where each button leads. */
#include <malloc.h>
#include <fat.h>
#include <time.h>
#include <unistd.h>
#include "app.h"

const Screen TITLE, HOME_SCREEN, CRASHED;
static const Screen GENRE, MOOD, IDEA, PHONE, SUMMARY, GROWING, READY, DISCS, CHANGES, DISC_SUMMARY, LIBRARY, CARD, PAIRING, OPTIONS, SIZE;
Game *chosen;

/* ---- what is being asked for */
enum { NEW, FROM_DISC, IMPROVE };
#define IDEA_MAX 240
static struct {
	int kind, genre, mood, players, level;
	char idea[IDEA_MAX * 3 + 8];
	int disc, speed, gravity;
	bool tracks, colours, music;
} draft = { .players = 1, .level = 1 };
static const char *const LEVELS[5] = { "Very easy", "Easy", "Balanced", "Tricky", "Hard" };
static const char *const SPEEDS[5] = { "Snail", "Slower", "", "Faster", "Rocket" };
static const char *const WEIGHTS[5] = { "Moon", "Lighter", "", "Heavier", "Jupiter" };

/* ---- the news from the PC */
static struct { char state[12], job[24], game[28], name[52], say[220], why[220]; int step, version, picture; } job;
static Tex *preview;
static int preview_seen;
static bool ready_waiting;      /* the new game is on the SD card, not shown yet */
static bool sent;               /* an idea left, the PC has not confirmed yet */
static const Screen *after_pairing;

/* ---- games on the PC, and their thumbnails */
#define MAX_DISCS 64
static struct { char id[8], name[64]; int picture; bool sure; } discs[MAX_DISCS];
static int disc_count = -1, disc_page;

static bool linked(void) { return link_state == LINK_OK; }

static void need_pc(const Screen *then)
{
	if (settings.token[0])
		go(then);
	else {
		after_pairing = then;
		go(&PAIRING);
	}
}

static void icon(int piece, const RectF *z) { common_fit(piece, z->x, z->y, z->w, z->h, WM_WHITE); }

/* ---- chips in a row: an icon and a word */
static float chip(float x, float y, int ic, const char *s)
{
	float w = width_of(F18_700, s) + 66;
	common_stretch(P_COMMON_CHIP, 0, x, y, w);
	common_fit(ic, x + 10, y + 4, 34, 34, WM_WHITE);
	write_at(F18_700, x + 50, y + 10, 0, 0x3B4A52FF, s);
	return x + w + 12;
}

static void game_chips(const Game *g, const RectF *z)
{
	char s[24];
	float x = z->x;
	if (g->disc)
		x = chip(x, z->y, P_COMMON_I_TRACKS, "Changed Wii game");
	else {
		x = chip(x, z->y, P_COMMON_I_PLATFORMER + g->genre, GENRE_NAMES[g->genre]);
		x = chip(x, z->y, P_COMMON_I_CUTE + g->mood, MOOD_NAMES[g->mood]);
	}
	snprintf(s, sizeof s, "%d player%s", g->players, g->players > 1 ? "s" : "");
	if (!g->disc)
		chip(x, z->y, P_COMMON_I_PLAYERS, s);
}

/* ============================================================= playing */

extern char app_path[];

static void cannot_play(bool yes) { }

void play(Game *g, int v)
{
	char path[96];
	u32 size, self_size;
	bool wants_disc = g->disc;
	if (wants_disc)
		strcpy(path, "sd:/apps/riivolution/boot.dol");
	else
		snprintf(path, sizeof path, ROOT "/games/%s/v%d.dol", g->id, g->version[v].n);
	void *dol = read_file(path, &size);
	if (!dol && wants_disc) {
		ask("You need Riivolution", "This game starts with Riivolution and your disc. Install Riivolution in the apps folder of the SD card, then come back here.", NULL, "OK", cannot_play);
		return;
	}
	bool ok = dol && (wants_disc || (size == g->version[v].size && crc32_of(0, dol, size) == g->version[v].crc)) && dol_ok(dol, size);
	void *self = ok ? read_file(app_path, &self_size) : NULL;
	if (!ok || !self || !dol_ok(self, self_size)) {
		free(dol);
		free(self);
		ask(ok ? "Wiimagine is missing" : "This game is damaged", ok ? "The Wiimagine program is no longer in its place on the SD card: apps/wiimagine/boot.dol." : "The game’s file cannot be read any more. The PC will send it again as soon as it is linked.", NULL, "OK", cannot_play);
		if (!ok) {
			unlink(path);
			snprintf(path, sizeof path, ROOT "/games/%s/card.txt", g->id);
			unlink(path); /* no card: the PC sends it all again */
		}
		return;
	}
	g->current = v;
	game_save_state(g);
	strcpy(settings.playing, g->id);
	settings_save();
	for (int i = 0; i < 14; i++) {
		video_begin();
		ui_draw();
		video_fade(i / 13.0f);
		video_end();
	}
	shut_down();
	fatUnmount("sd");
	memset(HOME, 0, offsetof(Home, stub_kept));
	memcpy(HOME->saved, g->saved, sizeof HOME->saved);
	HOME->scale = settings.scale;
	HOME->rumble = settings.rumble;
	snprintf(HOME->game, sizeof HOME->game, "%s", g->id);
	VIDEO_SetBlack(true);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	home_launch(dol, size, self, self_size);
	exit(0);
}

/* ============================================================= title and home */

static void title_go(int p, int k) { go(&HOME_SCREEN); }
static void title_update(void)
{
	for (int i = 0; i < 4; i++)
		if (wm_pad(i)->pressed & WM_A) {
			wm_sound(WM_SINE, 720, 980, 90, .3f);
			go(&HOME_SCREEN);
		}
}
static void nothing(void) { }
static void title_draw(void) { seeds_drift(5, false); }
const Screen TITLE = { S_TITLE, nothing, title_update, title_draw, title_go, NULL };

static bool growing(void) { return sent || !strcmp(job.state, "growing") || (!strcmp(job.state, "ready") && !ready_waiting); }

static void show_ready(void);

static void home_enter(void) { net_fast(false); }

static void home_update(void)
{
	if (ready_waiting)
		show_ready();
}

static void home_click(int p, int k)
{
	switch (p) {
	case P_MENU_BLANK:
		if (growing()) {
			go(&GROWING);
			return;
		}
		draft.kind = NEW;
		draft.idea[0] = 0;
		need_pc(&GENRE);
		break;
	case P_MENU_DISC:
		if (growing()) {
			go(&GROWING);
			return;
		}
		draft.kind = FROM_DISC;
		draft.idea[0] = 0;
		need_pc(&DISCS);
		break;
	case P_MENU_LIBRARY: go(&LIBRARY); break;
	case P_MENU_OPTIONS: go(&OPTIONS); break;
	case P_MENU_NOW:
		if (growing() || !strcmp(job.state, "failed"))
			go(&GROWING);
		else if (game_count) {
			chosen = game_find(settings.playing);
			if (!chosen)
				chosen = games;
			play(chosen, chosen->current);
		} else
			home_click(P_MENU_BLANK, k);
	}
}

static const char *link_text(void)
{
	switch (link_state) {
	case LINK_OK: return "PC linked";
	case LINK_NONE: return "Offline";
	case LINK_ALONE: return "No PC";
	case LINK_PAIRING: return "No PC";
	default: return "PC off";
	}
}

static void home_draw(void)
{
	time_t t = time(NULL);
	struct tm *l = localtime(&t);
	TEXT(MENU, LINK, "%s", link_text());
	TEXT(MENU, CLOCK, "%d:%02d", l->tm_hour, l->tm_min);
	if (game_count)
		TEXT(MENU, COUNT, "%d game%s", game_count, game_count > 1 ? "s" : "");
	else
		TEXT(MENU, COUNT, "No games");
	for (int i = 0; i < 4 && i < game_count; i++) {
		const RectF *z = &ZONES_MENU[Z_MENU_THUMB0 + i];
		cover_draw(games + i, z->x, z->y, z->w, z->h, 0, false);
	}
	if (growing()) {
		const RectF *z = ZONE(MENU, NOW_POINTS);
		float x = z->x + (z->w - (4 * 14 + 32 + 4 * 5)) / 2;
		int n = job.step < 1 || sent ? 1 : job.step;
		TEXT(MENU, NOW_NAME, "%s", job.name[0] && !sent ? job.name : "Your idea");
		TEXT(MENU, NOW_SAY, "Growing, %d/5", n);
		for (int i = 1; i <= 5; i++) {
			common_draw(i < n ? P_COMMON_POINT_DONE : i == n ? P_COMMON_POINT_NOW : P_COMMON_POINT_NEXT, 0, x, z->y);
			x += (i == n ? 32 : 14) + 5;
		}
	} else if (!strcmp(job.state, "failed")) {
		TEXT(MENU, NOW_NAME, "%s", job.name[0] ? job.name : "Your idea");
		TEXT(MENU, NOW_SAY, "Did not grow");
	} else if (game_count) {
		const Game *g = game_find(settings.playing);
		TEXT(MENU, NOW_NAME, "%s", (g ? g : games)->name);
		TEXT(MENU, NOW_SAY, g ? "Play again" : "Play");
	} else {
		TEXT(MENU, NOW_NAME, "Nothing growing");
		TEXT(MENU, NOW_SAY, "Blow an idea");
	}
}
const Screen HOME_SCREEN = { S_MENU, home_enter, home_update, home_draw, home_click, NULL };
static void to_home(void) { go(&HOME_SCREEN); }

/* ============================================================= a new game */

static void genre_click(int p, int k)
{
	if (p == P_GENRE_BACK) {
		to_home();
		return;
	}
	draft.genre = p;
	for (int i = 0; i < 6; i++)
		on[i] = i == p;
	go(&MOOD);
}
static void genre_enter(void) { on[draft.genre] = draft.idea[0] != 0; }
static const Screen GENRE = { S_GENRE, genre_enter, NULL, NULL, genre_click, to_home };

static void mood_marks(void)
{
	for (int i = 0; i < 6; i++)
		on[P_MOOD_CUTE + i] = i == draft.mood;
	for (int i = 0; i < 4; i++)
		on[P_MOOD_J1 + i] = i + 1 == draft.players;
}
static void mood_back(void) { go(&GENRE); }
static void mood_click(int p, int k)
{
	if (p <= P_MOOD_SPACE)
		draft.mood = p - P_MOOD_CUTE;
	else if (p >= P_MOOD_J1 && p <= P_MOOD_J4)
		draft.players = p - P_MOOD_J1 + 1;
	else
		go(p == P_MOOD_BACK ? &GENRE : &IDEA);
	mood_marks();
}
static void mood_update(void) { slider_hit(ZONE(MOOD, DIFFICULTY), &draft.level); }
static void mood_draw(void) { slider(ZONE(MOOD, DIFFICULTY), draft.level / 4.0f, pointing(ZONE(MOOD, DIFFICULTY), NULL)); }
static const Screen MOOD = { S_MOOD, mood_marks, mood_update, mood_draw, mood_click, mood_back };

/* ---- the idea */

static bool idea_enough(void)
{
	int n = 0;
	for (const char *s = draft.idea; *s; s++)
		n += *s != ' ';
	return n >= 3 || draft.kind == FROM_DISC;
}
static void idea_enter(void) { typing_open(draft.idea, IDEA_MAX); }
static void idea_back(void) { go(draft.kind == NEW ? &MOOD : draft.kind == IMPROVE ? &CARD : &CHANGES); }
static void idea_update(void)
{
	typing_update();
	off[P_IDEA_NEXT] = !idea_enough();
}

static void grow(void);

static void idea_click(int p, int k)
{
	if (p == P_IDEA_BACK)
		idea_back();
	else if (p == P_IDEA_PHONE) {
		if (linked())
			go(&PHONE);
		else
			ask("Your PC does not answer", "The phone goes through the PC. Turn it on and open Wiimagine.", NULL, "OK", NULL);
	} else if (draft.kind == IMPROVE)
		grow();
	else
		go(draft.kind == NEW ? &SUMMARY : &CHANGES);
}
static void idea_draw(void)
{
	static const char *const TITLES[] = { "Describe your game", "Add your idea", "What should be better?" };
	static const char *const HINTS[] = { "An otter in a kart on giant waves...", "Snow everywhere, funny horns...", "More waves, a new character..." };
	TEXT(IDEA, TITLE, "%s", TITLES[draft.kind]);
	if (draft.kind == NEW) {
		common_draw(P_COMMON_POINT_PAST, 0, 716, 50);
		common_draw(P_COMMON_POINT_PAST, 0, 736, 50);
		common_draw(P_COMMON_POINT_NOW, 0, 756, 50);
	} else if (draft.kind == IMPROVE && chosen)
		TEXT(IDEA, RIGHT, "%s, version %d", chosen->name, chosen->version[chosen->current].n);
	else if (draft.kind == FROM_DISC && disc_count > 0)
		TEXT(IDEA, RIGHT, "%s", discs[draft.disc].name);
	typing_draw(HINTS[draft.kind]);
}
static const Screen IDEA = { S_IDEA, idea_enter, idea_update, idea_draw, idea_click, idea_back };

/* ---- the phone */

static struct { char address[40], code[8]; u64 row[40][2]; int size; bool failed; } phone;
static int phone_wait;

static void phone_enter(void)
{
	static const char *const WHAT[] = { "new", "disc", "improve" };
	char body[120];
	memset(&phone, 0, sizeof phone);
	snprintf(body, sizeof body, "type=%s\nname=%s\n", WHAT[draft.kind], draft.kind == IMPROVE && chosen ? chosen->name : "");
	net_ask(ASK_PHONE, "POST", "/wii/phone", body);
	phone_wait = 0;
}
static void phone_close(void)
{
	net_ask(ASK_CLOSE_PHONE, "POST", "/wii/phone/close", "");
	go(&IDEA);
}
static void phone_click(int p, int k) { phone_close(); }
static void phone_update(void)
{
	if (++phone_wait % 60 == 0 && phone.code[0])
		net_ask(ASK_PHONE, "GET", "/wii/phone", NULL);
}
static void phone_news(const Reply *r)
{
	char s[24];
	if (here() != &PHONE)
		return;
	if (r->status != 200) {
		phone.failed = true;
		return;
	}
	if (field(r->body, "code", s, sizeof s)) {
		snprintf(phone.code, sizeof phone.code, "%s", s);
		field(r->body, "address", phone.address, sizeof phone.address);
		phone.size = 0;
		/* One line per row of the QR code, in hexadecimal, left to right. */
		for (char *p = r->body; (p = strstr(p, "qr=")) && phone.size < 40; p++) {
			char h[24];
			field(p, "qr", h, sizeof h);
			for (int i = 0; h[i] && i < 12; i++) {
				int v = h[i] <= '9' ? h[i] - '0' : h[i] - 'a' + 10;
				phone.row[phone.size][0] |= (u64)(v & 15) << (60 - i * 4);
			}
			phone.size++;
		}
	}
	char t[IDEA_MAX * 3 + 8];
	if (field(r->body, "text", t, sizeof t) && t[0]) {
		strcpy(draft.idea, t);
		wm_play(WM_SND_COIN);
		go(&IDEA);
	}
}
static void phone_draw(void)
{
	const RectF *z = ZONE(QR, QR);
	if (phone.failed)
		TEXT(QR, ADDRESS, "The PC does not answer");
	else if (!phone.code[0])
		TEXT(QR, ADDRESS, "Waiting for the PC...");
	else {
		TEXT(QR, ADDRESS, "%s", phone.address);
		TEXT(QR, CODE, "%s", phone.code);
	}
	if (!phone.size)
		return;
	/* Whole TV pixels, or a phone cannot read it. */
	int n = phone.size, step = (int)(z->h / (n + 4));
	float sx = UX((int)(PX(step) + .5f)), side = n * step, wide = n * sx, x0 = UX((int)PX(z->x + (z->w - wide) / 2)), y0 = (int)(z->y + (z->h - side) / 2);
	wm_rect(x0 - 3 * sx, y0 - 3 * step, wide + 6 * sx, side + 6 * step, WM_WHITE);
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++) {
			int run = 0;
			while (x + run < n && (phone.row[y][0] >> (63 - x - run) & 1))
				run++;
			if (run)
				wm_rect(x0 + x * sx, y0 + y * step, run * sx, step, WM_BLACK);
			x += run;
		}
}
static const Screen PHONE = { S_QR, phone_enter, phone_update, phone_draw, phone_click, phone_close };

/* ---- blowing */

static int blown;

static void retry(bool yes)
{
	if (yes)
		grow();
}

static void grow(void)
{
	static const char *const WHAT[] = { "new", "disc", "improve" };
	char b[1200];
	if (blown)
		return;
	if (!settings.token[0]) {
		after_pairing = here();
		go(&PAIRING);
		return;
	}
	if (!linked()) {
		ask("Your PC does not answer", "Turn on the PC and open Wiimagine. Your idea waits here.", "Later", "Try again", retry);
		return;
	}
	int n = snprintf(b, sizeof b, "type=%s\nidea=%s\n", WHAT[draft.kind], draft.idea);
	if (draft.kind == NEW)
		n += snprintf(b + n, sizeof b - n, "genre=%s\nmood=%s\nplayers=%d\ndifficulty=%d\n", GENRES[draft.genre], MOODS[draft.mood], draft.players, draft.level);
	else if (draft.kind == IMPROVE)
		n += snprintf(b + n, sizeof b - n, "game=%s\nversion=%d\n", chosen->id, chosen->version[chosen->current].n);
	else
		n += snprintf(b + n, sizeof b - n, "disc=%s\nspeed=%d\ngravity=%d\ntracks=%d\ncolours=%d\nmusic=%d\n", discs[draft.disc].id, draft.speed - 2, draft.gravity - 2, draft.tracks, draft.colours, draft.music);
	net_ask(ASK_CREATE, "POST", "/wii/create", b);
	sent = true;
	seeds_blow(660, 190, 44);
	for (int i = 0; i < 4; i++)
		wm_rumble(i, 260);
	blown = 1;
}

/* The seeds fly for a moment before the night comes. */
static void blowing(void)
{
	if (blown && ++blown == 70)
		go(&GROWING);
}

static void shaken(void)
{
	for (int i = 0; i < 4; i++)
		if (wm_pad(i)->shake)
			grow();
}

static void summary_enter(void) { blown = 0; }
static void summary_back(void) { go(&IDEA); }
static void summary_click(int p, int k)
{
	if (p == P_SUMMARY_BLOW)
		grow();
	else if (!blown)
		go(&IDEA);
}
static void summary_update(void) { shaken(); }
static void summary_draw(void)
{
	TEXT(SUMMARY, TEXT, "%s", draft.idea);
	icon(P_COMMON_I_PLATFORMER + draft.genre, ZONE(SUMMARY, ICON0));
	icon(P_COMMON_I_CUTE + draft.mood, ZONE(SUMMARY, ICON1));
	icon(P_COMMON_I_PLAYERS, ZONE(SUMMARY, ICON2));
	icon(P_COMMON_I_DIFFICULTY, ZONE(SUMMARY, ICON3));
	TEXT(SUMMARY, CHIP0, "%s", GENRE_NAMES[draft.genre]);
	TEXT(SUMMARY, CHIP1, "%s", MOOD_NAMES[draft.mood]);
	TEXT(SUMMARY, CHIP2, "%d player%s", draft.players, draft.players > 1 ? "s" : "");
	TEXT(SUMMARY, CHIP3, "%s", LEVELS[draft.level]);
	seeds_drift(0, false);
}
static const Screen SUMMARY = { S_SUMMARY, summary_enter, summary_update, summary_draw, summary_click, summary_back };

/* ============================================================= growing, ready */

static void seen_job(void)
{
	char b[48];
	snprintf(b, sizeof b, "job=%s\n", job.job);
	net_ask(ASK_CLOSE_PHONE, "POST", "/wii/seen", b);
	job.state[0] = 0;
}

static void failed(bool again)
{
	char b[48];
	if (again) {
		snprintf(b, sizeof b, "job=%s\n", job.job);
		net_ask(ASK_CREATE, "POST", "/wii/redo", b);
		job.state[0] = 0;
		sent = true;
	} else {
		seen_job();
		to_home();
	}
}

static void growing_enter(void)
{
	net_fast(true);
	blown = 0;
	preview_seen = -1;
}

static void growing_update(void)
{
	if (ready_waiting)
		show_ready();
	else if (!strcmp(job.state, "failed") && !sent) {
		char t[80];
		snprintf(t, sizeof t, "%s did not grow", job.name[0] ? job.name : "Your idea");
		ask(t, job.why[0] ? job.why : "The PC did not manage it this time.", "Drop it", "Try again", failed);
	} else if (!sent && !job.state[0] && linked())
		to_home();
	if (job.picture != preview_seen && job.picture > 0) {
		preview_seen = job.picture;
		net_ask(ASK_PICTURE, "GET", "/wii/preview", NULL);
	}
}

static void growing_click(int p, int k) { to_home(); }

static void growing_draw(void)
{
	int n = sent || job.step < 1 ? 1 : job.step;
	static const char *const NAMES[] = { "Idea understood", "Code written", "Game built", "Test on the PC", "Sent to the Wii" };
	seeds_drift(4, true);
	if (job.name[0] && !sent)
		TEXT(GROWING, TITLE, "%s is growing...", job.name);
	else
		TEXT(GROWING, TITLE, "Your idea is growing...");
	const RectF *a = &ZONES_GROWING[Z_GROWING_STEP0];
	if (n > 1)
		common_fit(P_COMMON_LINE_GREEN, a[0].x + 20, a[0].y + 18, (n - 1) * 106, 4, WM_WHITE);
	for (int i = 0; i < 5; i++) {
		const RectF *z = a + i;
		char s[2] = { '1' + i, 0 };
		if (i + 1 < n)
			common_draw(P_COMMON_STEP_DONE, 0, z->x, z->y);
		else if (i + 1 == n) {
			float k = 1 + sinf(now * .07f) * .04f;
			common_fit(P_COMMON_STEP_NOW, z->x + 20 - 24 * k, z->y + 20 - 24 * k, 48 * k, 48 * k, WM_WHITE);
			write_at(F20_800, z->x + 20, z->y + 8, 1, 0x0A5F96FF, s);
		} else {
			common_draw(P_COMMON_STEP_NEXT, 0, z->x, z->y);
			write_at(F18_800, z->x + 20, z->y + 9, 1, 0x55666FFF, s);
		}
		text_def(&TEXTS_GROWING[T_GROWING_STEP_NAME0 + i], i + 1 > n ? 0xBCD3E2FF : 0, "%s", NAMES[i]);
	}
	const RectF *z = ZONE(GROWING, PREVIEW);
	if (preview) {
		draw_tex(preview, z->x, z->y, z->w, z->h, WM_WHITE);
		wm_round(z->x + 8, z->y + z->h - 34, 134, 26, 13, WM_RGBA(6, 38, 74, 215));
		write_at(F16_700, z->x + 75, z->y + z->h - 31, 1, WM_WHITE, "Being tested");
	} else {
		/* Nothing to see yet: a seed that turns. */
		wm_gradient(z->x, z->y, z->w, z->h, 0x15588CFF, 0x0B3B66FF);
		wm_push(z->x + z->w / 2, z->y + z->h / 2, now * 1.5f, 1);
		common_fit(P_COMMON_SEED3, -28, -38, 56, 76, WM_WHITE);
		wm_pop();
	}
	if (!linked() && !sent)
		TEXT(GROWING, SAY, "The PC stopped answering. When it is back, the rest shows up here.");
	else
		TEXT(GROWING, SAY, "%s", job.say[0] && !sent ? job.say : "Hermes is reading your idea. You can turn off the Wii, not the PC.");
}
static const Screen GROWING = { S_GROWING, growing_enter, growing_update, growing_draw, growing_click, to_home };

static void show_ready(void)
{
	chosen = game_find(job.game);
	ready_waiting = false;
	seen_job();
	if (!chosen)
		return;
	chosen->current = chosen->versions - 1;
	game_save_state(chosen);
	wm_play(WM_SND_WIN);
	go(&READY);
}

static void ready_enter(void)
{
	net_fast(false);
	seeds_blow(210, 220, 30);
	picture_free(preview);
	preview = NULL;
}
static void ready_click(int p, int k)
{
	if (p == P_READY_PLAY)
		play(chosen, chosen->current);
	else
		to_home();
}
static void ready_draw(void)
{
	const RectF *z = ZONE(READY, COVER);
	seeds_drift(3, false);
	cover_draw(chosen, z->x, z->y, z->w, z->h, sinf(now * .02f) * 9, false);
	TEXT(READY, SAY, "%s is on your Wii.", chosen->name);
	game_chips(chosen, ZONE(READY, CHIPS));
}
static const Screen READY = { S_READY, ready_enter, NULL, ready_draw, ready_click, to_home };

/* ============================================================= starting from a disc game */

static void discs_marks(void)
{
	int left = disc_count - disc_page * 4;
	for (int i = 0; i < 4; i++)
		hidden[P_DISCS_T0 + i] = i >= left;
	hidden[P_DISCS_LEFT] = disc_page == 0;
	hidden[P_DISCS_RIGHT] = left <= 4;
}
static void discs_enter(void)
{
	discs_marks();
	net_ask(ASK_DISCS, "GET", "/wii/discs", NULL);
}
static void discs_news(const Reply *r)
{
	if (r->status != 200) {
		disc_count = disc_count < 0 ? 0 : disc_count;
		return;
	}
	disc_count = 0;
	/* id|picture|sure|name */
	for (char *l = strtok(r->body, "\n"); l && disc_count < MAX_DISCS; l = strtok(NULL, "\n")) {
		int sure = 0;
		if (sscanf(l, "%7[^|]|%d|%d|%63[^\r\n]", discs[disc_count].id, &discs[disc_count].picture, &sure, discs[disc_count].name) == 4) {
			discs[disc_count].sure = sure;
			discs[disc_count++].picture &= 3;
		}
	}
	if (here() == &DISCS)
		discs_marks();
}
static void discs_click(int p, int k)
{
	if (p <= P_DISCS_T3) {
		int i = disc_page * 4 + p;
		if (i != draft.disc || !draft.speed) {
			draft.disc = i;
			draft.speed = draft.gravity = 2;
			draft.tracks = draft.music = false;
			draft.colours = true;
			draft.idea[0] = 0;
		}
		go(&CHANGES);
	} else if (p == P_DISCS_BACK)
		to_home();
	else {
		disc_page += p == P_DISCS_RIGHT ? 1 : -1;
		discs_marks();
	}
}
static void discs_draw(void)
{
	if (disc_count > 0)
		TEXT(DISCS, COUNT, "%d game%s found on your PC", disc_count, disc_count > 1 ? "s" : "");
	else if (disc_count < 0) {
		write_at(F24_700, WM_W / 2, 200, 1, 0x3B4A52FF, linked() ? "The PC is looking for your games..." : "Waiting for the PC...");
	} else {
		write_at(F24_700, WM_W / 2, 176, 1, 0x3B4A52FF, "No Wii game found on your PC.");
		write_at(F18_500, WM_W / 2, 214, 1, 0x3B4A52FF, "Give their folder on the Wiimagine page of the PC.");
	}
	for (int i = 0; i < 4; i++) {
		int n = disc_page * 4 + i;
		if (n >= disc_count)
			break;
		const RectF *z = &ZONES_DISCS[Z_DISCS_DISC0 + i];
		common_fit(P_COMMON_DISC0 + discs[n].picture, z->x, z->y, z->w, z->h, WM_WHITE);
		text_def(&TEXTS_DISCS[T_DISCS_NAME0 + i * 2], 0, "%s", discs[n].name);
		text_def(&TEXTS_DISCS[T_DISCS_VERDICT0 + i * 2], discs[n].sure ? 0x2B7A10FF : 0, discs[n].sure ? "Works well" : "Not guaranteed");
	}
}
static const Screen DISCS = { S_DISCS, discs_enter, NULL, discs_draw, discs_click, to_home };

static void changes_back(void) { go(&DISCS); }

/* Speed, gravity and courses live inside each game's own program: only a known game has them. */
static bool sure(void) { return disc_count > 0 && discs[draft.disc].sure; }
static void only_known(void)
{
	ask("Not for this game", "Speed, gravity and tracks can only be set for the games marked “Works well”.", NULL, "OK", NULL);
}
static void changes_click(int p, int k)
{
	switch (p) {
	case P_CHANGES_TRACKS:
		if (sure())
			draft.tracks = !draft.tracks;
		else
			only_known();
		break;
	case P_CHANGES_COLOURS: draft.colours = !draft.colours; break;
	case P_CHANGES_MUSIC: draft.music = !draft.music; break;
	case P_CHANGES_WORDS: go(&IDEA); break;
	case P_CHANGES_BACK: changes_back(); break;
	case P_CHANGES_NEXT:
		if (!draft.tracks && !draft.colours && !draft.music && draft.speed == 2 && draft.gravity == 2)
			ask("Nothing changes yet", "Choose at least one thing to change in this game.", NULL, "OK", NULL);
		else
			go(&DISC_SUMMARY);
	}
}
static void changes_update(void)
{
	int s = draft.speed, g = draft.gravity;
	bool touched = slider_hit(ZONE(CHANGES, SPEED), &s) | slider_hit(ZONE(CHANGES, GRAVITY), &g);
	if (touched && !sure()) {
		if (s != draft.speed || g != draft.gravity)
			only_known();
		return;
	}
	draft.speed = s;
	draft.gravity = g;
}
static void changes_draw(void)
{
	common_fit(P_COMMON_DISC0 + discs[draft.disc].picture, ZONE(CHANGES, DISC)->x, ZONE(CHANGES, DISC)->y, 42, 42, WM_WHITE);
	TEXT(CHANGES, NAME, "%s", discs[draft.disc].name);
	slider(ZONE(CHANGES, SPEED), draft.speed / 4.0f, pointing(ZONE(CHANGES, SPEED), NULL));
	slider(ZONE(CHANGES, GRAVITY), draft.gravity / 4.0f, pointing(ZONE(CHANGES, GRAVITY), NULL));
	const char *redo = "Redone by Hermes", *keep = "As they are";
	TEXT(CHANGES, TRACKS_SAY, "%s", draft.tracks ? redo : keep);
	TEXT(CHANGES, COLOURS_SAY, "%s", draft.colours ? redo : keep);
	TEXT(CHANGES, MUSIC_SAY, "%s", draft.music ? redo : "As it is");
	for (int i = 0; i < 3; i++)
		toggle(&ZONES_CHANGES[Z_CHANGES_TRACKS_ON + i], i == 0 ? draft.tracks : i == 1 ? draft.colours : draft.music, focus[0] == P_CHANGES_TRACKS + i);
	TEXT(CHANGES, WORDS, "%s", draft.idea[0] ? draft.idea : "Add an idea in your own words");
}
static void changes_enter(void)
{
	if (draft.speed == 0 && draft.gravity == 0 && !sure())
		draft.speed = draft.gravity = 2;
}
static const Screen CHANGES = { S_CHANGES, changes_enter, changes_update, changes_draw, changes_click, changes_back };

static void disc_summary_back(void) { go(&CHANGES); }
static void disc_summary_click(int p, int k)
{
	if (p == P_DISC_SUMMARY_BLOW)
		grow();
	else if (!blown)
		go(&CHANGES);
}
static void disc_summary_draw(void)
{
	char s[64];
	int n = 0;
	common_fit(P_COMMON_DISC0 + discs[draft.disc].picture, ZONE(DISC_SUMMARY, DISC)->x, ZONE(DISC_SUMMARY, DISC)->y, 70, 70, WM_WHITE);
	TEXT(DISC_SUMMARY, NAME, "%s", discs[draft.disc].name);
#define CHIP(ic, ...) do { if (n < 4) { snprintf(s, sizeof s, __VA_ARGS__); icon(ic, &ZONES_DISC_SUMMARY[Z_DISC_SUMMARY_ICON0 + n]); text_def(&TEXTS_DISC_SUMMARY[T_DISC_SUMMARY_CHIP0 + n], 0, "%s", s); n++; } } while (0)
	if (draft.speed != 2) CHIP(P_COMMON_I_SPEED, "%s", SPEEDS[draft.speed]);
	if (draft.gravity != 2) CHIP(P_COMMON_I_GRAVITY, "%s", WEIGHTS[draft.gravity]);
	if (draft.colours) CHIP(P_COMMON_I_COLOURS, "New colours");
	if (draft.music) CHIP(P_COMMON_I_MUSIC, "New music");
	if (draft.tracks) CHIP(P_COMMON_I_TRACKS, "New tracks");
	if (draft.idea[0]) CHIP(P_COMMON_I_PENCIL, "%s", draft.idea);
	/* and what stays */
	if (!draft.colours) CHIP(P_COMMON_I_COLOURS, "Same colours");
	if (!draft.music) CHIP(P_COMMON_I_MUSIC, "Same music");
	if (draft.speed == 2) CHIP(P_COMMON_I_SPEED, "Normal speed");
	if (draft.gravity == 2) CHIP(P_COMMON_I_GRAVITY, "Normal gravity");
	seeds_drift(0, false);
}
static const Screen DISC_SUMMARY = { S_DISC_SUMMARY, summary_enter, summary_update, disc_summary_draw, disc_summary_click, disc_summary_back };

/* ============================================================= my games */

static int shelf;
static float shelf_at;

static void library_marks(void)
{
	hidden[P_LIBRARY_LEFT] = shelf <= 0;
	hidden[P_LIBRARY_RIGHT] = shelf >= game_count - 1;
	off[P_LIBRARY_OPEN] = !game_count;
}
static void library_enter(void)
{
	if (shelf >= game_count)
		shelf = game_count ? game_count - 1 : 0;
	shelf_at = shelf;
	library_marks();
}
static void library_move(int d)
{
	int s = shelf + d;
	if (s < 0 || s >= game_count)
		return;
	shelf = s;
	wm_sound(WM_SINE, 640 + d * 60, 760 + d * 60, 60, .25f);
	library_marks();
}
static void library_open(void)
{
	if (game_count) {
		chosen = games + shelf;
		go(&CARD);
	}
}
static void library_click(int p, int k)
{
	switch (p) {
	case P_LIBRARY_BACK: to_home(); break;
	case P_LIBRARY_OPEN: library_open(); break;
	case P_LIBRARY_LEFT: library_move(-1); break;
	case P_LIBRARY_RIGHT: library_move(1); break;
	}
}

static RectF shelf_box(int i, float *angle)
{
	const RectF *z = ZONE(LIBRARY, SCENE);
	float d = i - shelf_at, a = fabsf(d), near = a > 1 ? 1 : a, side = d < 0 ? -1 : 1;
	float h = 232 - near * 34, w = h * .715f;
	*angle = wm_clamp(d, -1, 1) * -52;
	return (RectF){ z->x + z->w / 2 + side * (near * 150 + (a > 1 ? (a - 1) * 62 : 0)) - w / 2, z->y + 128 - h / 2 + near * 6, w, h };
}
static void library_update(void)
{
	float before = shelf_at;
	shelf_at = wm_lerp(shelf_at, shelf, .16f);
	if (fabsf(before - shelf) < .002f)
		shelf_at = shelf;
	for (int k = 0; k < 4; k++) {
		wm_pad_t *p = wm_pad(k);
		if (!p->aim && (p->pressed & (WM_LEFT | WM_RIGHT)))
			library_move(p->pressed & WM_LEFT ? -1 : 1);
		if (!(p->pressed & WM_A) || focus[k] >= 0)
			continue;
		if (!p->aim) {
			library_open();
			continue;
		}
		for (int d = 0; d <= 2; d++)
			for (int s = -1; s <= 1; s += 2) {
				int i = shelf + d * s;
				float a;
				if (i < 0 || i >= game_count)
					continue;
				RectF b = shelf_box(i, &a);
				if (p->x < b.x || p->x > b.x + b.w || p->y < b.y || p->y > b.y + b.h)
					continue;
				wm_sound(WM_SINE, 720, 980, 90, .3f);
				if (d == 0)
					library_open();
				else
					library_move(i - shelf);
				return;
			}
	}
}
static void library_draw(void)
{
	if (!game_count) {
		TEXT(LIBRARY, COUNT, "No games");
		TEXT(LIBRARY, EMPTY, "Your games will land here. Blow a first idea.");
		return;
	}
	TEXT(LIBRARY, COUNT, "%d game%s", game_count, game_count > 1 ? "s" : "");
	/* The far ones first. */
	for (int d = 4; d >= 0; d--)
		for (int s = -1; s <= 1; s += 2) {
			int i = shelf + d * s;
			float a;
			if (i < 0 || i >= game_count || (d == 0 && s > 0) || fabsf(i - shelf_at) > 2.4f)
				continue;
			RectF b = shelf_box(i, &a);
			cover_draw(games + i, b.x, b.y, b.w, b.h, a, d == 0);
		}
	const Game *g = games + shelf;
	/* The name and the rest on one line, centred together. */
	char s[96];
	if (g->disc)
		snprintf(s, sizeof s, "Changed Wii game, version %d", g->version[g->current].n);
	else
		snprintf(s, sizeof s, "%s, %d player%s, version %d", GENRE_NAMES[g->genre], g->players, g->players > 1 ? "s" : "", g->version[g->current].n);
	float a = width_of(F24_800, g->name), b = width_of(F18_500, s), x = (WM_W - a - 14 - b) / 2;
	write_at(F24_800, x, 357, 0, 0x0A5F96FF, g->name);
	write_at(F18_500, x + a + 14, 362, 0, 0x3B4A52FF, s);
}
static const Screen LIBRARY = { S_LIBRARY, library_enter, library_update, library_draw, library_click, to_home };

static int card_first;

static void card_marks(void)
{
	card_first = chosen->versions > 3 ? chosen->versions - 3 : 0;
	if (chosen->current < card_first)
		card_first = chosen->current;
	for (int i = 0; i < 3; i++) {
		hidden[P_CARD_V0 + i] = card_first + i >= chosen->versions;
		on[P_CARD_V0 + i] = card_first + i == chosen->current;
	}
	hidden[P_CARD_IMPROVE] = chosen->disc;
}
static void card_back(void) { go(&LIBRARY); }
static void card_click(int p, int k)
{
	if (p <= P_CARD_V2) {
		chosen->current = card_first + p;
		game_save_state(chosen);
		card_marks();
	} else if (p == P_CARD_BACK)
		card_back();
	else if (p == P_CARD_PLAY)
		play(chosen, chosen->current);
	else {
		if (growing()) {
			go(&GROWING);
			return;
		}
		draft.kind = IMPROVE;
		draft.idea[0] = 0;
		need_pc(&IDEA);
	}
}
static void card_update(void) { blowing(); }
static void card_draw(void)
{
	char day[32];
	const RectF *z = ZONE(CARD, COVER);
	cover_draw(chosen, z->x, z->y, z->w, z->h, 0, false);
	TEXT(CARD, NAME, "%s", chosen->name);
	if (day_text(chosen->date, day, sizeof day))
		TEXT(CARD, DATE, "Made on %s", day);
	TEXT(CARD, IDEA, "%s", chosen->idea);
	game_chips(chosen, ZONE(CARD, CHIPS));
	for (int i = 0; i < 3 && card_first + i < chosen->versions; i++) {
		const Version *v = &chosen->version[card_first + i];
		text_def(&TEXTS_CARD[T_CARD_V0_N + i * 2], 0, "%d", v->n);
		text_def(&TEXTS_CARD[T_CARD_V0_SAY + i * 2], 0, "%s", v->note);
	}
}
static const Screen CARD = { S_CARD, card_marks, card_update, card_draw, card_click, card_back };

/* ============================================================= a game stopped */

static char last_moment[92];
static u32 last_ms;

static void crashed_enter(void)
{
	u32 n = HOME->log_count;
	last_moment[0] = 0;
	last_ms = HOME->played_ms;
	if (n)
		snprintf(last_moment, sizeof last_moment, "%s", HOME->log[(n - 1) % 32].text);
	hidden[P_CRASHED_REVERT] = !chosen || chosen->current < 1;
	hidden[P_CRASHED_REPAIR] = !chosen;
}
static void crashed_click(int p, int k)
{
	if (p == P_CRASHED_REVERT) {
		chosen->current--;
		game_save_state(chosen);
		go(&CARD);
	} else if (p == P_CRASHED_REPAIR) {
		static char b[5200];
		if (!settings.token[0]) {
			after_pairing = &CRASHED;
			go(&PAIRING);
			return;
		}
		if (!linked()) {
			ask("Your PC does not answer", "Turn on the PC and open Wiimagine, then try again.", NULL, "OK", NULL);
			return;
		}
		int n = snprintf(b, sizeof b, "type=repair\ngame=%s\nversion=%d\nend=%s\nlasted=%u\nexception=%u\npc=%08x\nlr=%08x\ndar=%08x\ntrace=", chosen->id, chosen->version[chosen->current].n,
			HOME->end == END_CRASH ? "crash" : "frozen", (unsigned)HOME->played_ms, (unsigned)HOME->exception, (unsigned)HOME->pc, (unsigned)HOME->lr, (unsigned)HOME->dar);
		for (int i = 0; i < 16 && HOME->trace[i]; i++)
			n += snprintf(b + n, sizeof b - n, "%08x ", (unsigned)HOME->trace[i]);
		for (u32 i = HOME->log_count > 32 ? HOME->log_count - 32 : 0; i < HOME->log_count; i++)
			n += snprintf(b + n, sizeof b - n, "\nmoment=%u|%s", (unsigned)HOME->log[i % 32].ms, HOME->log[i % 32].text);
		net_ask(ASK_CREATE, "POST", "/wii/create", b);
		sent = true;
		go(&GROWING);
	} else
		to_home();
}
static void crashed_draw(void)
{
	char s[160];
	const RectF *z = ZONE(CRASHED, MOMENT);
	TEXT(CRASHED, TITLE, "Oops, %s stopped", chosen ? chosen->name : "your game");
	if (chosen && chosen->current > 0)
		TEXT(CRASHED, REVERT, "Go back to version %d", chosen->version[chosen->current - 1].n);
	u32 t = last_ms / 1000;
	char when[40];
	if (t >= 60)
		snprintf(when, sizeof when, "after %u min %u", (unsigned)(t / 60), (unsigned)(t % 60));
	else
		snprintf(when, sizeof when, "after %u second%s", (unsigned)t, t > 1 ? "s" : "");
	if (last_moment[0])
		snprintf(s, sizeof s, "%s, %s", last_moment, when);
	else
		snprintf(s, sizeof s, "A%s", when + 1);
	float w = wm_clamp(width_of(F18_700, s) + 84, 200, z->w);
	common_stretch(P_COMMON_MOMENT, 0, z->x, z->y, w);
	common_fit(P_COMMON_I_ALARM, z->x + 8, z->y + 7, 44, 44, WM_WHITE);
	TextDef d = { { z->x + 62, z->y + 18, w - 78, 23 }, F18_700, 0x3B4A52FF, 22.5f, 0, 0, 0, 1 };
	text_def(&d, 0, "%s", s);
}
const Screen CRASHED = { S_CRASHED, crashed_enter, NULL, crashed_draw, crashed_click, to_home };

/* ============================================================= pairing and settings */

static int arrived;

static void pairing_enter(void)
{
	arrived = 0;
	net_pair(true);
}
static void pairing_leave(void)
{
	net_pair(false);
	go(&HOME_SCREEN);
}
static void pairing_click(int p, int k) { pairing_leave(); }
static void pairing_update(void)
{
	if (link_state != LINK_OK)
		return;
	if (!arrived++) {
		wm_play(WM_SND_WIN);
		wm_rumble(0, 200);
	}
	if (arrived == 110) {
		const Screen *s = after_pairing ? after_pairing : &HOME_SCREEN;
		after_pairing = NULL;
		go(s);
	}
}
static void pairing_draw(void)
{
	const RectF *z = ZONE(PAIRING, PATH);
	for (int i = 0; i < 4; i++)
		text_def(&TEXTS_PAIRING[T_PAIRING_C0 + i], arrived ? 0x2B7A10FF : 0, "%c", pair_code[i]);
	float t = arrived ? wm_clamp(arrived / 60.0f, 0, 1) : (sinf(now * .03f) + 1) * .12f;
	wm_push(z->x + 4 + (z->w - 8) * t, z->y + 12 + sinf(now * .06f) * 3, 60, 1);
	common_fit(P_COMMON_SEED3, -15, -20, 30, 41, WM_WHITE);
	wm_pop();
	if (arrived)
		TEXTC(PAIRING, STATE, 0x2B7A10FF, "It’s linked!");
	else
		TEXT(PAIRING, STATE, link_state == LINK_NONE ? "The Wii has no network for now" : "Waiting for the PC...");
}
static const Screen PAIRING = { S_PAIRING, pairing_enter, pairing_update, pairing_draw, pairing_click, pairing_leave };

static void unpair(bool yes)
{
	if (yes) {
		after_pairing = &OPTIONS;
		go(&PAIRING);
	}
}
static bool backing_up;
static void options_click(int p, int k)
{
	if (p == P_OPTIONS_BACK)
		to_home();
	else if (p == P_OPTIONS_ADJUST)
		go(&SIZE);
	else if (p == P_OPTIONS_CHANGE)
		ask("Change PC?", "Your games stay on the Wii. The old PC is replaced as soon as the new one is linked.", "Cancel", "Change", unpair);
	else if (p == P_OPTIONS_REDO) {
		if (!linked()) {
			ask("Your PC does not answer", "The backup is kept on the PC. Turn it on and open Wiimagine.", NULL, "OK", NULL);
			return;
		}
		/* The games already are on the PC: what only lives here is the scores and chosen versions. */
		char *b = malloc(game_count * 260 + 1);
		int n = 0;
		if (!b)
			return;
		b[0] = 0;
		for (int i = 0; i < game_count; i++) {
			n += sprintf(b + n, "%s|%d|", games[i].id, games[i].version[games[i].current].n);
			for (int j = 0; j < 16; j++)
				n += sprintf(b + n, "%s%d", j ? "," : "", (int)games[i].saved[j]);
			n += sprintf(b + n, "\n");
		}
		net_ask(ASK_BACKUP, "POST", "/wii/backup", b);
		free(b);
		backing_up = true;
	}
}
static void options_update(void)
{
	int k;
	if (pointing(ZONE(OPTIONS, RUMBLE), &k) && (wm_pad(k)->pressed & WM_A)) {
		settings.rumble = !settings.rumble;
		pad_rumble_on = settings.rumble;
		wm_sound(WM_SINE, 720, 980, 90, .3f);
		wm_rumble(k, 180);
		settings_save();
	}
	keyboard_poll();
}
static void options_draw(void)
{
	char day[32];
	TEXT(OPTIONS, PC, "%s", linked() ? "Linked" : settings.token[0] ? "Off, or Wiimagine is not open" : "No PC linked");
	TEXT(OPTIONS, KEYBOARD, "%s", keyboard_plugged() ? "Plugged in" : "No keyboard plugged in");
	if (backing_up)
		TEXT(OPTIONS, BACKUP, "Under way...");
	else if (day_text(settings.backup, day, sizeof day))
		TEXT(OPTIONS, BACKUP, "Made on %s", day);
	else
		TEXT(OPTIONS, BACKUP, "Not made yet");
	toggle(ZONE(OPTIONS, RUMBLE), settings.rumble, pointing(ZONE(OPTIONS, RUMBLE), NULL));
}
static const Screen OPTIONS = { S_OPTIONS, nothing, options_update, options_draw, options_click, to_home };

static void size_back(void)
{
	settings_save();
	go(&OPTIONS);
}
static void size_click(int p, int k)
{
	if (p == P_SIZE_OK) {
		size_back();
		return;
	}
	settings.scale = (int)wm_clamp(settings.scale + (p == P_SIZE_PLUS ? 1 : -1), 80, 100);
	video_scale(settings.scale);
}
static void size_draw(void) { TEXT(SIZE, VALUE, "%d%%", settings.scale); }
static const Screen SIZE = { S_SIZE, nothing, NULL, size_draw, size_click, size_back };

/* ============================================================= news */

void app_news(const Reply *r)
{
	switch (r->what) {
	case ASK_STATE:
		if (sent)
			break; /* older than the idea that just left */
		field(r->body, "state", job.state, sizeof job.state);
		field(r->body, "job", job.job, sizeof job.job);
		field(r->body, "game", job.game, sizeof job.game);
		field(r->body, "name", job.name, sizeof job.name);
		field(r->body, "say", job.say, sizeof job.say);
		field(r->body, "why", job.why, sizeof job.why);
		job.step = field_int(r->body, "step", 0);
		job.version = field_int(r->body, "version", 0);
		job.picture = field_int(r->body, "preview", 0);
		if (!strcmp(job.state, "idle"))
			job.state[0] = 0;
		break;
	case ASK_CREATE:
		sent = false;
		if (r->status == 200) {
			strcpy(job.state, "growing");
			field(r->body, "job", job.job, sizeof job.job);
			field(r->body, "name", job.name, sizeof job.name);
			job.step = 1;
			job.say[0] = job.why[0] = 0;
			picture_free(preview);
			preview = NULL;
		} else {
			char why[220] = "";
			if (r->body)
				field(r->body, "why", why, sizeof why);
			ask("The idea did not leave", why[0] ? why : "The PC did not answer. Your idea is still here, you can blow again.", NULL, "OK", NULL);
			if (here() == &GROWING)
				to_home();
		}
		break;
	case ASK_PICTURE: {
		Tex *t = r->status == 200 ? picture_open(r->body, r->size) : NULL;
		if (t) {
			picture_free(preview);
			preview = t;
		}
		break;
	}
	case ASK_PHONE: phone_news(r); break;
	case ASK_DISCS: discs_news(r); break;
	case ASK_BACKUP:
		backing_up = false;
		if (r->status == 200 && field(r->body, "date", settings.backup, sizeof settings.backup))
			settings_save();
		else
			ask("The backup was not made", "The PC did not answer. Try again in a moment.", NULL, "OK", NULL);
		break;
	}
}

void app_tick(void)
{
	Reply r;
	while (net_reply(&r)) {
		app_news(&r);
		free(r.body);
	}
	if (games_changed) {
		char id[28] = "";
		games_changed = false;
		if (chosen)
			strcpy(id, chosen->id);
		covers_forget();
		games_load();
		chosen = game_find(id);
		if (!chosen && (here() == &CARD || here() == &READY))
			go(&LIBRARY);
		if (here() == &LIBRARY)
			library_enter();
	}
	/* Finished on the PC, and here? */
	if (!strcmp(job.state, "ready") && !ready_waiting) {
		const Game *g = game_find(job.game);
		if (g && g->version[g->versions - 1].n >= job.version)
			ready_waiting = true;
	}
	blowing();
}
