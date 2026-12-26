#include <malloc.h>
#include <unistd.h>
#include "app.h"

#define DATA "sd:/apps/wiimagine/data/"
Font fonts[F_COUNT];
static Pack packs[S_COUNT];
static mutex_t lock;
static lwp_t loader = LWP_THREAD_NULL;
static volatile bool enough;

static bool load(int s)
{
	char path[80];
	u32 size;
	snprintf(path, sizeof path, DATA "%s.scr", SCREEN_FILES[s]);
	u8 *d = read_file(path, &size);
	if (!d || size < 8 || memcmp(d, "WMSC", 4)) {
		free(d);
		return false;
	}
	int n = *(u32 *)(d + 4);
	Picture *p = calloc(n, sizeof *p);
	if (!p) {
		free(d);
		return false;
	}
	DCFlushRange(d, size);
	for (int i = 0; i < n; i++) {
		const u16 *h = (u16 *)(d + 8 + i * 16);
		const u32 *l = (u32 *)(h + 4);
		if (l[1] >= size)
			break;
		tex_init(&p[i].tex, d + l[1], h[0], h[1], l[0]);
		p[i].x = h[2];
		p[i].y = h[3];
	}
	packs[s].count = n;
	packs[s].pic = p;
	return true;
}

const Pack *pack(int s)
{
	if (!packs[s].pic) {
		LWP_MutexLock(lock);
		if (!packs[s].pic)
			load(s);
		LWP_MutexUnlock(lock);
	}
	return packs + s;
}

bool packs_open(void)
{
	u32 size;
	LWP_MutexInit(&lock, false);
	void *f = read_file(DATA "letters.bin", &size);
	return f && fonts_open(f, fonts, F_COUNT) == F_COUNT && pack(S_COMMON)->pic && pack(S_TITLE)->pic;
}

static void *rest(void *arg)
{
	for (int i = 0; i < S_COUNT && !enough; i++) {
		pack(i);
		usleep(2000);
	}
	return NULL;
}

void packs_preload(void)
{
	LWP_CreateThread(&loader, rest, NULL, NULL, 16 * 1024, 30);
}

/* The console does not turn off in the middle of a read. */
void packs_stop(void)
{
	enough = true;
	if (loader != LWP_THREAD_NULL)
		LWP_JoinThread(loader, NULL);
	loader = LWP_THREAD_NULL;
}

static const Picture *common(int piece, int state)
{
	const PieceDef *d = &PIECES_COMMON[piece];
	int i = d->img[state] < 0 ? d->img[0] : d->img[state];
	return pack(S_COMMON)->pic + i;
}

void common_draw(int piece, int state, float x, float y)
{
	const Picture *p = common(piece, state);
	const RectF *b = &PIECES_COMMON[piece].box;
	draw_tex(&p->tex, x + UX(p->x) - b->x, y + p->y - b->y, UX(p->tex.w), p->tex.h, WM_WHITE);
}

void common_fit(int piece, float x, float y, float w, float h, u32 c)
{
	const Picture *p = common(piece, 0);
	const RectF *b = &PIECES_COMMON[piece].box;
	float kx = w / b->w, ky = h / b->h;
	draw_tex(&p->tex, x + (UX(p->x) - b->x) * kx, y + (p->y - b->y) * ky, UX(p->tex.w) * kx, p->tex.h * ky, c);
}

const Picture *common_picture(int piece, int state, RectF *r)
{
	const Picture *p = common(piece, state);
	const RectF *b = &PIECES_COMMON[piece].box;
	*r = (RectF){ UX(p->x) - b->x, p->y - b->y, UX(p->tex.w), p->tex.h };
	return p;
}

void common_stretch(int piece, int state, float x, float y, float w)
{
	const Picture *p = common(piece, state);
	const RectF *b = &PIECES_COMMON[piece].box;
	float left = UX(p->x) - b->x, over = UX(p->tex.w) - b->w, cap = b->h / 2 + 4;
	float px = x + left, py = y + p->y - b->y, pw = w + over, u = PX(cap) / p->tex.w;
	if (pw < cap * 2) {
		cap = pw / 2;
		u = PX(cap) / p->tex.w;
	}
	draw_mode_tex();
	GX_LoadTexObj((GXTexObj *)&p->tex.obj, GX_TEXMAP0);
	draw_quad(px, py, cap, p->tex.h, 0, 0, u, 1, WM_WHITE);
	draw_quad(px + cap, py, pw - cap * 2, p->tex.h, u, 0, 1 - u, 1, WM_WHITE);
	draw_quad(px + pw - cap, py, cap, p->tex.h, 1 - u, 0, 1, 1, WM_WHITE);
}
