/* The Wiimagine app on the Wii. */
#pragma once
#include "core.h"

/* ---- what tools/pack.mjs writes about the screens */
enum { ST_REST, ST_FOCUS, ST_ON, ST_ON_FOCUS, ST_OFF, ST_N };
typedef struct { RectF box; s16 img[ST_N]; } PieceDef;
typedef struct { RectF box; u8 font; u32 color; float line, spacing; u8 align, middle, nowrap; } TextDef;
#include "screens.h"

/* ---- pack.c: textures on the SD card, one file per screen, kept once read */
typedef struct { Tex tex; s16 x, y; } Picture;
typedef struct { Picture *pic; int count; } Pack;
extern Font fonts[F_COUNT];
bool packs_open(void);          /* letters and shared pictures; false: the files are not there */
const Pack *pack(int screen);
void packs_stop(void);
void packs_preload(void);       /* the others, in the background */
/* Shared pictures (screen "common"), by piece and state. */
void common_draw(int piece, int state, float x, float y);                    /* at its size; x, y = its box */
void common_fit(int piece, float x, float y, float w, float h, u32 rgba);    /* the whole picture in a box */
const Picture *common_picture(int piece, int state, RectF *box); /* box: where the picture sits, for a piece at 0, 0 */
void common_stretch(int piece, int state, float x, float y, float w);        /* rounded ends kept, middle stretched */

/* ---- ui.c */
typedef struct {
	int screen;
	void (*enter)(void);
	void (*update)(void);
	void (*draw)(void);         /* over the pieces */
	void (*click)(int piece, int pad);
	void (*back)(void);         /* B */
} Screen;
extern bool on[64], off[64], hidden[64]; /* the pieces of the current screen */
extern int focus[4];            /* the piece each player points at, or -1 */
extern u32 now;                 /* pictures since the start */
void go(const Screen *s);
const Screen *here(void);
void ui_update(void);
void ui_draw(void);
void ui_cursor(void);
bool ui_modal(void);
/* A question over the current screen. yes/no: labels ("no" may be NULL). */
void ask(const char *title, const char *text, const char *no, const char *yes, void (*done)(bool yes));
void text_def(const TextDef *t, u32 color, const char *format, ...) __attribute__((format(printf, 3, 4)));
#define TEXT(SCREEN, NAME, ...) text_def(&TEXTS_##SCREEN[T_##SCREEN##_##NAME], 0, __VA_ARGS__)
#define TEXTC(SCREEN, NAME, C, ...) text_def(&TEXTS_##SCREEN[T_##SCREEN##_##NAME], C, __VA_ARGS__)
#define ZONE(SCREEN, NAME) (&ZONES_##SCREEN[Z_##SCREEN##_##NAME])
void write_at(int font, float x, float y, int align, u32 color, const char *s); /* y: top of a line of the font */
float width_of(int font, const char *s);
void seeds_drift(int count, bool blue);
void seeds_blow(float x, float y, int count);
void slider(const RectF *z, float value, bool focused);
bool slider_hit(const RectF *z, int *step); /* a player holds A on it */
bool pointing(const RectF *z, int *pad);
void toggle(const RectF *z, bool yes, bool focused);
void thump(int pad);

/* ---- store.c: settings and games on the SD card */
#define ROOT "sd:/wiimagine"
typedef struct { int n; char note[64]; u32 size, crc; } Version;
typedef struct {
	char id[28], name[52], idea[260], date[12];
	int genre, mood, players;
	bool disc, titled;          /* made from a disc game; the box art already shows the name */
	int versions, current;      /* index of the chosen one */
	Version version[12];
	s32 saved[16];
} Game;
#define MAX_GAMES 64
extern Game games[MAX_GAMES];
extern int game_count;
typedef struct { char pc_id[24], token[40], pc_ip[20], wii_id[20], backup[12]; int pc_port, scale; bool rumble; char playing[28]; } Settings;
extern Settings settings;
void store_open(void);
void settings_save(void);
void games_load(void);
void game_save_state(const Game *g);
Game *game_find(const char *id);
void *read_file(const char *path, u32 *size);
bool write_file(const char *path, const void *data, u32 size);
void covers_make(void);             /* at most one box per picture, before anything is drawn */
void covers_forget(void);
Tex *picture_open(const void *px, u32 size); /* a "WMPX" file as a texture */
void picture_free(Tex *t);
void cover_draw(const Game *g, float x, float y, float w, float h, float angle, bool ring);
const char *field(const char *text, const char *key, char *out, int size); /* "key=value" lines; NULL if absent */
int field_int(const char *text, const char *key, int fallback);
const char *day_text(const char *iso, char *out, int size); /* 2026-12-23 -> December 23 */
extern const char *const GENRES[7], *const MOODS[6], *const GENRE_NAMES[7], *const MOOD_NAMES[6];
int index_of(const char *const *list, int n, const char *s);

/* ---- net.c */
enum { LINK_NONE, LINK_ALONE, LINK_PAIRING, LINK_SEARCHING, LINK_OK };
extern volatile int link_state;     /* no network, no PC known, showing a code, PC known but silent, linked */
extern volatile bool games_changed; /* new games were written on the SD card */
extern char pair_code[5];
enum { ASK_STATE = 1, ASK_CREATE, ASK_PHONE, ASK_DISCS, ASK_BACKUP, ASK_PICTURE, ASK_GAMES, ASK_CLOSE_PHONE };
typedef struct { int what; int status; char *body; u32 size; } Reply; /* free the body */
void net_start(void);
void net_stop(void);
void net_pair(bool wanted);
void net_ask(int what, const char *method, const char *path, const char *body);
bool net_reply(Reply *r);
void net_fast(bool fast);           /* asks for news every second instead of every four */

/* ---- sha256.c */
void hmac_hex(const char *key, const char *text, char out[65]);
u32 crc32_of(u32 crc, const void *data, u32 size);

/* ---- typing.c */
void typing_open(char *buffer, int max);
void typing_update(void);
void typing_draw(const char *placeholder);
bool keyboard_plugged(void);
void keyboard_poll(void);        /* outside of the writing screen: only notices the plug */
void keyboard_start(void);
void keyboard_stop(void);

/* ---- main.c */
void shut_down(void);           /* sound, network, keyboard, Wiimotes: before leaving for good */

/* ---- screens.c */
extern const Screen TITLE, HOME_SCREEN, CRASHED;
void app_news(const Reply *r);
void app_tick(void);
void play(Game *g, int version);
extern Game *chosen;
