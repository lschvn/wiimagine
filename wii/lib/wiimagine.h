/* The Wiimagine game kit. One header, everything a small Wii game needs.
 *
 * A game is one C file with three functions:
 *
 *     void game_init(void);    once, at the start (and again when wm_restart() is called)
 *     void game_update(void);  60 times a second: read the pads, move things
 *     void game_draw(void);    once per picture: draw everything, back to front
 *
 * The screen is always 854 x 480, x to the right, y down, whatever the TV.
 * Angles are in degrees, clockwise on the screen. Colours are 0xRRGGBBAA.
 * HOME, the way back to Wiimagine, crashes and frozen games are handled for you.
 */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define WM_W 854
#define WM_H 480

/* ------------------------------------------------------------- the game */
void game_init(void);
void game_update(void);
void game_draw(void);

/** Seconds since the game started (stops while the game is paused). */
float wm_time(void);
/** Calls game_init() again after this update. Your variables are yours to reset. */
void wm_restart(void);
/** Names what is happening ("Deuxième tour"). Shown to the player if the game stops, so write it in
 *  the player's language, short. Call it at the big moments only. */
void wm_event(const char *what);
/** A number kept from one session to the next, for a best score or time. `slot` is 0 to 15. 0 at first. */
int wm_saved(int slot);
void wm_save(int slot, int value);

/* ------------------------------------------------------------- numbers */
/** A whole number from 0 to n - 1. */
int wm_rand(int n);
/** A number from a to b. */
float wm_randf(float a, float b);
float wm_clamp(float v, float lo, float hi);
float wm_lerp(float a, float b, float t);
/** Moves v towards target by at most step. */
float wm_approach(float v, float target, float step);
float wm_dist(float x1, float y1, float x2, float y2);
/** True when two boxes (corner, size) touch. */
bool wm_hit(float x1, float y1, float w1, float h1, float x2, float y2, float w2, float h2);
float wm_sin(float degrees);
float wm_cos(float degrees);

/* ------------------------------------------------------------- pads (0 to 3) */
enum {
	WM_A = 1, WM_B = 2, WM_1 = 4, WM_2 = 8, WM_PLUS = 16, WM_MINUS = 32,
	WM_UP = 64, WM_DOWN = 128, WM_LEFT = 256, WM_RIGHT = 512,
	WM_C = 1024, WM_Z = 2048, /* Nunchuk */
};
typedef struct {
	bool on;           /* a Wiimote is there */
	unsigned held;     /* buttons down now:  if (p->held & WM_B) */
	unsigned pressed;  /* went down in this update */
	unsigned released; /* went up in this update */
	float dx, dy;      /* direction, -1 to 1: D-pad or Nunchuk stick. dy < 0 is up */
	bool aim;          /* the Wiimote points at the screen */
	float x, y;        /* where it points, 0..854 and 0..480 (last known place when !aim) */
	float roll;        /* degrees: lean right > 0. Held sideways like a wheel, turning right > 0 */
	float pitch;       /* degrees: tip up > 0 */
	bool shake;        /* a sharp move just now */
	bool sideways;     /* set it to true to turn the D-pad and roll for a Wiimote held flat, NES style */
} wm_pad_t;
/** Pad 0 always answers. Pads without a Wiimote have on == false and no button down. */
wm_pad_t *wm_pad(int player);
void wm_rumble(int player, int milliseconds);

/* ------------------------------------------------------------- 2D drawing */
typedef unsigned int wm_color;
#define WM_RGB(r, g, b) (((wm_color)(r) << 24) | ((g) << 16) | ((b) << 8) | 255)
#define WM_RGBA(r, g, b, a) (((wm_color)(r) << 24) | ((g) << 16) | ((b) << 8) | (a))
#define WM_WHITE 0xFFFFFFFFu
#define WM_BLACK 0x000000FFu
/** The same colour with another opacity (0 to 1), and a mix of two colours. */
wm_color wm_alpha(wm_color c, float opacity);
wm_color wm_mix(wm_color a, wm_color b, float t);

void wm_clear(wm_color c);
/** Fills a box with a vertical gradient. */
void wm_gradient(float x, float y, float w, float h, wm_color top, wm_color bottom);
void wm_rect(float x, float y, float w, float h, wm_color c);
void wm_round(float x, float y, float w, float h, float radius, wm_color c);
void wm_circle(float x, float y, float radius, wm_color c);
void wm_oval(float x, float y, float rx, float ry, wm_color c);
void wm_ring(float x, float y, float radius, float thickness, wm_color c);
/** A slice of a disc, from angle a to b (0 = right, 90 = down). */
void wm_arc(float x, float y, float radius, float a, float b, wm_color c);
void wm_line(float x1, float y1, float x2, float y2, float thickness, wm_color c);
void wm_tri(float x1, float y1, float x2, float y2, float x3, float y3, wm_color c);
/** A convex shape: xy is x0, y0, x1, y1, ... for n points. */
void wm_poly(const float *xy, int n, wm_color c);
/** Everything drawn between push and pop is moved, then turned, then scaled. They can be nested (16 deep). */
void wm_push(float x, float y, float angle, float scale);
void wm_pop(void);

/* A picture drawn with letters, one string per row. Each letter picks a colour in `palette`,
 * a list of "letter, colour" pairs ended by 0. A space or a dot is see-through. At most 64 x 64.
 *     static const char *const HEART[] = { ".r.r.", "rrrrr", ".rrr.", "..r..", 0 };
 *     static const wm_color COLOURS[] = { 'r', 0xE04060FF, 0 };
 *     wm_sprite *heart = wm_sprite_make(HEART, COLOURS);       in game_init, once per picture */
typedef struct wm_sprite wm_sprite;
wm_sprite *wm_sprite_make(const char *const *rows, const wm_color *palette);
/** Draws it centred on x, y. `size` is the size of one dot. flip mirrors it left to right. */
void wm_sprite_draw(const wm_sprite *s, float x, float y, float size, float angle, bool flip);

/* Text, in UTF-8 with French accents. (x, y) is the top of the line: its left, its middle or its right. */
enum { WM_LEFT_ALIGN, WM_CENTER, WM_RIGHT_ALIGN };
void wm_text(float x, float y, float size, int align, wm_color c, const char *format, ...) __attribute__((format(printf, 6, 7)));
/** The same with an outline, for titles and for text over a busy picture. */
void wm_title(float x, float y, float size, int align, wm_color c, wm_color outline, const char *format, ...) __attribute__((format(printf, 7, 8)));
float wm_text_width(float size, const char *text);

/* ------------------------------------------------------------- 3D drawing
 * x to the right, y up, z towards you. Lit by a sun, with fog if you want some.
 * Draw the 3D world between wm_3d() and wm_2d(), then the score over it. */
void wm_3d(float eye_x, float eye_y, float eye_z, float at_x, float at_y, float at_z, float field_of_view);
void wm_2d(void);
void wm_sun(float dir_x, float dir_y, float dir_z, float ambient);
void wm_fog(float from, float to, wm_color c); /* from == to: no fog */
/** The next 3D shapes are placed at x, y, z, turned (yaw around y, then pitch, then roll), scaled. Nested with wm_pop3. */
void wm_push3(float x, float y, float z, float yaw, float pitch, float roll, float scale);
void wm_pop3(void);
void wm_box(float x, float y, float z, float w, float h, float d, wm_color c);          /* centred */
void wm_ball(float x, float y, float z, float rx, float ry, float rz, wm_color c);       /* centred, three radii */
void wm_cone(float x, float y, float z, float bottom_radius, float top_radius, float h, wm_color c); /* stands on y */
/** A flat four-sided piece of ground or wall, corners in turn. Both faces show. */
void wm_quad3(const float a[3], const float b[3], const float c3[3], const float d[3], wm_color c);
void wm_tri3(const float a[3], const float b[3], const float c3[3], wm_color c);
/** Where a 3D point falls on the screen. False when it is behind the camera. */
bool wm_project(float x, float y, float z, float *sx, float *sy);

/* ------------------------------------------------------------- sound */
enum { WM_SQUARE, WM_PULSE, WM_TRIANGLE, WM_SAW, WM_NOISE, WM_SINE };
/** One note: from `hz` to `hz_end` in `ms` milliseconds, volume 0 to 1. */
void wm_sound(int wave, float hz, float hz_end, int ms, float volume);
/** Ready-made sounds. */
enum { WM_SND_JUMP, WM_SND_COIN, WM_SND_HIT, WM_SND_BOOM, WM_SND_LASER, WM_SND_CLICK, WM_SND_WIN, WM_SND_LOSE, WM_SND_POWER, WM_SND_SPLASH };
void wm_play(int sound);
/* Looping music: up to 4 lines of notes played together, each a string.
 *   c d e f g a b   notes, + or - after one for a sharp or a flat, r a rest
 *   a number after  1 whole, 2 half, 4 quarter, 8, 16; a dot makes it half longer. "c8 d8 e4."
 *   o4              octave 4 from here, > one up, < one down
 *   @square @pulse @triangle @saw @noise @sine   the instrument    v0 to v9  the volume
 *     static const char *const TUNE[] = { "@square v5 o4 c8 e8 g8 >c8<", "@triangle v7 o2 c4 g4", 0 };
 *     wm_music(TUNE, 120);                                      120 quarter notes a minute; 0 stops it */
void wm_music(const char *const *lines, int tempo);
