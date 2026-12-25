/* Wiimotes and Nunchuks, turned into something a game can read in one line. */
#include <ogc/conf.h>
#include <wiiuse/wpad.h>
#include "core.h"

static wm_pad_t pads[4];
static int rumble[4];
static float jolt[4];
static bool home;
int pad_power;
bool pad_rumble_on = true;

static void console_power(void) { pad_power = 1; }
static void mote_power(s32 chan) { pad_power = 2; }

void pad_init(void)
{
	SYS_SetPowerCallback(console_power);
	WPAD_Init();
	WPAD_SetPowerButtonCallback(mote_power);
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);
	WPAD_SetVRes(WPAD_CHAN_ALL, 640, 480);
	WPAD_SetIdleTimeout(300);
	for (int i = 0; i < 4; i++) {
		pads[i].x = WM_W / 2;
		pads[i].y = WM_H / 2;
	}
}

void pad_stop(void)
{
	for (int i = 0; i < 4; i++)
		WPAD_Rumble(i, 0);
	WPAD_Shutdown();
}

bool pad_home(void) { return home; }

wm_pad_t *wm_pad(int i) { return &pads[i < 0 || i > 3 ? 0 : i]; }

void wm_rumble(int i, int ms)
{
	if (i >= 0 && i < 4 && pad_rumble_on)
		rumble[i] = (ms + 16) / 17;
}

static unsigned buttons(u32 b, bool flat, bool nunchuk)
{
	static const struct { u32 from; unsigned to; } MAP[] = {
		{ WPAD_BUTTON_A, WM_A }, { WPAD_BUTTON_B, WM_B }, { WPAD_BUTTON_1, WM_1 }, { WPAD_BUTTON_2, WM_2 },
		{ WPAD_BUTTON_PLUS, WM_PLUS }, { WPAD_BUTTON_MINUS, WM_MINUS },
	};
	static const unsigned UPRIGHT[] = { WM_UP, WM_DOWN, WM_LEFT, WM_RIGHT }, SIDEWAYS[] = { WM_LEFT, WM_RIGHT, WM_DOWN, WM_UP };
	static const u32 D[] = { WPAD_BUTTON_UP, WPAD_BUTTON_DOWN, WPAD_BUTTON_LEFT, WPAD_BUTTON_RIGHT };
	unsigned r = 0;
	for (int i = 0; i < 6; i++)
		if (b & MAP[i].from)
			r |= MAP[i].to;
	for (int i = 0; i < 4; i++)
		if (b & D[i])
			r |= (flat ? SIDEWAYS : UPRIGHT)[i];
	if (nunchuk) {
		if (b & WPAD_NUNCHUK_BUTTON_C) r |= WM_C;
		if (b & WPAD_NUNCHUK_BUTTON_Z) r |= WM_Z;
	}
	return r;
}

void pad_update(void)
{
	home = false;
	WPAD_ScanPads();
	for (int i = 0; i < 4; i++) {
		wm_pad_t *p = pads + i;
		u32 type, was = p->held;
		s32 err = WPAD_Probe(i, &type);
		WPADData *d = WPAD_Data(i);
		p->on = err == WPAD_ERR_NONE || err == WPAD_ERR_TRANSFER;
		p->shake = false;
		if (!p->on || !d || err == WPAD_ERR_TRANSFER) {
			if (!p->on) {
				p->held = p->pressed = p->released = 0;
				p->dx = p->dy = 0;
				p->aim = false;
			}
			continue;
		}
		bool nunchuk = d->exp.type == WPAD_EXP_NUNCHUK;
		p->held = buttons(d->btns_h, p->sideways, nunchuk);
		p->pressed = p->held & ~was;
		p->released = was & ~p->held;
		if (WPAD_ButtonsDown(i) & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME))
			home = true;
		p->dx = ((p->held & WM_RIGHT) != 0) - ((p->held & WM_LEFT) != 0);
		p->dy = ((p->held & WM_DOWN) != 0) - ((p->held & WM_UP) != 0);
		if (nunchuk) {
			float m = wm_clamp(d->exp.nunchuk.js.mag, 0, 1), a = d->exp.nunchuk.js.ang;
			if (m > .2f) {
				m = (m - .2f) / .8f;
				p->dx = wm_sin(a) * m;
				p->dy = -wm_cos(a) * m;
			}
		}
		p->aim = d->ir.valid;
		if (p->aim) {
			float x = d->ir.x / 640 * WM_W, y = d->ir.y;
			if (!video_is_wide())
				y = (y - 60) * 480 / 360;
			/* A light smoothing: steady hands on far buttons, no lag on big moves. */
			float k = wm_clamp(.35f + wm_dist(x, y, p->x, p->y) / 60, 0, 1);
			p->x = wm_clamp(wm_lerp(p->x, x, k), 0, WM_W - 1);
			p->y = wm_clamp(wm_lerp(p->y, y, k), 0, WM_H - 1);
		}
		float roll = d->orient.roll, pitch = d->orient.pitch;
		p->roll = p->sideways ? -pitch : roll;
		p->pitch = p->sideways ? roll : -pitch;
		float g = d->gforce.x * d->gforce.x + d->gforce.y * d->gforce.y + d->gforce.z * d->gforce.z;
		if (jolt[i] > 0)
			jolt[i]--;
		else if (g > 5.5f) {
			p->shake = true;
			jolt[i] = 20;
		}
	}
	for (int i = 0; i < 4; i++) {
		if (rumble[i] > 0 && --rumble[i] >= 0)
			WPAD_Rumble(i, rumble[i] > 0);
	}
	if (bench_on) {
		bench_pads(pads);
		home = bench_home;
	}
}
