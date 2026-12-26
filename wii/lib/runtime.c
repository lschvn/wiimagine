/* The loop around a game: time, pads, HOME, text and the reminder that HOME goes back to Wiimagine. */
#include "core.h"

extern u8 lettres_jeu_bin[];
static Font fonts[2];
static u64 ticks;             /* updates done, 60 a second */
static bool again;

float wm_time(void) { return ticks / 60.0f; }
void wm_restart(void) { again = true; }

/* ------------------------------------------------------------- text of any size */

static const Font *pick(float size) { return &fonts[size > 26]; }

static void words(float x, float y, float size, int align, wm_color c, wm_color line, const char *format, va_list args)
{
	char s[400];
	vsnprintf(s, sizeof s, format, args);
	const Font *f = pick(size);
	float k = size / f->head->size, w = font_width(f, s, -1, 0) * k, base = y + f->head->up / 64.0f * k;
	if (align == WM_CENTER) x -= w / 2;
	if (align == WM_RIGHT_ALIGN) x -= w;
	if (line & 255) {
		float e = wm_clamp(size * .09f, 1.5f, 5);
		for (int i = 0; i < 8; i++)
			font_line(f, s, -1, x + wm_cos(i * 45) * e, base + wm_sin(i * 45) * e, k, 0, line);
	}
	font_line(f, s, -1, x, base, k, 0, c);
}

void wm_text(float x, float y, float size, int align, wm_color c, const char *format, ...)
{
	va_list a;
	va_start(a, format);
	words(x, y, size, align, c, 0, format, a);
	va_end(a);
}

void wm_title(float x, float y, float size, int align, wm_color c, wm_color line, const char *format, ...)
{
	va_list a;
	va_start(a, format);
	words(x, y, size, align, c, line, format, a);
	va_end(a);
}

float wm_text_width(float size, const char *text)
{
	const Font *f = pick(size);
	return font_width(f, text, -1, 0) * size / f->head->size;
}

/* ------------------------------------------------------------- the HOME reminder */

static void reminder(float age)
{
	float in = wm_clamp(age * 3, 0, 1) * wm_clamp((6 - age) * 3, 0, 1);
	if (in <= 0)
		return;
	const char *s = home_present() ? "HOME : revenir à Wiimagine" : "HOME : quitter";
	float w = wm_text_width(18, s) + 76, x = (WM_W - w) / 2, y = 402 + (1 - in) * 90;
	wm_round(x, y, w, 48, 24, WM_RGBA(255, 255, 255, 90));
	wm_round(x + 2, y + 2, w - 4, 44, 22, WM_RGBA(11, 55, 98, 240));
	wm_circle(x + 25, y + 24, 18, WM_WHITE);
	wm_circle(x + 25, y + 24, 16, WM_RGB(31, 160, 226));
	wm_poly((float[]){ x + 25, y + 13, x + 36, y + 23, x + 14, y + 23 }, 3, WM_WHITE);
	wm_rect(x + 18, y + 22, 5, 10, WM_WHITE);
	wm_rect(x + 27, y + 22, 5, 10, WM_WHITE);
	wm_rect(x + 18, y + 22, 14, 4, WM_WHITE);
	wm_text(x + 54, y + 24 - 12, 18, WM_LEFT_ALIGN, WM_WHITE, "%s", s);
}

int main(void)
{
	video_init();
	bench_start();
	bool back = home_present();
	home_guard();
	audio_init();
	pad_init();
	fonts_open(lettres_jeu_bin, fonts, 2);
	if (back) {
		video_scale(HOME->scale);
		pad_rumble_on = HOME->rumble;
	}
	srand(bench_on ? 7 : (unsigned)gettime());
	game_init();
	u64 before = gettime();
	double owed = 0;
	int leaving = 0;
	while (1) {
		u64 now = gettime();
		owed += ticks_to_microsecs(now - before) * 60 / 1e6;
		before = now;
		/* A slow moment slows the game down rather than making it jump. */
		int steps = bench_on ? 1 : owed > 3 ? 3 : (int)owed;
		if (owed > 3)
			owed = 3;
		owed -= steps;
		for (int i = 0; i < steps; i++) {
			if (i == 0)
				pad_update();
			else
				for (int k = 0; k < 4; k++) {
					wm_pad(k)->pressed = wm_pad(k)->released = 0;
					wm_pad(k)->shake = false;
				}
			if (!leaving && (pad_home() || pad_power))
				leaving = 1;
			if (!leaving) {
				game_update();
				ticks++;
			}
			if (again) {
				again = false;
				game_init();
			}
		}
		if (!leaving && bench_skip())
			continue;
		video_begin();
		game_draw();
		draw_reset();
		reminder(ticks / 60.0f);
		if (leaving)
			video_fade(leaving++ / 12.0f);
		bench_frame();
		video_end();
		if (leaving > 13) {
			if (pad_power && !home_present())
				SYS_ResetSystem(SYS_POWEROFF, 0, 0);
			home_leave(END_HOME);
		}
	}
}
