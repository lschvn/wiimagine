#include "wiimagine.h"
static float x = 400, y = 200, vy;
static int score;
static const char *const COEUR[] = { ".rr.rr.", "rrrrrrr", "rwrrrrr", ".rrrrr.", "..rrr..", "...r...", 0 };
static const wm_color C[] = { 'r', 0xE04060FF, 'w', 0xFFFFFFFF, 0 };
static wm_sprite *coeur;
static const char *const AIR[] = { "@square v4 o4 c8 e8 g8 >c8< g8 e8", "@triangle v7 o2 c4 g4 c4", 0 };
void game_init(void) { coeur = wm_sprite_make(COEUR, C); wm_music(AIR, 140); wm_event("Départ"); }
void game_update(void)
{
	wm_pad_t *p = wm_pad(0);
	x = wm_clamp(x + p->dx * 5, 20, 834);
	if ((p->pressed & WM_A) && y > 380) { vy = -9; wm_play(WM_SND_JUMP); score++; }
	vy += .4f; y += vy;
	if (y > 390) { y = 390; vy = 0; }
#ifdef CASSE
	if (score == 5) { wm_event("Deuxième tour"); *(volatile int *)4 = 3; }
#endif
#ifdef BLOQUE
	if (score == 5) { wm_event("Boucle"); while (score) ; }
#endif
}
void game_draw(void)
{
	wm_gradient(0, 0, 854, 480, 0x1598DCFF, 0xCDF1FCFF);
	wm_3d(0, 3, 8, 0, 1, 0, 50);
	wm_sun(.4f, .8f, .5f, .5f);
	for (int i = -3; i < 4; i++) wm_box(i * 2, 0, -4, 1.6f, .4f, 1.6f, 0xC3EE4CFF);
	wm_ball(sinf(wm_time() * 2) * 4, 1.2f, -3, .8f, .8f, .8f, 0xFFC93CFF);
	wm_cone(0, 0, 0, .6f, 0, 1.6f, 0xD9482FFF);
	wm_2d();
	wm_rect(0, 410, 854, 70, 0x6CC324FF);
	wm_circle(x, y, 20, 0x0B3B66FF); wm_ring(x, y, 30, 4, 0xFFFFFFFF);
	wm_round(20, 20, 200, 44, 22, 0xFFFFFFE0);
	wm_text(40, 30, 20, WM_LEFT_ALIGN, 0x0A5F96FF, "Sauts : %d", score);
	wm_title(427, 90, 48, WM_CENTER, 0xFFC93CFF, 0x0B3B66FF, "Élan d’été");
	wm_sprite_draw(coeur, 700, 100, 8, wm_time() * 40, false);
	if (wm_pad(0)->aim) wm_circle(wm_pad(0)->x, wm_pad(0)->y, 8, 0xD9482FFF);
}
