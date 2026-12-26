/* Wiimagine, on the Wii. */
#include <fat.h>
#include <unistd.h>
#include "app.h"

/* malloc() stays below the place where a game is prepared before it starts. */
void *__myArena2Hi = (void *)0x92700000;
char app_path[96] = "sd:/apps/wiimagine/boot.dol";

float wm_time(void) { return now / 60.0f; }

void shut_down(void)
{
	audio_stop();
	packs_stop();
	net_stop();
	keyboard_stop();
	/* Turning the console off closes the Wiimotes itself, and waits forever if they already are. */
	if (!pad_power)
		pad_stop();
}

void bench_closing(void)
{
	pad_power = 1;
	shut_down();
}

static void leave(bool yes)
{
	if (!yes)
		return;
	for (int i = 0; i < 14; i++) {
		video_begin();
		ui_draw();
		video_fade(i / 13.0f);
		video_end();
	}
	shut_down();
	fatUnmount("sd");
	if (pad_power)
		SYS_ResetSystem(SYS_POWEROFF, 0, 0);
	exit(0);
}

/* Before the letters are there: only shapes. A card with a corner cut off, and a cross. */
static void no_files(void)
{
	while (1) {
		pad_update();
		video_begin();
		wm_gradient(0, 0, WM_W, WM_H, 0x1598DCFF, 0xCDF1FCFF);
		wm_round(367, 150, 120, 160, 16, WM_WHITE);
		wm_tri(455, 149, 488, 149, 488, 184, 0x5DBBE8FF);
		wm_line(397, 210, 457, 270, 12, 0xD9482FFF);
		wm_line(457, 210, 397, 270, 12, 0xD9482FFF);
		video_end();
		if (pad_home() || pad_power)
			exit(0);
	}
}

int main(int argc, char **argv)
{
	/* A game that crashed left the console's second processor as it was: start it again. */
	bool back = HOME->magic == HOME_MAGIC && HOME->end >= END_HOME && HOME->end <= END_FROZEN && HOME->game[0];
	u32 end = back ? HOME->end : 0;
	if (back && end != END_HOME)
		IOS_ReloadIOS(IOS_GetVersion());
	if (back)
		home_restore_stub();
	video_init();
	bool sd = fatInitDefault();
	pad_init();
	audio_init();
	srand((unsigned)gettime() ^ (unsigned)(gettime() >> 32));
	if (argc > 0 && argv && argv[0] && !strncmp(argv[0], "sd:/", 4) && strlen(argv[0]) < sizeof app_path && !access(argv[0], F_OK))
		strcpy(app_path, argv[0]);
	if (!sd || !packs_open())
		no_files();
	store_open();
	video_scale(settings.scale);
	pad_rumble_on = settings.rumble;
	if (!bench_open(back ? "back.txt" : "app.txt"))
		srand((unsigned)gettime());
	if (back) {
		chosen = game_find(HOME->game);
		if (chosen) {
			memcpy(chosen->saved, HOME->saved, sizeof chosen->saved);
			game_save_state(chosen);
		}
		HOME->magic = 0;
		home_flush();
	}
	net_start();
	keyboard_start();
	packs_preload();
	go(!back ? &TITLE : end == END_HOME ? &HOME_SCREEN : &CRASHED);
	while (1) {
		pad_update();
		if (pad_home() && !ui_modal())
			ask("Quit Wiimagine?", "If a game is growing, the PC keeps working on it. You will find it when you come back.", "Stay", "Quit", leave);
		if (pad_power)
			leave(true);
		app_tick();
		ui_update();
		covers_make();
		video_begin();
		ui_draw();
		ui_cursor();
		bench_frame();
		video_end();
	}
}
