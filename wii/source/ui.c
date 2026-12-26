/* Pointing, pressing and drawing the pieces of a screen; the question box; the seeds in the wind. */
#include "app.h"

bool on[64], off[64], hidden[64];
int focus[4] = { -1, -1, -1, -1 };
u32 now;
static const Screen *screen, *next;
static int change;              /* pictures into the change of screen */
static u8 pressed[64];
static bool by_cross;           /* the D-pad chose the piece, not the pointer */
static float px[4], py[4], lean[4];
static int seen[4];

/* The question */
static char q_title[64], q_text[260], q_yes[40], q_no[40];
static void (*q_done)(bool);
static bool q_open;
static float q_in;

const Screen *here(void) { return next ? next : screen; }
bool ui_modal(void) { return q_open; }

void go(const Screen *s)
{
	if (!screen) {
		screen = s;
		s->enter();
		return;
	}
	next = s;
	change = 0;
}

void thump(int pad) { wm_rumble(pad, 60); }

/* ------------------------------------------------------------- text */

float width_of(int font, const char *s) { return font_width(&fonts[font], s, -1, 0); }

void write_at(int font, float x, float y, int align, u32 c, const char *s)
{
	const Font *f = &fonts[font];
	float w = font_width(f, s, -1, 0);
	font_line(f, s, -1, align == 1 ? x - w / 2 : align == 2 ? x - w : x, y + f->head->up / 64.0f, 1, 0, c);
}

void text_def(const TextDef *t, u32 color, const char *format, ...)
{
	char s[520];
	Line l[10];
	va_list a;
	va_start(a, format);
	vsnprintf(s, sizeof s, format, a);
	va_end(a);
	const Font *f = &fonts[t->font];
	u32 c = color ? color : t->color;
	int n;
	if (t->nowrap) {
		n = 1;
		l[0] = (Line){ s, (int)strlen(s), font_width(f, s, -1, t->spacing) };
		if (l[0].w > t->box.w) {
			/* Too long: cut at a letter, and say so. */
			float room = t->box.w - font_width(f, "…", -1, 0);
			const char *p = s;
			while (*p) {
				const char *q = p;
				utf8_next(&q);
				if (font_width(f, s, q - s, t->spacing) > room)
					break;
				p = q;
			}
			strcpy(s + (p - s), "…");
			l[0].n = strlen(s);
			l[0].w = font_width(f, s, -1, t->spacing);
		}
	} else {
		n = font_wrap(f, s, t->box.w + 1, t->spacing, t->align == 1, l, 10);
		int most = (int)((t->box.h + 3) / t->line);
		if (most < 1)
			most = 1;
		if (n > most && t->box.h > t->line * 1.5f)
			n = most;
	}
	float up = f->head->up / 64.0f, down = f->head->down / 64.0f;
	float y = t->box.y + (t->middle ? (t->box.h - n * t->line) / 2 : 0) + (t->line - up - down) / 2 + up;
	for (int i = 0; i < n; i++, y += t->line) {
		float x = t->box.x + (t->align == 1 ? (t->box.w - l[i].w) / 2 : t->align == 2 ? t->box.w - l[i].w : 0);
		font_line(f, l[i].s, l[i].n, x, y, 1, t->spacing, c);
	}
}

/* ------------------------------------------------------------- pieces */

static int pieces_of(int s) { return SCREEN_PIECES[s].n; }
static bool can(int s, int i)
{
	if (s == S_QR && i == P_QR_FRAME)
		return false;
	return s == S_DIALOG ? i != P_DIALOG_FRAME && !(i == P_DIALOG_NO && !q_no[0]) : !hidden[i] && !off[i];
}

static int under(int s, float x, float y)
{
	for (int i = pieces_of(s) - 1; i >= 0; i--) {
		const RectF *b = &SCREEN_PIECES[s].p[i].box;
		if (can(s, i) && x >= b->x - 4 && x < b->x + b->w + 4 && y >= b->y - 4 && y < b->y + b->h + 4)
			return i;
	}
	return -1;
}

/* Without a pointer, the cross jumps to the nearest piece that way. */
static int beside(int s, int from, float dx, float dy)
{
	const PieceDef *p = SCREEN_PIECES[s].p;
	if (from < 0 || !can(s, from)) {
		for (int i = 0; i < pieces_of(s); i++)
			if (can(s, i))
				return i;
		return -1;
	}
	float x = p[from].box.x + p[from].box.w / 2, y = p[from].box.y + p[from].box.h / 2, best = 1e9f;
	int r = from;
	for (int i = 0; i < pieces_of(s); i++) {
		if (i == from || !can(s, i))
			continue;
		float ex = p[i].box.x + p[i].box.w / 2 - x, ey = p[i].box.y + p[i].box.h / 2 - y, along = ex * dx + ey * dy, across = fabsf(ex * dy) + fabsf(ey * dx);
		if (along < 8)
			continue;
		float d = along + across * 2.5f;
		if (d < best) {
			best = d;
			r = i;
		}
	}
	return r;
}

bool pointing(const RectF *z, int *pad)
{
	for (int i = 0; i < 4; i++) {
		wm_pad_t *p = wm_pad(i);
		if (p->on && p->aim && p->x >= z->x && p->x < z->x + z->w && p->y >= z->y && p->y < z->y + z->h) {
			if (pad)
				*pad = i;
			return true;
		}
	}
	return false;
}

static void answer(bool yes)
{
	void (*f)(bool) = q_done;
	q_open = false;
	q_done = NULL;
	if (f)
		f(yes);
}

void ask(const char *title, const char *text, const char *no, const char *yes, void (*done)(bool))
{
	snprintf(q_title, sizeof q_title, "%s", title);
	snprintf(q_text, sizeof q_text, "%s", text);
	snprintf(q_no, sizeof q_no, "%s", no ? no : "");
	snprintf(q_yes, sizeof q_yes, "%s", yes);
	q_done = done;
	q_open = true;
	q_in = 0;
	pack(S_DIALOG);
	for (int i = 0; i < 4; i++)
		focus[i] = -1;
}

void ui_update(void)
{
	now++;
	for (int i = 0; i < 64; i++)
		if (pressed[i])
			pressed[i]--;
	if (next && ++change == 6) {
		screen = next;
		next = NULL;
		memset(on, 0, sizeof on);
		memset(off, 0, sizeof off);
		memset(hidden, 0, sizeof hidden);
		memset(pressed, 0, sizeof pressed);
		for (int i = 0; i < 4; i++)
			focus[i] = -1;
		pack(screen->screen);
		screen->enter();
	}
	if (q_open)
		q_in = wm_approach(q_in, 1, .14f);
	if (next)
		return;
	if (change)
		change = change > 14 ? 0 : change + 1;
	int s = q_open ? S_DIALOG : screen->screen;
	for (int k = 0; k < 4; k++) {
		wm_pad_t *p = wm_pad(k);
		int was = focus[k];
		if (!p->on) {
			focus[k] = -1;
			continue;
		}
		if (p->aim) {
			by_cross = false;
			focus[k] = under(s, p->x, p->y);
		} else if (k == 0) {
			if (p->pressed & (WM_UP | WM_DOWN | WM_LEFT | WM_RIGHT)) {
				focus[0] = beside(s, focus[0], ((p->pressed & WM_RIGHT) != 0) - ((p->pressed & WM_LEFT) != 0), ((p->pressed & WM_DOWN) != 0) - ((p->pressed & WM_UP) != 0));
				by_cross = true;
			} else if (!by_cross)
				focus[0] = -1;
		} else
			focus[k] = -1;
		if (focus[k] >= 0 && focus[k] != was) {
			wm_rumble(k, 34);
			wm_sound(WM_SINE, 1180, 1240, 26, .12f);
		}
	}
	for (int k = 0; k < 4; k++) {
		wm_pad_t *p = wm_pad(k);
		if ((p->pressed & WM_A) && focus[k] >= 0) {
			int f = focus[k];
			wm_sound(WM_SINE, 720, 980, 90, .3f);
			thump(k);
			if (q_open)
				answer(f == P_DIALOG_YES);
			else {
				pressed[f] = 8;
				screen->click(f, k);
			}
			return;
		}
		if (p->pressed & WM_B) {
			if (q_open) {
				answer(false);
				return;
			}
			if (screen->back) {
				wm_sound(WM_SINE, 700, 480, 80, .25f);
				screen->back();
				return;
			}
		}
	}
	if (!q_open && screen->update)
		screen->update();
}

static void draw_pieces(int s, float dy)
{
	const Pack *k = pack(s);
	if (!k->pic)
		return;
	for (int i = 0; i < pieces_of(s); i++) {
		const PieceDef *d = &SCREEN_PIECES[s].p[i];
		if (s == S_DIALOG ? (i == P_DIALOG_NO && !q_no[0]) : hidden[i])
			continue;
		bool f = false;
		for (int j = 0; j < 4; j++)
			f |= focus[j] == i && (s == S_DIALOG) == q_open;
		int st = s != S_DIALOG && off[i] ? ST_OFF : s != S_DIALOG && on[i] ? (f ? ST_ON_FOCUS : ST_ON) : f ? ST_FOCUS : ST_REST;
		if (d->img[st] < 0)
			st = ST_REST;
		const Picture *p = k->pic + d->img[st];
		draw_tex(&p->tex, UX(p->x), p->y + dy + (s != S_DIALOG && pressed[i] ? 2 : 0), UX(p->tex.w), p->tex.h, WM_WHITE);
	}
}

void ui_draw(void)
{
	int s = screen->screen;
	const Pack *k = pack(s == S_QR ? S_IDEA : s);
	if (k->pic)
		draw_tex(&k->pic[0].tex, 0, 0, WM_W, WM_H, WM_WHITE);
	if (s == S_QR)
		wm_rect(0, 0, WM_W, WM_H, WM_RGBA(6, 50, 90, 130));
	draw_pieces(s, 0);
	if (screen->draw)
		screen->draw();
	if (q_open) {
		wm_rect(0, 0, WM_W, WM_H, WM_RGBA(6, 50, 90, (int)(130 * q_in)));
		float dy = (1 - q_in) * (1 - q_in) * 40;
		draw_pieces(S_DIALOG, dy);
		if (q_in > .7f) {
			TEXT(DIALOG, TITLE, "%s", q_title);
			TEXT(DIALOG, SAY, "%s", q_text);
			TEXT(DIALOG, YES, "%s", q_yes);
			if (q_no[0])
				TEXT(DIALOG, NO, "%s", q_no);
		}
	}
	float dark = next ? change / 6.0f : change ? 1 - (change - 6) / 9.0f : 0;
	if (dark > 0)
		wm_rect(0, 0, WM_W, WM_H, WM_RGBA(11, 59, 102, (int)(wm_clamp(dark, 0, 1) * 255)));
}

void ui_cursor(void)
{
	for (int i = 3; i >= 0; i--) {
		wm_pad_t *p = wm_pad(i);
		if (!p->on)
			continue;
		seen[i] = p->aim ? 30 : seen[i] > 0 ? seen[i] - 1 : 0;
		if (!seen[i])
			continue;
		px[i] = p->x;
		py[i] = p->y;
		/* The drop leans with the wrist. */
		lean[i] = wm_lerp(lean[i], wm_clamp(p->roll, -60, 60) * .6f, .25f);
		wm_push(px[i], py[i], lean[i], p->held & WM_A ? .9f : 1);
		common_fit(P_COMMON_DROP1 + i, -3, -3, 52, 52, WM_RGBA(255, 255, 255, seen[i] * 255 / 30));
		wm_pop();
	}
}

/* ------------------------------------------------------------- small controls */

void slider(const RectF *z, float v, bool focused)
{
	float y = z->y + 10, travel = z->w - 34, at = z->x + 17 + travel * v;
	common_stretch(P_COMMON_RAIL_EMPTY, 0, z->x, y, z->w);
	if (at - z->x > 16)
		common_stretch(P_COMMON_RAIL_FULL, 0, z->x, y, at - z->x);
	for (int i = 0; i < 5; i++)
		common_draw(P_COMMON_NOTCH, 0, z->x + 17 + travel * i / 4 - 4.5f, y + 2.5f);
	common_draw(P_COMMON_KNOB, focused ? ST_FOCUS : ST_REST, at - 17, z->y);
}

bool slider_hit(const RectF *z, int *step)
{
	RectF wide = { z->x - 14, z->y - 10, z->w + 28, z->h + 34 };
	int k;
	if (!pointing(&wide, &k) || !(wm_pad(k)->held & WM_A))
		return false;
	int s = (int)(wm_clamp((wm_pad(k)->x - z->x - 17) / (z->w - 34), 0, 1) * 4 + .5f);
	if (s != *step) {
		*step = s;
		wm_sound(WM_SINE, 600 + s * 120, 640 + s * 120, 40, .2f);
		wm_rumble(k, 34);
	}
	return true;
}

void toggle(const RectF *z, bool yes, bool focused)
{
	common_draw(yes ? P_COMMON_TOGGLE_YES : P_COMMON_TOGGLE_NO, focused ? ST_FOCUS : ST_REST, z->x, z->y);
}

/* ------------------------------------------------------------- seeds */

typedef struct { float x, y, vx, vy, spin, angle, size; int kind; float life; } Seed;
static Seed blown[60];

static void seed(int kind, float x, float y, float h, float angle, float alpha)
{
	const RectF *b = &PIECES_COMMON[P_COMMON_SEED0 + kind].box;
	float k = h / b->h;
	wm_push(x, y, angle, 1);
	common_fit(P_COMMON_SEED0 + kind, -b->w * k / 2, -h / 2, b->w * k, h, WM_RGBA(255, 255, 255, (int)(wm_clamp(alpha, 0, 1) * 255)));
	wm_pop();
}

void seeds_drift(int count, bool blue)
{
	for (int i = 0; i < count; i++) {
		float a = i * 2.399f, t = now / 60.0f + i * 7.3f, size = 30 + (i * 37 % 20);
		float x = fmodf(i * 173.0f + t * (9 + i % 4 * 3), WM_W + 120) - 60;
		float y = 60 + (i * 97 % 250) + sinf(t * .7f + a) * 14;
		seed((blue ? 3 : 0) + i % 3, x, y, size, 34 + sinf(t * .5f + a) * 16, .95f);
	}
	for (int i = 0; i < 60; i++) {
		Seed *s = blown + i;
		if (s->life <= 0)
			continue;
		s->life -= 1 / 200.0f;
		s->x += s->vx;
		s->y += s->vy + sinf(now * .06f + i) * .4f;
		s->vx *= .995f;
		s->angle += s->spin;
		seed(s->kind, s->x, s->y, s->size, s->angle, s->life * 3);
	}
}

void seeds_blow(float x, float y, int count)
{
	for (int i = 0; i < 60 && count > 0; i++) {
		if (blown[i].life > 0)
			continue;
		float a = wm_randf(-60, 40);
		blown[i] = (Seed){ x + wm_randf(-40, 40), y + wm_randf(-50, 50), wm_cos(a) * wm_randf(2, 6), wm_sin(a) * wm_randf(1, 3) - .6f, wm_randf(-.6f, .6f), wm_randf(20, 80), wm_randf(26, 46), wm_rand(3), 1 };
		count--;
	}
	wm_sound(WM_NOISE, 1200, 5200, 900, .25f);
}
