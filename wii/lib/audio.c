/* A small synthesiser: 16 voices, 32 kHz, whole numbers only since it runs inside an interrupt. */
#include <ogc/machine/processor.h>
#include "core.h"

#define RATE 32000
#define BLOCK 512
#define VOICES 16
#define LINES 4
#define NOTES 768

typedef struct { u8 wave; u8 on; s16 volume; u32 phase, step; s32 slide; u32 at, length, noise; s32 last; } Voice;
typedef struct { u32 step, length; u8 wave; s16 volume; } Note;

static s16 buffers[2][BLOCK * 2] ATTRIBUTE_ALIGN(32);
static int which;
static Voice voices[VOICES], tune[LINES];
static Note notes[LINES][NOTES];
static int note_count[LINES], note_at[LINES];
static u32 left[LINES], line_length[LINES], loop_length, loop_at;
static volatile bool playing, paused, running;
static const char *const *current_tune;
static int current_tempo;

static const s16 SINE[33] = { 0, 3212, 6393, 9512, 12539, 15446, 18204, 20787, 23170, 25329, 27245, 28898, 30273, 31356, 32137, 32609, 32767,
	32609, 32137, 31356, 30273, 28898, 27245, 25329, 23170, 20787, 18204, 15446, 12539, 9512, 6393, 3212, 0 };

static inline s32 sample(Voice *v)
{
	u32 p = v->phase;
	s32 s;
	switch (v->wave) {
	case WM_SQUARE: s = p < 0x80000000u ? 20000 : -20000; break;
	case WM_PULSE: s = p < 0x40000000u ? 24000 : -12000; break;
	case WM_TRIANGLE: s = (s32)((p < 0x80000000u ? p : ~p) >> 15) - 32768; break;
	case WM_SAW: s = ((s32)(p >> 16) - 32768) * 3 / 4; break;
	case WM_NOISE:
		if (p < v->step || !v->noise) {
			v->noise = v->noise ? v->noise * 1664525u + 1013904223u : 0x5EED1234u;
			v->last = (s16)(v->noise >> 16) * 3 / 4;
		}
		s = v->last;
		break;
	default: {
		u32 i = (p >> 26) & 31, f = (p >> 18) & 255;
		s = (SINE[i] * (256 - (s32)f) + SINE[i + 1] * (s32)f) >> 8;
		if (p & 0x80000000u) s = -s;
	}
	}
	/* Up in 3 ms, then slowly down, and away over the last third. */
	s32 e = v->at < 96 ? v->at * 256 / 96 : 256;
	u32 rest = v->length - v->at, tail = v->length / 3 + 1;
	if (rest < tail)
		e = e * (s32)(rest * 256 / tail) >> 8;
	v->phase += v->step;
	v->step += v->slide;
	if (++v->at >= v->length)
		v->on = 0;
	return (s * e >> 8) * v->volume >> 8;
}

static void fill(s16 *out)
{
	for (int i = 0; i < BLOCK; i++) {
		s32 s = 0;
		if (!paused) {
			for (int k = 0; k < VOICES; k++)
				if (voices[k].on)
					s += sample(voices + k);
			if (playing) {
				if (loop_at >= loop_length) {
					loop_at = 0;
					memset(note_at, 0, sizeof note_at);
					memset(left, 0, sizeof left);
				}
				for (int k = 0; k < LINES; k++) {
					if (!left[k] && note_at[k] < note_count[k]) {
						Note *n = &notes[k][note_at[k]++];
						left[k] = n->length;
						u32 noise = tune[k].noise;
						tune[k] = (Voice){ .wave = n->wave, .on = n->step != 0, .volume = n->volume, .step = n->step, .length = n->length, .noise = noise };
					}
					if (left[k])
						left[k]--;
					if (tune[k].on)
						s += sample(tune + k);
				}
				loop_at++;
			}
		}
		s = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
		out[i * 2] = out[i * 2 + 1] = s;
	}
	DCFlushRange(out, BLOCK * 4);
}

static void next(void)
{
	AUDIO_InitDMA((u32)buffers[which], BLOCK * 4);
	which ^= 1;
	fill(buffers[which]);
}

void audio_init(void)
{
	AUDIO_Init(NULL);
	AUDIO_SetDSPSampleRate(AI_SAMPLERATE_32KHZ);
	AUDIO_RegisterDMACallback(next);
	memset(buffers, 0, sizeof buffers);
	DCFlushRange(buffers, sizeof buffers);
	running = true;
	next();
	AUDIO_StartDMA();
}

void audio_stop(void)
{
	if (!running)
		return;
	running = false;
	AUDIO_StopDMA();
	AUDIO_RegisterDMACallback(NULL);
}

void audio_pause(bool on) { paused = on; }

static u32 to_step(float hz) { return (u32)(wm_clamp(hz, 0, 15000) * (4294967296.0f / RATE)); }

void wm_sound(int wave, float hz, float hz_end, int ms, float volume)
{
	u32 length = (u32)wm_clamp(ms, 5, 5000) * (RATE / 1000), a = to_step(hz), b = to_step(hz_end), level;
	int best = 0;
	u32 old = 0;
	_CPU_ISR_Disable(level);
	for (int i = 0; i < VOICES; i++) {
		if (!voices[i].on) {
			best = i;
			break;
		}
		if (voices[i].at >= old) {
			old = voices[i].at;
			best = i;
		}
	}
	voices[best] = (Voice){ .wave = wave, .on = 1, .volume = wm_clamp(volume, 0, 1) * 150, .step = a, .slide = ((s32)(b >> 1) - (s32)(a >> 1)) / (s32)length * 2, .length = length, .noise = 1 + gettick() };
	_CPU_ISR_Restore(level);
}

void wm_play(int s)
{
	switch (s) {
	case WM_SND_JUMP: wm_sound(WM_SQUARE, 260, 620, 160, .35f); break;
	case WM_SND_COIN: wm_sound(WM_SQUARE, 988, 988, 70, .3f); wm_sound(WM_PULSE, 1319, 1319, 260, .3f); break;
	case WM_SND_HIT: wm_sound(WM_NOISE, 3000, 600, 130, .6f); wm_sound(WM_SQUARE, 220, 90, 130, .4f); break;
	case WM_SND_BOOM: wm_sound(WM_NOISE, 2400, 120, 600, .9f); wm_sound(WM_SINE, 120, 30, 500, .9f); break;
	case WM_SND_LASER: wm_sound(WM_SAW, 1500, 200, 180, .35f); break;
	case WM_SND_CLICK: wm_sound(WM_SINE, 900, 700, 40, .4f); break;
	case WM_SND_WIN: wm_sound(WM_SQUARE, 523, 523, 500, .22f); wm_sound(WM_SQUARE, 659, 659, 600, .22f); wm_sound(WM_TRIANGLE, 784, 1047, 800, .6f); break;
	case WM_SND_LOSE: wm_sound(WM_TRIANGLE, 330, 110, 900, .7f); wm_sound(WM_SQUARE, 311, 98, 900, .2f); break;
	case WM_SND_POWER: wm_sound(WM_PULSE, 330, 1320, 450, .35f); break;
	case WM_SND_SPLASH: wm_sound(WM_NOISE, 6000, 1200, 380, .5f); break;
	}
}

static u32 read_line(const char *s, int line, int tempo)
{
	static const int SEMI[7] = { 9, 11, 0, 2, 4, 5, 7 }; /* a b c d e f g */
	static const char *const NAMES[] = { "square", "pulse", "triangle", "saw", "noise", "sine" };
	int octave = 4, wave = WM_SQUARE, n = 0;
	float volume = .5f, base = 4;
	u32 total = 0;
	while (*s && n < NOTES) {
		char c = *s++;
		if (c == '>') { octave++; continue; }
		if (c == '<') { octave--; continue; }
		if (c == 'o') { octave = *s >= '0' && *s <= '9' ? *s++ - '0' : octave; continue; }
		if (c == 'v') { volume = *s >= '0' && *s <= '9' ? (*s++ - '0') / 9.0f : volume; continue; }
		if (c == '@') {
			for (int i = 0; i < 6; i++)
				if (!strncmp(s, NAMES[i], strlen(NAMES[i]))) {
					wave = i;
					s += strlen(NAMES[i]);
					break;
				}
			continue;
		}
		if ((c < 'a' || c > 'g') && c != 'r')
			continue;
		int semi = c == 'r' ? 0 : SEMI[c - 'a'];
		for (; *s == '+' || *s == '#' || *s == '-'; s++)
			semi += *s == '-' ? -1 : 1;
		float d = 0;
		while (*s >= '0' && *s <= '9')
			d = d * 10 + (*s++ - '0');
		if (d < 1)
			d = base;
		float beats = 4 / d;
		if (*s == '.') {
			beats *= 1.5f;
			s++;
		}
		u32 length = beats * 60 * RATE / tempo;
		float hz = 440 * powf(2, octave - 4 + (semi - 9) / 12.0f);
		notes[line][n++] = (Note){ .step = c == 'r' ? 0 : to_step(wave == WM_NOISE ? hz * 8 : hz), .length = length < 32 ? 32 : length, .wave = wave, .volume = volume * 100 };
		total += length;
	}
	note_count[line] = n;
	return total;
}

void wm_music(const char *const *lines, int tempo)
{
	if (lines == current_tune && tempo == current_tempo)
		return;
	playing = false;
	current_tune = lines;
	current_tempo = tempo;
	memset(note_count, 0, sizeof note_count);
	if (!lines)
		return;
	loop_length = 0;
	tempo = tempo < 30 ? 30 : tempo > 300 ? 300 : tempo;
	for (int i = 0; i < LINES && lines[i]; i++) {
		line_length[i] = read_line(lines[i], i, tempo);
		if (line_length[i] > loop_length)
			loop_length = line_length[i];
	}
	loop_at = loop_length;
	memset(tune, 0, sizeof tune);
	playing = loop_length > 0;
}
