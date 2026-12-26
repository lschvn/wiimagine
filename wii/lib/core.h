/* What the game kit and the Wiimagine app share. Games only see wiimagine.h. */
#pragma once
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include "wiimagine.h"

typedef struct { float x, y, w, h; } RectF;

/* ---- video.c */
#define PX(x) ((x) * (640.0f / 854.0f)) /* screen units to TV pixels, across */
#define UX(x) ((x) * (854.0f / 640.0f)) /* TV pixels to screen units */
void video_init(void);
void video_scale(int percent);  /* the size of the picture on the TV, 80 to 100 */
void video_begin(void);
void video_end(void);
void video_fade(float black);   /* 0 normal, 1 black: drawn over the next pictures */
bool video_is_wide(void);
extern bool video_fast;         /* no wait for the TV: test runs only */
extern u32 video_frames;
bool video_shot(const char *path); /* writes what is on screen: "WMPX", w, h, RGB565 */

/* ---- draw.c */
typedef struct { GXTexObj obj; u16 w, h; void *data; } Tex;
void draw_mode_flat(void);
void draw_mode_tex(void);
void draw_mode_mask(void);      /* the texture is a stencil for the colour: letters */
void draw_reset(void);          /* back to 2D, no transform */
void draw_quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 rgba);
void draw_tex(const Tex *t, float x, float y, float w, float h, u32 rgba);
void draw_matrix_top(Mtx out);
void tex_init(Tex *t, void *data, int w, int h, int format);

void video_canvas(int w, int h);
bool video_canvas_keep(Tex *t, int w, int h);

/* ---- text.c */
typedef struct { u16 code, x, y, advance; u8 w, h; s8 dx, dy; } Glyph;
typedef struct { u16 size, weight, up, down, space, w, h, count; u32 glyphs, texture; u32 pad[2]; } FontHead;
typedef struct { const FontHead *head; const Glyph *glyph; Tex tex; u8 ascii[96]; } Font;
int fonts_open(void *file, Font *out, int max);
u32 utf8_next(const char **s);
float font_width(const Font *f, const char *s, int bytes, float spacing);
/* Draws one line; y is its baseline. Returns the x after the last letter. */
float font_line(const Font *f, const char *s, int bytes, float x, float baseline, float scale, float spacing, u32 rgba);
/* Cuts into lines that fit; returns how many. balance: lines of about the same length. */
typedef struct { const char *s; int n; float w; } Line;
int font_wrap(const Font *f, const char *s, float width, float spacing, bool balance, Line *out, int max);

/* ---- pad.c */
void pad_init(void);
void pad_update(void);
void pad_stop(void);
bool pad_home(void);
extern int pad_power;           /* 1: the console's power button, 2: a Wiimote's */
extern bool pad_rumble_on;
struct ir_t;

/* ---- audio.c */
void audio_init(void);
void audio_stop(void);
void audio_pause(bool on);

/* ---- home.c: the memory that outlives a game, and the way back */
#define HOME_BASE 0x92F00000u
#define HOME_DOL (HOME_BASE + 0x8000u)
#define HOME_DOL_MAX (0x93300000u - HOME_DOL)
#define HOME_MAGIC 0x574D3031u /* "WM01" */
enum { END_NONE, END_HOME, END_CRASH, END_FROZEN };
typedef struct {
	u32 magic;
	u32 home_size;              /* the Wiimagine program, at HOME_DOL */
	u32 end;                    /* how the last game ended */
	u32 played_ms;
	u32 exception, pc, lr, sp, dar;
	u32 trace[16];
	u32 log_count;              /* events, the last 32 */
	struct { u32 ms; char text[92]; } log[32];
	s32 saved[16];
	s32 scale, rumble;          /* the player's settings, handed to the game */
	char game[32];
	u32 stub_kept;
	u8 stub[0x1800];            /* the Homebrew Channel's own way back */
} Home;
#define HOME ((Home *)HOME_BASE)
bool home_present(void);        /* this program was started by Wiimagine */
void home_guard(void);          /* catches crashes and frozen games from now on */
void home_leave(u32 end) __attribute__((noreturn));
void home_flush(void);
/* App side: keeps `self` for the way back, then starts `dol`. Returns only if a file is not a program. */
bool home_launch(void *dol, u32 size, const void *self, u32 self_size);
bool dol_ok(const void *dol, u32 size);
void home_restore_stub(void);

/* ---- bench.c: plays the game alone and takes pictures, on the PC */
void bench_start(void);
bool bench_open(const char *script);
extern bool bench_on, bench_home;
void bench_pads(wm_pad_t *pads);
void bench_frame(void);         /* after each picture */
bool bench_skip(void);          /* true: no need to draw this one */
void bench_event(const char *what);
void bench_closing(void);
