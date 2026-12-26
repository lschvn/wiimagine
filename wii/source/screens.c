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
static const char *const LEVELS[5] = { "Très tranquille", "Tranquille", "Équilibré", "Relevé", "Corsé" };
static const char *const SPEEDS[5] = { "Escargot", "Plus lent", "", "Plus vite", "Fusée" };
static const char *const WEIGHTS[5] = { "Lune", "Plus léger", "", "Plus lourd", "Jupiter" };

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
	common_stretch(P_COMMUN_PUCE, 0, x, y, w);
	common_fit(ic, x + 10, y + 4, 34, 34, WM_WHITE);
	write_at(F18_700, x + 50, y + 10, 0, 0x3B4A52FF, s);
	return x + w + 12;
}

static void game_chips(const Game *g, const RectF *z)
{
	char s[24];
	float x = z->x;
	if (g->disc)
		x = chip(x, z->y, P_COMMUN_I_CIRCUITS, "Jeu Wii changé");
	else {
		x = chip(x, z->y, P_COMMUN_I_PLATEFORME + g->genre, GENRE_NAMES[g->genre]);
		x = chip(x, z->y, P_COMMUN_I_MIGNON + g->mood, MOOD_NAMES[g->mood]);
	}
	snprintf(s, sizeof s, "%d joueur%s", g->players, g->players > 1 ? "s" : "");
	if (!g->disc)
		chip(x, z->y, P_COMMUN_I_JOUEURS, s);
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
		snprintf(path, sizeof path, ROOT "/jeux/%s/v%d.dol", g->id, g->version[v].n);
	void *dol = read_file(path, &size);
	if (!dol && wants_disc) {
		ask("Il te faut Riivolution", "Ce jeu se lance avec Riivolution et ton disque. Installe Riivolution dans le dossier apps de la carte SD, puis reviens ici.", NULL, "D’accord", cannot_play);
		return;
	}
	bool ok = dol && (wants_disc || (size == g->version[v].size && crc32_of(0, dol, size) == g->version[v].crc)) && dol_ok(dol, size);
	void *self = ok ? read_file(app_path, &self_size) : NULL;
	if (!ok || !self || !dol_ok(self, self_size)) {
		free(dol);
		free(self);
		ask(ok ? "Il manque Wiimagine" : "Ce jeu est abîmé", ok ? "Le programme de Wiimagine n’est plus à sa place sur la carte SD : apps/wiimagine/boot.dol." : "Le fichier du jeu ne se lit plus. Le PC va le renvoyer dès qu’il est relié.", NULL, "D’accord", cannot_play);
		if (!ok) {
			unlink(path);
			snprintf(path, sizeof path, ROOT "/jeux/%s/fiche.txt", g->id);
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
const Screen TITLE = { S_TITRE, nothing, title_update, title_draw, title_go, NULL };

static bool growing(void) { return sent || !strcmp(job.state, "creation") || (!strcmp(job.state, "pret") && !ready_waiting); }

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
	case P_ACCUEIL_FEUILLE:
		if (growing()) {
			go(&GROWING);
			return;
		}
		draft.kind = NEW;
		draft.idea[0] = 0;
		need_pc(&GENRE);
		break;
	case P_ACCUEIL_PARTIR:
		if (growing()) {
			go(&GROWING);
			return;
		}
		draft.kind = FROM_DISC;
		draft.idea[0] = 0;
		need_pc(&DISCS);
		break;
	case P_ACCUEIL_MESJEUX: go(&LIBRARY); break;
	case P_ACCUEIL_REGLAGES: go(&OPTIONS); break;
	case P_ACCUEIL_ENCOURS:
		if (growing() || !strcmp(job.state, "echec"))
			go(&GROWING);
		else if (game_count) {
			chosen = game_find(settings.playing);
			if (!chosen)
				chosen = games;
			play(chosen, chosen->current);
		} else
			home_click(P_ACCUEIL_FEUILLE, k);
	}
}

static const char *link_text(void)
{
	switch (link_state) {
	case LINK_OK: return "PC relié";
	case LINK_NONE: return "Hors ligne";
	case LINK_ALONE: return "Pas de PC";
	case LINK_PAIRING: return "Pas de PC";
	default: return "PC éteint";
	}
}

static void home_draw(void)
{
	time_t t = time(NULL);
	struct tm *l = localtime(&t);
	TEXT(ACCUEIL, LIEN, "%s", link_text());
	TEXT(ACCUEIL, HEURE, "%d:%02d", l->tm_hour, l->tm_min);
	if (game_count)
		TEXT(ACCUEIL, NOMBRE, "%d jeu%s", game_count, game_count > 1 ? "x" : "");
	else
		TEXT(ACCUEIL, NOMBRE, "Aucun jeu");
	for (int i = 0; i < 4 && i < game_count; i++) {
		const RectF *z = &ZONES_ACCUEIL[Z_ACCUEIL_VIGNETTE0 + i];
		cover_draw(games + i, z->x, z->y, z->w, z->h, 0, false);
	}
	if (growing()) {
		const RectF *z = ZONE(ACCUEIL, ENCOURS_POINTS);
		float x = z->x + (z->w - (4 * 14 + 32 + 4 * 5)) / 2;
		int n = job.step < 1 || sent ? 1 : job.step;
		TEXT(ACCUEIL, ENCOURS_NOM, "%s", job.name[0] && !sent ? job.name : "Ton idée");
		TEXT(ACCUEIL, ENCOURS_DIT, "En création, %d/5", n);
		for (int i = 1; i <= 5; i++) {
			common_draw(i < n ? P_COMMUN_POINT_FAIT : i == n ? P_COMMUN_POINT_ENCOURS : P_COMMUN_POINT_AVENIR, 0, x, z->y);
			x += (i == n ? 32 : 14) + 5;
		}
	} else if (!strcmp(job.state, "echec")) {
		TEXT(ACCUEIL, ENCOURS_NOM, "%s", job.name[0] ? job.name : "Ton idée");
		TEXT(ACCUEIL, ENCOURS_DIT, "N’a pas poussé");
	} else if (game_count) {
		const Game *g = game_find(settings.playing);
		TEXT(ACCUEIL, ENCOURS_NOM, "%s", (g ? g : games)->name);
		TEXT(ACCUEIL, ENCOURS_DIT, g ? "Rejouer" : "Jouer");
	} else {
		TEXT(ACCUEIL, ENCOURS_NOM, "Rien ne pousse");
		TEXT(ACCUEIL, ENCOURS_DIT, "Souffle une idée");
	}
}
const Screen HOME_SCREEN = { S_ACCUEIL, home_enter, home_update, home_draw, home_click, NULL };
static void to_home(void) { go(&HOME_SCREEN); }

/* ============================================================= a new game */

static void genre_click(int p, int k)
{
	if (p == P_GENRE_RETOUR) {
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
		on[P_AMBIANCE_MIGNON + i] = i == draft.mood;
	for (int i = 0; i < 4; i++)
		on[P_AMBIANCE_J1 + i] = i + 1 == draft.players;
}
static void mood_back(void) { go(&GENRE); }
static void mood_click(int p, int k)
{
	if (p <= P_AMBIANCE_ESPACE)
		draft.mood = p - P_AMBIANCE_MIGNON;
	else if (p >= P_AMBIANCE_J1 && p <= P_AMBIANCE_J4)
		draft.players = p - P_AMBIANCE_J1 + 1;
	else
		go(p == P_AMBIANCE_RETOUR ? &GENRE : &IDEA);
	mood_marks();
}
static void mood_update(void) { slider_hit(ZONE(AMBIANCE, DIFFICULTE), &draft.level); }
static void mood_draw(void) { slider(ZONE(AMBIANCE, DIFFICULTE), draft.level / 4.0f, pointing(ZONE(AMBIANCE, DIFFICULTE), NULL)); }
static const Screen MOOD = { S_AMBIANCE, mood_marks, mood_update, mood_draw, mood_click, mood_back };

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
	off[P_IDEE_SUITE] = !idea_enough();
}

static void grow(void);

static void idea_click(int p, int k)
{
	if (p == P_IDEE_RETOUR)
		idea_back();
	else if (p == P_IDEE_TELEPHONE) {
		if (linked())
			go(&PHONE);
		else
			ask("Ton PC ne répond pas", "Le téléphone passe par le PC. Allume-le et ouvre Wiimagine.", NULL, "D’accord", NULL);
	} else if (draft.kind == IMPROVE)
		grow();
	else
		go(draft.kind == NEW ? &SUMMARY : &CHANGES);
}
static void idea_draw(void)
{
	static const char *const TITLES[] = { "Raconte ton jeu", "Ajoute ton idée", "Que faut-il améliorer ?" };
	static const char *const HINTS[] = { "Une loutre en kart sur des vagues géantes...", "De la neige partout, des klaxons rigolos...", "Plus de vagues, un nouveau personnage..." };
	TEXT(IDEE, TITRE, "%s", TITLES[draft.kind]);
	if (draft.kind == NEW) {
		common_draw(P_COMMUN_POINT_PASSE, 0, 716, 50);
		common_draw(P_COMMUN_POINT_PASSE, 0, 736, 50);
		common_draw(P_COMMUN_POINT_ENCOURS, 0, 756, 50);
	} else if (draft.kind == IMPROVE && chosen)
		TEXT(IDEE, DROITE, "%s, version %d", chosen->name, chosen->version[chosen->current].n);
	else if (draft.kind == FROM_DISC && disc_count > 0)
		TEXT(IDEE, DROITE, "%s", discs[draft.disc].name);
	typing_draw(HINTS[draft.kind]);
}
static const Screen IDEA = { S_IDEE, idea_enter, idea_update, idea_draw, idea_click, idea_back };

/* ---- the phone */

static struct { char address[40], code[8]; u64 row[40][2]; int size; bool failed; } phone;
static int phone_wait;

static void phone_enter(void)
{
	static const char *const WHAT[] = { "neuf", "disque", "ameliore" };
	char body[120];
	memset(&phone, 0, sizeof phone);
	snprintf(body, sizeof body, "type=%s\nnom=%s\n", WHAT[draft.kind], draft.kind == IMPROVE && chosen ? chosen->name : "");
	net_ask(ASK_PHONE, "POST", "/wii/telephone", body);
	phone_wait = 0;
}
static void phone_close(void)
{
	net_ask(ASK_CLOSE_PHONE, "POST", "/wii/telephone/fermer", "");
	go(&IDEA);
}
static void phone_click(int p, int k) { phone_close(); }
static void phone_update(void)
{
	if (++phone_wait % 60 == 0 && phone.code[0])
		net_ask(ASK_PHONE, "GET", "/wii/telephone", NULL);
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
		field(r->body, "adresse", phone.address, sizeof phone.address);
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
	if (field(r->body, "texte", t, sizeof t) && t[0]) {
		strcpy(draft.idea, t);
		wm_play(WM_SND_COIN);
		go(&IDEA);
	}
}
static void phone_draw(void)
{
	const RectF *z = ZONE(QR, QR);
	if (phone.failed)
		TEXT(QR, ADRESSE, "Le PC ne répond pas");
	else if (!phone.code[0])
		TEXT(QR, ADRESSE, "En attente du PC...");
	else {
		TEXT(QR, ADRESSE, "%s", phone.address);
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
	static const char *const WHAT[] = { "neuf", "disque", "ameliore" };
	char b[1200];
	if (blown)
		return;
	if (!settings.token[0]) {
		after_pairing = here();
		go(&PAIRING);
		return;
	}
	if (!linked()) {
		ask("Ton PC ne répond pas", "Allume le PC et ouvre Wiimagine. Ton idée reste ici en attendant.", "Plus tard", "Réessayer", retry);
		return;
	}
	int n = snprintf(b, sizeof b, "type=%s\nidee=%s\n", WHAT[draft.kind], draft.idea);
	if (draft.kind == NEW)
		n += snprintf(b + n, sizeof b - n, "genre=%s\nambiance=%s\njoueurs=%d\ndifficulte=%d\n", GENRES[draft.genre], MOODS[draft.mood], draft.players, draft.level);
	else if (draft.kind == IMPROVE)
		n += snprintf(b + n, sizeof b - n, "jeu=%s\nversion=%d\n", chosen->id, chosen->version[chosen->current].n);
	else
		n += snprintf(b + n, sizeof b - n, "disque=%s\nvitesse=%d\ngravite=%d\ncircuits=%d\ncouleurs=%d\nmusiques=%d\n", discs[draft.disc].id, draft.speed - 2, draft.gravity - 2, draft.tracks, draft.colours, draft.music);
	net_ask(ASK_CREATE, "POST", "/wii/creer", b);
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
	if (p == P_RECAP_SOUFFLER)
		grow();
	else if (!blown)
		go(&IDEA);
}
static void summary_update(void) { shaken(); }
static void summary_draw(void)
{
	TEXT(RECAP, TEXTE, "%s", draft.idea);
	icon(P_COMMUN_I_PLATEFORME + draft.genre, ZONE(RECAP, ICONE0));
	icon(P_COMMUN_I_MIGNON + draft.mood, ZONE(RECAP, ICONE1));
	icon(P_COMMUN_I_JOUEURS, ZONE(RECAP, ICONE2));
	icon(P_COMMUN_I_DIFFICULTE, ZONE(RECAP, ICONE3));
	TEXT(RECAP, PUCE0, "%s", GENRE_NAMES[draft.genre]);
	TEXT(RECAP, PUCE1, "%s", MOOD_NAMES[draft.mood]);
	TEXT(RECAP, PUCE2, "%d joueur%s", draft.players, draft.players > 1 ? "s" : "");
	TEXT(RECAP, PUCE3, "%s", LEVELS[draft.level]);
	seeds_drift(0, false);
}
static const Screen SUMMARY = { S_RECAP, summary_enter, summary_update, summary_draw, summary_click, summary_back };

/* ============================================================= growing, ready */

static void seen_job(void)
{
	char b[48];
	snprintf(b, sizeof b, "job=%s\n", job.job);
	net_ask(ASK_CLOSE_PHONE, "POST", "/wii/vu", b);
	job.state[0] = 0;
}

static void failed(bool again)
{
	char b[48];
	if (again) {
		snprintf(b, sizeof b, "job=%s\n", job.job);
		net_ask(ASK_CREATE, "POST", "/wii/refaire", b);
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
	else if (!strcmp(job.state, "echec") && !sent) {
		char t[80];
		snprintf(t, sizeof t, "%s n’a pas poussé", job.name[0] ? job.name : "Ton idée");
		ask(t, job.why[0] ? job.why : "Le PC n’a pas réussi cette fois.", "Laisser tomber", "Réessayer", failed);
	} else if (!sent && !job.state[0] && linked())
		to_home();
	if (job.picture != preview_seen && job.picture > 0) {
		preview_seen = job.picture;
		net_ask(ASK_PICTURE, "GET", "/wii/apercu", NULL);
	}
}

static void growing_click(int p, int k) { to_home(); }

static void growing_draw(void)
{
	int n = sent || job.step < 1 ? 1 : job.step;
	static const char *const NAMES[] = { "Idée comprise", "Code écrit", "Jeu assemblé", "Essai sur le PC", "Envoi à la Wii" };
	seeds_drift(4, true);
	if (job.name[0] && !sent)
		TEXT(CREATION, TITRE, "%s pousse...", job.name);
	else
		TEXT(CREATION, TITRE, "Ton idée pousse...");
	const RectF *a = &ZONES_CREATION[Z_CREATION_ETAPE0];
	if (n > 1)
		common_fit(P_COMMUN_TRAIT_VERT, a[0].x + 20, a[0].y + 18, (n - 1) * 106, 4, WM_WHITE);
	for (int i = 0; i < 5; i++) {
		const RectF *z = a + i;
		char s[2] = { '1' + i, 0 };
		if (i + 1 < n)
			common_draw(P_COMMUN_ETAPE_FAITE, 0, z->x, z->y);
		else if (i + 1 == n) {
			float k = 1 + sinf(now * .07f) * .04f;
			common_fit(P_COMMUN_ETAPE_ENCOURS, z->x + 20 - 24 * k, z->y + 20 - 24 * k, 48 * k, 48 * k, WM_WHITE);
			write_at(F20_800, z->x + 20, z->y + 8, 1, 0x0A5F96FF, s);
		} else {
			common_draw(P_COMMUN_ETAPE_AVENIR, 0, z->x, z->y);
			write_at(F18_800, z->x + 20, z->y + 9, 1, 0x55666FFF, s);
		}
		text_def(&TEXTS_CREATION[T_CREATION_ETAPE_NOM0 + i], i + 1 > n ? 0xBCD3E2FF : 0, "%s", NAMES[i]);
	}
	const RectF *z = ZONE(CREATION, APERCU);
	if (preview) {
		draw_tex(preview, z->x, z->y, z->w, z->h, WM_WHITE);
		wm_round(z->x + 8, z->y + z->h - 34, 134, 26, 13, WM_RGBA(6, 38, 74, 215));
		write_at(F16_700, z->x + 75, z->y + z->h - 31, 1, WM_WHITE, "Essai en cours");
	} else {
		/* Nothing to see yet: a seed that turns. */
		wm_gradient(z->x, z->y, z->w, z->h, 0x15588CFF, 0x0B3B66FF);
		wm_push(z->x + z->w / 2, z->y + z->h / 2, now * 1.5f, 1);
		common_fit(P_COMMUN_GRAINE3, -28, -38, 56, 76, WM_WHITE);
		wm_pop();
	}
	if (!linked() && !sent)
		TEXT(CREATION, DIT, "Le PC ne répond plus. Dès qu’il revient, la suite s’affiche ici.");
	else
		TEXT(CREATION, DIT, "%s", job.say[0] && !sent ? job.say : "Hermès lit ton idée. Tu peux éteindre la Wii, pas le PC.");
}
static const Screen GROWING = { S_CREATION, growing_enter, growing_update, growing_draw, growing_click, to_home };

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
	if (p == P_PRET_JOUER)
		play(chosen, chosen->current);
	else
		to_home();
}
static void ready_draw(void)
{
	const RectF *z = ZONE(PRET, JAQUETTE);
	seeds_drift(3, false);
	cover_draw(chosen, z->x, z->y, z->w, z->h, sinf(now * .02f) * 9, false);
	TEXT(PRET, DIT, "%s est sur ta Wii.", chosen->name);
	game_chips(chosen, ZONE(PRET, PUCES));
}
static const Screen READY = { S_PRET, ready_enter, NULL, ready_draw, ready_click, to_home };

/* ============================================================= starting from a disc game */

static void discs_marks(void)
{
	int left = disc_count - disc_page * 4;
	for (int i = 0; i < 4; i++)
		hidden[P_CHOIX_T0 + i] = i >= left;
	hidden[P_CHOIX_GAUCHE] = disc_page == 0;
	hidden[P_CHOIX_DROITE] = left <= 4;
}
static void discs_enter(void)
{
	discs_marks();
	net_ask(ASK_DISCS, "GET", "/wii/disques", NULL);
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
	if (p <= P_CHOIX_T3) {
		int i = disc_page * 4 + p;
		if (i != draft.disc || !draft.speed) {
			draft.disc = i;
			draft.speed = draft.gravity = 2;
			draft.tracks = draft.music = false;
			draft.colours = true;
			draft.idea[0] = 0;
		}
		go(&CHANGES);
	} else if (p == P_CHOIX_RETOUR)
		to_home();
	else {
		disc_page += p == P_CHOIX_DROITE ? 1 : -1;
		discs_marks();
	}
}
static void discs_draw(void)
{
	if (disc_count > 0)
		TEXT(CHOIX, NOMBRE, "%d jeu%s sur ton PC", disc_count, disc_count > 1 ? "x trouvés" : " trouvé");
	else if (disc_count < 0) {
		write_at(F24_700, WM_W / 2, 200, 1, 0x3B4A52FF, linked() ? "Le PC cherche tes jeux..." : "En attente du PC...");
	} else {
		write_at(F24_700, WM_W / 2, 176, 1, 0x3B4A52FF, "Aucun jeu Wii trouvé sur ton PC.");
		write_at(F18_500, WM_W / 2, 214, 1, 0x3B4A52FF, "Indique leur dossier sur la page Wiimagine du PC.");
	}
	for (int i = 0; i < 4; i++) {
		int n = disc_page * 4 + i;
		if (n >= disc_count)
			break;
		const RectF *z = &ZONES_CHOIX[Z_CHOIX_DISQUE0 + i];
		common_fit(P_COMMUN_DISQUE0 + discs[n].picture, z->x, z->y, z->w, z->h, WM_WHITE);
		text_def(&TEXTS_CHOIX[T_CHOIX_NOM0 + i * 2], 0, "%s", discs[n].name);
		text_def(&TEXTS_CHOIX[T_CHOIX_AVIS0 + i * 2], discs[n].sure ? 0x2B7A10FF : 0, discs[n].sure ? "Marche bien" : "Pas garanti");
	}
}
static const Screen DISCS = { S_CHOIX, discs_enter, NULL, discs_draw, discs_click, to_home };

static void changes_back(void) { go(&DISCS); }

/* Speed, gravity and courses live inside each game's own program: only a known game has them. */
static bool sure(void) { return disc_count > 0 && discs[draft.disc].sure; }
static void only_known(void)
{
	ask("Pas pour ce jeu", "La vitesse, la gravité et les circuits se règlent seulement sur les jeux marqués « Marche bien ».", NULL, "D’accord", NULL);
}
static void changes_click(int p, int k)
{
	switch (p) {
	case P_CHANGER_CIRCUITS:
		if (sure())
			draft.tracks = !draft.tracks;
		else
			only_known();
		break;
	case P_CHANGER_COULEURS: draft.colours = !draft.colours; break;
	case P_CHANGER_MUSIQUES: draft.music = !draft.music; break;
	case P_CHANGER_MOTS: go(&IDEA); break;
	case P_CHANGER_RETOUR: changes_back(); break;
	case P_CHANGER_SUITE:
		if (!draft.tracks && !draft.colours && !draft.music && draft.speed == 2 && draft.gravity == 2)
			ask("Rien ne change encore", "Choisis au moins une chose à changer dans ce jeu.", NULL, "D’accord", NULL);
		else
			go(&DISC_SUMMARY);
	}
}
static void changes_update(void)
{
	int s = draft.speed, g = draft.gravity;
	bool touched = slider_hit(ZONE(CHANGER, VITESSE), &s) | slider_hit(ZONE(CHANGER, GRAVITE), &g);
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
	common_fit(P_COMMUN_DISQUE0 + discs[draft.disc].picture, ZONE(CHANGER, DISQUE)->x, ZONE(CHANGER, DISQUE)->y, 42, 42, WM_WHITE);
	TEXT(CHANGER, NOM, "%s", discs[draft.disc].name);
	slider(ZONE(CHANGER, VITESSE), draft.speed / 4.0f, pointing(ZONE(CHANGER, VITESSE), NULL));
	slider(ZONE(CHANGER, GRAVITE), draft.gravity / 4.0f, pointing(ZONE(CHANGER, GRAVITE), NULL));
	const char *redo = "Hermès les refait", *keep = "On les garde";
	TEXT(CHANGER, CIRCUITS_DIT, "%s", draft.tracks ? redo : keep);
	TEXT(CHANGER, COULEURS_DIT, "%s", draft.colours ? redo : keep);
	TEXT(CHANGER, MUSIQUES_DIT, "%s", draft.music ? redo : keep);
	for (int i = 0; i < 3; i++)
		toggle(&ZONES_CHANGER[Z_CHANGER_CIRCUITS_VA + i], i == 0 ? draft.tracks : i == 1 ? draft.colours : draft.music, focus[0] == P_CHANGER_CIRCUITS + i);
	TEXT(CHANGER, MOTS, "%s", draft.idea[0] ? draft.idea : "Ajoute une idée avec tes mots");
}
static void changes_enter(void)
{
	if (draft.speed == 0 && draft.gravity == 0 && !sure())
		draft.speed = draft.gravity = 2;
}
static const Screen CHANGES = { S_CHANGER, changes_enter, changes_update, changes_draw, changes_click, changes_back };

static void disc_summary_back(void) { go(&CHANGES); }
static void disc_summary_click(int p, int k)
{
	if (p == P_RECAPJEU_SOUFFLER)
		grow();
	else if (!blown)
		go(&CHANGES);
}
static void disc_summary_draw(void)
{
	char s[64];
	int n = 0;
	common_fit(P_COMMUN_DISQUE0 + discs[draft.disc].picture, ZONE(RECAPJEU, DISQUE)->x, ZONE(RECAPJEU, DISQUE)->y, 70, 70, WM_WHITE);
	TEXT(RECAPJEU, NOM, "%s", discs[draft.disc].name);
#define CHIP(ic, ...) do { if (n < 4) { snprintf(s, sizeof s, __VA_ARGS__); icon(ic, &ZONES_RECAPJEU[Z_RECAPJEU_ICONE0 + n]); text_def(&TEXTS_RECAPJEU[T_RECAPJEU_PUCE0 + n], 0, "%s", s); n++; } } while (0)
	if (draft.speed != 2) CHIP(P_COMMUN_I_VITESSE, "%s", SPEEDS[draft.speed]);
	if (draft.gravity != 2) CHIP(P_COMMUN_I_GRAVITE, "%s", WEIGHTS[draft.gravity]);
	if (draft.colours) CHIP(P_COMMUN_I_COULEURS, "Couleurs refaites");
	if (draft.music) CHIP(P_COMMUN_I_MUSIQUES, "Musiques refaites");
	if (draft.tracks) CHIP(P_COMMUN_I_CIRCUITS, "Circuits refaits");
	if (draft.idea[0]) CHIP(P_COMMUN_I_CRAYON, "%s", draft.idea);
	/* and what stays */
	if (!draft.colours) CHIP(P_COMMUN_I_COULEURS, "Couleurs gardées");
	if (!draft.music) CHIP(P_COMMUN_I_MUSIQUES, "Musiques gardées");
	if (draft.speed == 2) CHIP(P_COMMUN_I_VITESSE, "Vitesse normale");
	if (draft.gravity == 2) CHIP(P_COMMUN_I_GRAVITE, "Gravité normale");
	seeds_drift(0, false);
}
static const Screen DISC_SUMMARY = { S_RECAPJEU, summary_enter, summary_update, disc_summary_draw, disc_summary_click, disc_summary_back };

/* ============================================================= my games */

static int shelf;
static float shelf_at;

static void library_marks(void)
{
	hidden[P_MESJEUX_GAUCHE] = shelf <= 0;
	hidden[P_MESJEUX_DROITE] = shelf >= game_count - 1;
	off[P_MESJEUX_OUVRIR] = !game_count;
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
	case P_MESJEUX_RETOUR: to_home(); break;
	case P_MESJEUX_OUVRIR: library_open(); break;
	case P_MESJEUX_GAUCHE: library_move(-1); break;
	case P_MESJEUX_DROITE: library_move(1); break;
	}
}

static RectF shelf_box(int i, float *angle)
{
	const RectF *z = ZONE(MESJEUX, SCENE);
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
		TEXT(MESJEUX, NOMBRE, "Aucun jeu");
		TEXT(MESJEUX, VIDE, "Tes jeux arriveront ici. Souffle une première idée.");
		return;
	}
	TEXT(MESJEUX, NOMBRE, "%d jeu%s", game_count, game_count > 1 ? "x" : "");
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
		snprintf(s, sizeof s, "Jeu Wii changé, version %d", g->version[g->current].n);
	else
		snprintf(s, sizeof s, "%s, %d joueur%s, version %d", GENRE_NAMES[g->genre], g->players, g->players > 1 ? "s" : "", g->version[g->current].n);
	float a = width_of(F24_800, g->name), b = width_of(F18_500, s), x = (WM_W - a - 14 - b) / 2;
	write_at(F24_800, x, 357, 0, 0x0A5F96FF, g->name);
	write_at(F18_500, x + a + 14, 362, 0, 0x3B4A52FF, s);
}
static const Screen LIBRARY = { S_MESJEUX, library_enter, library_update, library_draw, library_click, to_home };

static int card_first;

static void card_marks(void)
{
	card_first = chosen->versions > 3 ? chosen->versions - 3 : 0;
	if (chosen->current < card_first)
		card_first = chosen->current;
	for (int i = 0; i < 3; i++) {
		hidden[P_FICHE_V0 + i] = card_first + i >= chosen->versions;
		on[P_FICHE_V0 + i] = card_first + i == chosen->current;
	}
	hidden[P_FICHE_AMELIORER] = chosen->disc;
}
static void card_back(void) { go(&LIBRARY); }
static void card_click(int p, int k)
{
	if (p <= P_FICHE_V2) {
		chosen->current = card_first + p;
		game_save_state(chosen);
		card_marks();
	} else if (p == P_FICHE_RETOUR)
		card_back();
	else if (p == P_FICHE_JOUER)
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
	const RectF *z = ZONE(FICHE, JAQUETTE);
	cover_draw(chosen, z->x, z->y, z->w, z->h, 0, false);
	TEXT(FICHE, NOM, "%s", chosen->name);
	if (day_text(chosen->date, day, sizeof day))
		TEXT(FICHE, DATE, "Fait le %s", day);
	TEXT(FICHE, IDEE, "%s", chosen->idea);
	game_chips(chosen, ZONE(FICHE, PUCES));
	for (int i = 0; i < 3 && card_first + i < chosen->versions; i++) {
		const Version *v = &chosen->version[card_first + i];
		text_def(&TEXTS_FICHE[T_FICHE_V0_N + i * 2], 0, "%d", v->n);
		text_def(&TEXTS_FICHE[T_FICHE_V0_DIT + i * 2], 0, "%s", v->note);
	}
}
static const Screen CARD = { S_FICHE, card_marks, card_update, card_draw, card_click, card_back };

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
	hidden[P_PANNE_REVENIR] = !chosen || chosen->current < 1;
	hidden[P_PANNE_REPARER] = !chosen;
}
static void crashed_click(int p, int k)
{
	if (p == P_PANNE_REVENIR) {
		chosen->current--;
		game_save_state(chosen);
		go(&CARD);
	} else if (p == P_PANNE_REPARER) {
		static char b[5200];
		if (!settings.token[0]) {
			after_pairing = &CRASHED;
			go(&PAIRING);
			return;
		}
		if (!linked()) {
			ask("Ton PC ne répond pas", "Allume le PC et ouvre Wiimagine, puis touche encore Faire réparer.", NULL, "D’accord", NULL);
			return;
		}
		int n = snprintf(b, sizeof b, "type=repare\njeu=%s\nversion=%d\nfin=%s\nduree=%u\nexception=%u\npc=%08x\nlr=%08x\ndar=%08x\ntrace=", chosen->id, chosen->version[chosen->current].n,
			HOME->end == END_CRASH ? "crash" : "bloque", (unsigned)HOME->played_ms, (unsigned)HOME->exception, (unsigned)HOME->pc, (unsigned)HOME->lr, (unsigned)HOME->dar);
		for (int i = 0; i < 16 && HOME->trace[i]; i++)
			n += snprintf(b + n, sizeof b - n, "%08x ", (unsigned)HOME->trace[i]);
		for (u32 i = HOME->log_count > 32 ? HOME->log_count - 32 : 0; i < HOME->log_count; i++)
			n += snprintf(b + n, sizeof b - n, "\nmoment=%u|%s", (unsigned)HOME->log[i % 32].ms, HOME->log[i % 32].text);
		net_ask(ASK_CREATE, "POST", "/wii/creer", b);
		sent = true;
		go(&GROWING);
	} else
		to_home();
}
static void crashed_draw(void)
{
	char s[160];
	const RectF *z = ZONE(PANNE, MOMENT);
	TEXT(PANNE, TITRE, "Oups, %s s’est arrêté", chosen ? chosen->name : "ton jeu");
	if (chosen && chosen->current > 0)
		TEXT(PANNE, REVENIR, "Revenir à la version %d", chosen->version[chosen->current - 1].n);
	u32 t = last_ms / 1000;
	char when[40];
	if (t >= 60)
		snprintf(when, sizeof when, "après %u min %u", (unsigned)(t / 60), (unsigned)(t % 60));
	else
		snprintf(when, sizeof when, "après %u seconde%s", (unsigned)t, t > 1 ? "s" : "");
	if (last_moment[0])
		snprintf(s, sizeof s, "%s, %s", last_moment, when);
	else
		snprintf(s, sizeof s, "A%s", when + 1);
	float w = wm_clamp(width_of(F18_700, s) + 84, 200, z->w);
	common_stretch(P_COMMUN_MOMENT, 0, z->x, z->y, w);
	common_fit(P_COMMUN_I_REVEIL, z->x + 8, z->y + 7, 44, 44, WM_WHITE);
	TextDef d = { { z->x + 62, z->y + 18, w - 78, 23 }, F18_700, 0x3B4A52FF, 22.5f, 0, 0, 0, 1 };
	text_def(&d, 0, "%s", s);
}
const Screen CRASHED = { S_PANNE, crashed_enter, NULL, crashed_draw, crashed_click, to_home };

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
	const RectF *z = ZONE(APPAIRAGE, CHEMIN);
	for (int i = 0; i < 4; i++)
		text_def(&TEXTS_APPAIRAGE[T_APPAIRAGE_C0 + i], arrived ? 0x2B7A10FF : 0, "%c", pair_code[i]);
	float t = arrived ? wm_clamp(arrived / 60.0f, 0, 1) : (sinf(now * .03f) + 1) * .12f;
	wm_push(z->x + 4 + (z->w - 8) * t, z->y + 12 + sinf(now * .06f) * 3, 60, 1);
	common_fit(P_COMMUN_GRAINE3, -15, -20, 30, 41, WM_WHITE);
	wm_pop();
	if (arrived)
		TEXTC(APPAIRAGE, ETAT, 0x2B7A10FF, "C’est relié !");
	else
		TEXT(APPAIRAGE, ETAT, link_state == LINK_NONE ? "La Wii n’a pas Internet pour l’instant" : "En attente du PC...");
}
static const Screen PAIRING = { S_APPAIRAGE, pairing_enter, pairing_update, pairing_draw, pairing_click, pairing_leave };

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
	if (p == P_REGLAGES_RETOUR)
		to_home();
	else if (p == P_REGLAGES_REGLER)
		go(&SIZE);
	else if (p == P_REGLAGES_CHANGER)
		ask("Changer de PC ?", "Tes jeux restent sur la Wii. L’ancien PC sera remplacé dès que le nouveau est relié.", "Annuler", "Changer", unpair);
	else if (p == P_REGLAGES_REFAIRE) {
		if (!linked()) {
			ask("Ton PC ne répond pas", "La copie se fait sur le PC. Allume-le et ouvre Wiimagine.", NULL, "D’accord", NULL);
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
		net_ask(ASK_BACKUP, "POST", "/wii/copie", b);
		free(b);
		backing_up = true;
	}
}
static void options_update(void)
{
	int k;
	if (pointing(ZONE(REGLAGES, VIBRATION), &k) && (wm_pad(k)->pressed & WM_A)) {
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
	TEXT(REGLAGES, PC, "%s", linked() ? "Relié" : settings.token[0] ? "Éteint, ou Wiimagine n’est pas ouvert" : "Aucun PC relié");
	TEXT(REGLAGES, CLAVIER, "%s", keyboard_plugged() ? "Branché" : "Aucun clavier branché");
	if (backing_up)
		TEXT(REGLAGES, COPIE, "En cours...");
	else if (day_text(settings.backup, day, sizeof day))
		TEXT(REGLAGES, COPIE, "Faite le %s", day);
	else
		TEXT(REGLAGES, COPIE, "Pas encore faite");
	toggle(ZONE(REGLAGES, VIBRATION), settings.rumble, pointing(ZONE(REGLAGES, VIBRATION), NULL));
}
static const Screen OPTIONS = { S_REGLAGES, nothing, options_update, options_draw, options_click, to_home };

static void size_back(void)
{
	settings_save();
	go(&OPTIONS);
}
static void size_click(int p, int k)
{
	if (p == P_TAILLE_OK) {
		size_back();
		return;
	}
	settings.scale = (int)wm_clamp(settings.scale + (p == P_TAILLE_PLUS ? 1 : -1), 80, 100);
	video_scale(settings.scale);
}
static void size_draw(void) { TEXT(TAILLE, VALEUR, "%d %%", settings.scale); }
static const Screen SIZE = { S_TAILLE, nothing, NULL, size_draw, size_click, size_back };

/* ============================================================= news */

void app_news(const Reply *r)
{
	switch (r->what) {
	case ASK_STATE:
		if (sent)
			break; /* older than the idea that just left */
		field(r->body, "etat", job.state, sizeof job.state);
		field(r->body, "job", job.job, sizeof job.job);
		field(r->body, "jeu", job.game, sizeof job.game);
		field(r->body, "nom", job.name, sizeof job.name);
		field(r->body, "dit", job.say, sizeof job.say);
		field(r->body, "raison", job.why, sizeof job.why);
		job.step = field_int(r->body, "etape", 0);
		job.version = field_int(r->body, "version", 0);
		job.picture = field_int(r->body, "apercu", 0);
		if (!strcmp(job.state, "repos"))
			job.state[0] = 0;
		break;
	case ASK_CREATE:
		sent = false;
		if (r->status == 200) {
			strcpy(job.state, "creation");
			field(r->body, "job", job.job, sizeof job.job);
			field(r->body, "nom", job.name, sizeof job.name);
			job.step = 1;
			job.say[0] = job.why[0] = 0;
			picture_free(preview);
			preview = NULL;
		} else {
			char why[220] = "";
			if (r->body)
				field(r->body, "raison", why, sizeof why);
			ask("L’idée n’est pas partie", why[0] ? why : "Le PC n’a pas répondu. Ton idée est toujours là, tu peux souffler encore.", NULL, "D’accord", NULL);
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
			ask("La copie n’est pas faite", "Le PC n’a pas répondu. Réessaie dans un instant.", NULL, "D’accord", NULL);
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
	if (!strcmp(job.state, "pret") && !ready_waiting) {
		const Game *g = game_find(job.game);
		if (g && g->version[g->versions - 1].n >= job.version)
			ready_waiting = true;
	}
	blowing();
}
