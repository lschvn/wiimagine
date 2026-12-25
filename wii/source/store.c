/* Settings, games and their boxes, on the SD card. */
#include <dirent.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app.h"

Game games[MAX_GAMES];
int game_count;
Settings settings = { .scale = 100, .rumble = true };
const char *const GENRES[7] = { "plateforme", "course", "tir", "reflexion", "aventure", "surprise", "disque" };
const char *const GENRE_NAMES[7] = { "Plateforme", "Course", "Tir", "Réflexion", "Aventure", "Surprise", "Jeu changé" };
const char *const MOODS[6] = { "mignon", "rigolo", "sombre", "retro", "nature", "espace" };
const char *const MOOD_NAMES[6] = { "Mignon", "Rigolo", "Sombre", "Rétro", "Nature", "Espace" };

int index_of(const char *const *list, int n, const char *s)
{
	for (int i = 0; i < n; i++)
		if (!strcmp(list[i], s))
			return i;
	return 0;
}

void *read_file(const char *path, u32 *size)
{
	FILE *f = fopen(path, "rb");
	if (!f)
		return NULL;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	rewind(f);
	u8 *d = n >= 0 ? memalign(32, (n + 64) & ~31) : NULL;
	if (d) {
		if (fread(d, 1, n, f) != (size_t)n) {
			free(d);
			d = NULL;
		} else
			memset(d + n, 0, ((n + 64) & ~31) - n); /* text files end with a zero */
	}
	fclose(f);
	if (size)
		*size = n;
	return d;
}

/* Written beside, then swapped: a power cut leaves the old file or the new one. */
bool write_file(const char *path, const void *data, u32 size)
{
	char tmp[140];
	snprintf(tmp, sizeof tmp, "%s.new", path);
	FILE *f = fopen(tmp, "wb");
	if (!f)
		return false;
	bool ok = fwrite(data, 1, size, f) == size;
	ok = fclose(f) == 0 && ok;
	if (!ok) {
		unlink(tmp);
		return false;
	}
	unlink(path);
	return rename(tmp, path) == 0;
}

const char *field(const char *t, const char *key, char *out, int size)
{
	int n = strlen(key);
	if (size > 0)
		out[0] = 0;
	for (const char *p = t; p && *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL) {
		if (strncmp(p, key, n) || p[n] != '=')
			continue;
		p += n + 1;
		int l = strcspn(p, "\r\n");
		if (l > size - 1) {
			l = size - 1;
			while (l > 0 && (p[l] & 0xC0) == 0x80) /* never half a letter */
				l--;
		}
		memcpy(out, p, l);
		out[l] = 0;
		return out;
	}
	return NULL;
}

int field_int(const char *t, const char *key, int fallback)
{
	char s[24];
	return field(t, key, s, sizeof s) ? atoi(s) : fallback;
}

const char *day_text(const char *iso, char *out, int size)
{
	static const char *const M[] = { "janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre" };
	int y, m, d;
	if (sscanf(iso, "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12) {
		out[0] = 0;
		return NULL;
	}
	snprintf(out, size, d == 1 ? "%der %s" : "%d %s", d, M[m - 1]);
	return out;
}

/* ------------------------------------------------------------- settings */

static void random_hex(char *out, int n)
{
	for (int i = 0; i < n; i++)
		out[i] = "0123456789abcdef"[wm_rand(16)];
	out[n] = 0;
}

void store_open(void)
{
	mkdir(ROOT, 0777);
	mkdir(ROOT "/jeux", 0777);
	char *t = read_file(ROOT "/config.txt", NULL);
	if (t) {
		field(t, "pc", settings.pc_id, sizeof settings.pc_id);
		field(t, "cle", settings.token, sizeof settings.token);
		field(t, "adresse", settings.pc_ip, sizeof settings.pc_ip);
		field(t, "wii", settings.wii_id, sizeof settings.wii_id);
		field(t, "copie", settings.backup, sizeof settings.backup);
		field(t, "dernier", settings.playing, sizeof settings.playing);
		settings.pc_port = field_int(t, "port", 80);
		settings.scale = (int)wm_clamp(field_int(t, "taille", 100), 80, 100);
		settings.rumble = field_int(t, "vibration", 1) != 0;
		free(t);
	}
	if (!settings.wii_id[0]) {
		random_hex(settings.wii_id, 16);
		settings_save();
	}
	games_load();
}

void settings_save(void)
{
	char t[512];
	int n = snprintf(t, sizeof t, "wii=%s\npc=%s\ncle=%s\nadresse=%s\nport=%d\ntaille=%d\nvibration=%d\ncopie=%s\ndernier=%s\n", settings.wii_id, settings.pc_id,
		settings.token, settings.pc_ip, settings.pc_port, settings.scale, settings.rumble, settings.backup, settings.playing);
	write_file(ROOT "/config.txt", t, n);
}

/* ------------------------------------------------------------- games */

static void numbers(const char *s, s32 *out)
{
	for (int i = 0; i < 16 && *s; i++) {
		out[i] = strtol(s, (char **)&s, 10);
		if (*s == ',')
			s++;
	}
}

static bool load(Game *g, const char *id)
{
	char path[96], s[256];
	memset(g, 0, sizeof *g);
	snprintf(g->id, sizeof g->id, "%s", id);
	snprintf(path, sizeof path, ROOT "/jeux/%s/fiche.txt", g->id);
	char *t = read_file(path, NULL);
	if (!t)
		return false;
	field(t, "nom", g->name, sizeof g->name);
	field(t, "idee", g->idea, sizeof g->idea);
	field(t, "date", g->date, sizeof g->date);
	g->genre = field(t, "genre", s, sizeof s) ? index_of(GENRES, 7, s) : 5;
	g->mood = field(t, "ambiance", s, sizeof s) ? index_of(MOODS, 6, s) : 0;
	g->players = field_int(t, "joueurs", 1);
	g->disc = field_int(t, "disque", 0);
	g->titled = field_int(t, "titre", 0);
	if (field(t, "scores", s, sizeof s))
		numbers(s, g->saved);
	/* version=N|size|crc|note, oldest first; the last twelve are kept */
	for (char *p = t; (p = strstr(p, "version=")); p++) {
		if (p != t && p[-1] != '\n')
			continue;
		Version v = { 0 };
		unsigned size, crc;
		int at = 0;
		if (sscanf(p, "version=%d|%u|%x|%n", &v.n, &size, &crc, &at) < 3 || !at)
			continue;
		v.size = size;
		v.crc = crc;
		int l = strcspn(p + at, "\r\n");
		l = l > (int)sizeof v.note - 1 ? (int)sizeof v.note - 1 : l;
		memcpy(v.note, p + at, l);
		if (g->versions == 12) {
			memmove(g->version, g->version + 1, 11 * sizeof(Version));
			g->versions--;
		}
		g->version[g->versions++] = v;
	}
	free(t);
	g->current = g->versions - 1;
	snprintf(path, sizeof path, ROOT "/jeux/%s/etat.txt", g->id);
	if ((t = read_file(path, NULL))) {
		int want = field_int(t, "version", 0), newest = field_int(t, "vue", 0);
		/* A version that arrived since takes over. */
		if (g->versions && newest == g->version[g->versions - 1].n)
			for (int i = 0; i < g->versions; i++)
				if (g->version[i].n == want)
					g->current = i;
		if (field(t, "scores", s, sizeof s))
			numbers(s, g->saved);
		free(t);
	}
	return g->name[0] && g->versions > 0;
}

static int by_date(const void *a, const void *b)
{
	const Game *x = a, *y = b;
	int d = strcmp(y->date, x->date);
	return d ? d : strcmp(y->id, x->id);
}

void games_load(void)
{
	DIR *d = opendir(ROOT "/jeux");
	game_count = 0;
	if (!d)
		return;
	struct dirent *e;
	while ((e = readdir(d)) && game_count < MAX_GAMES)
		if (e->d_name[0] != '.' && strlen(e->d_name) < sizeof games[0].id && load(&games[game_count], e->d_name))
			game_count++;
	closedir(d);
	qsort(games, game_count, sizeof(Game), by_date);
}

void game_save_state(const Game *g)
{
	char path[96], t[400];
	int n = snprintf(t, sizeof t, "version=%d\nvue=%d\nscores=", g->version[g->current].n, g->version[g->versions - 1].n);
	for (int i = 0; i < 16; i++)
		n += snprintf(t + n, sizeof t - n, "%s%d", i ? "," : "", (int)g->saved[i]);
	n += snprintf(t + n, sizeof t - n, "\n");
	snprintf(path, sizeof path, ROOT "/jeux/%s/etat.txt", g->id);
	write_file(path, t, n);
}

Game *game_find(const char *id)
{
	for (int i = 0; i < game_count; i++)
		if (!strcmp(games[i].id, id))
			return games + i;
	return NULL;
}

/* ------------------------------------------------------------- pictures and boxes */

Tex *picture_open(const void *px, u32 size)
{
	const u16 *h = px;
	if (!px || size < 8 || memcmp(px, "WMPX", 4))
		return NULL;
	int w = h[2], n = h[3];
	if (w < 4 || n < 4 || w > 640 || n > 480 || (w & 3) || (n & 3) || size < 8u + w * n * 2)
		return NULL;
	Tex *t = calloc(1, sizeof *t);
	u16 *d = memalign(32, (w * n * 2 + 31) & ~31), *o = d;
	if (!t || !d) {
		free(t);
		free(d);
		return NULL;
	}
	const u16 *s = h + 4;
	for (int by = 0; by < n; by += 4)
		for (int bx = 0; bx < w; bx += 4)
			for (int y = by; y < by + 4; y++, o += 4)
				memcpy(o, s + y * w + bx, 8);
	DCFlushRange(d, (w * n * 2 + 31) & ~31);
	tex_init(t, d, w, n, GX_TF_RGB565);
	GX_InvalidateTexAll();
	return t;
}

void picture_free(Tex *t)
{
	if (t) {
		GX_DrawDone();
		free(t->data);
		free(t);
	}
}

#define CW 180
#define CH 336
static struct { char id[28]; Tex tex; bool ready; } covers[MAX_GAMES];
static int cover_count, wanted = -1;

void covers_forget(void)
{
	GX_DrawDone();
	for (int i = 0; i < cover_count; i++)
		free(covers[i].tex.data);
	cover_count = 0;
	wanted = -1;
}

static void outlined(const char *s, float x, float y, float w)
{
	Line l[4];
	const Font *f = &fonts[F28_800];
	int n = font_wrap(f, s, w, 0, true, l, 4);
	for (int i = 0; i < n; i++, y += 33) {
		float at = x + (w - l[i].w) / 2;
		for (int k = 0; k < 12; k++)
			font_line(f, l[i].s, l[i].n, at + wm_cos(k * 30) * 4, y + wm_sin(k * 30) * 4, 1, 0, 0x0B3B66FF);
		font_line(f, l[i].s, l[i].n, at, y, 1, 0, WM_WHITE);
	}
}

void covers_make(void)
{
	char path[96];
	u32 size;
	if (wanted < 0 || wanted >= cover_count)
		return;
	const Game *g = game_find(covers[wanted].id);
	if (!g)
		return;
	snprintf(path, sizeof path, ROOT "/jeux/%s/jaquette.px", g->id);
	void *px = read_file(path, &size);
	Tex *t = picture_open(px, size);
	free(px);
	video_canvas(CW, CH);
	if (t)
		draw_tex(t, 0, 0, UX(CW), CH, WM_WHITE);
	else {
		wm_gradient(0, 0, UX(CW), CH, 0x59C2F0FF, 0xCDF1FCFF);
		common_fit(P_COMMUN_I_PLATEFORME + (g->genre > 5 ? 5 : g->genre), UX(CW) / 2 - 60, 150, 120, 120, WM_WHITE);
	}
	if (!g->titled)
		outlined(g->name, 14, 46, UX(CW) - 28);
	covers[wanted].ready = video_canvas_keep(&covers[wanted].tex, CW, CH);
	picture_free(t);
	wanted = -1;
}

static const Tex *cover(const Game *g)
{
	for (int i = 0; i < cover_count; i++)
		if (!strcmp(covers[i].id, g->id)) {
			if (covers[i].ready)
				return &covers[i].tex;
			if (wanted < 0)
				wanted = i;
			return NULL;
		}
	if (cover_count < MAX_GAMES) {
		memset(&covers[cover_count], 0, sizeof covers[0]);
		strcpy(covers[cover_count++].id, g->id);
	}
	return NULL;
}

/* A picture turned around its upright middle, in slices so that it does not bend. r: from the centre. */
static void flap(const Tex *t, const RectF *r, float cx, float cy, float angle, u32 c)
{
	int n = fabsf(angle) < 1 ? 1 : 14;
	float co = wm_cos(angle), si = wm_sin(angle);
	draw_mode_tex();
	GX_LoadTexObj((GXTexObj *)&t->obj, GX_TEXMAP0);
	GX_Begin(GX_QUADS, GX_VTXFMT0, n * 4);
	for (int i = 0; i < n; i++)
		for (int k = 0; k < 4; k++) {
			float u = (i + (k == 1 || k == 2)) / (float)n, v = k >= 2, x = r->x + r->w * u, z = 700 / (700 + x * si);
			GX_Position3f32(cx + x * co * z, cy + (r->y + r->h * v) * z, 0);
			GX_Color1u32(c);
			GX_TexCoord2f32(u, v);
		}
	GX_End();
}

void cover_draw(const Game *g, float x, float y, float w, float h, float angle, bool ring)
{
	const Tex *t = cover(g);
	RectF b;
	const PieceDef *d = &PIECES_COMMUN[P_COMMUN_CADRE_JAQUETTE];
	const Picture *p = common_picture(P_COMMUN_CADRE_JAQUETTE, ring ? ST_FOCUS : ST_REST, &b);
	float kx = w / d->box.w, ky = h / d->box.h, cx = x + w / 2, cy = y + h / 2, m = 3.5f * kx;
	int light = 255 - (int)(fabsf(angle) * 1.1f);
	RectF frame = { b.x * kx - w / 2, b.y * ky - h / 2, b.w * kx, b.h * ky }, in = { m - w / 2, m - h / 2, w - 2 * m, h - 2 * m };
	if (t)
		flap(t, &in, cx, cy, angle, WM_RGBA(light, light, light, 255));
	else {
		RectF bb;
		const Picture *white = common_picture(P_COMMUN_BLANC, 0, &bb);
		flap(&white->tex, &in, cx, cy, angle, 0xA8DCF2FF);
	}
	flap(&p->tex, &frame, cx, cy, angle, WM_RGBA(light, light, light, 255));
}
