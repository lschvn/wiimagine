/* Writing: the keyboard on the screen (azerty), and a USB one if it is there. */
#include "app.h"
#include <wiikeyboard/keyboard.h>

typedef struct { float x, y, w; int piece; char s[8]; } Key;
enum { SHIFT = 1, ERASE, LAYER, SPACE };
static Key keys[48];
static int key_count, over[4] = { -1, -1, -1, -1 }, held_for[4];
static bool shift, layer, plugged, started;
static void usb(void);
static char *text;
static int most;

static const char *const LETTERS[] = { "azertyuiop", "qsdfghjklm", "wxcvbn'" }, *const SIGNS[] = { "1234567890", "-/:;()&@\"%", "?!+*=#'" };
static const char *const ACCENTS[] = { "é", "è", "à", "ç" }, *const CAPITALS[] = { "É", "È", "À", "Ç" }, *const RARE[] = { "ê", "ù", "ô", "î" };

static void add(float x, int row, float w, int piece, const char *s)
{
	const RectF *z = ZONE(IDEE, CLAVIER);
	Key *k = &keys[key_count++];
	*k = (Key){ z->x + x, z->y + row * 49, w, piece, "" };
	strcpy(k->s, s);
}

static void lay(void)
{
	const float GAP = (541.2f - 490) / 9;
	char s[8] = "";
	key_count = 0;
	for (int r = 0; r < 3; r++) {
		const char *l = (layer ? SIGNS : LETTERS)[r];
		float x = r == 2 ? 76 + GAP : 0;
		for (int i = 0; l[i]; i++, x += 49 + GAP) {
			s[0] = shift && l[i] >= 'a' && l[i] <= 'z' ? l[i] - 32 : l[i];
			s[1] = 0;
			add(x, r, 49, P_COMMUN_TOUCHE_LETTRE, s);
		}
	}
	add(0, 2, 76, shift ? P_COMMUN_TOUCHE_CHOISIE : P_COMMUN_TOUCHE_LARGE, (char[]){ SHIFT, 0 });
	add(541.2f - 76, 2, 76, P_COMMUN_TOUCHE_LARGE, (char[]){ ERASE, 0 });
	add(0, 3, 76, P_COMMUN_TOUCHE_LARGE, (char[]){ LAYER, 0 });
	float x = 76 + GAP;
	for (int i = 0; i < 4; i++, x += 49 + GAP)
		add(x, 3, 49, P_COMMUN_TOUCHE_LETTRE, layer ? RARE[i] : shift ? CAPITALS[i] : ACCENTS[i]);
	add(x, 3, 131, P_COMMUN_TOUCHE_ESPACE, (char[]){ SPACE, 0 });
	add(541.2f - 98 - GAP, 3, 49, P_COMMUN_TOUCHE_LETTRE, ",");
	add(541.2f - 49, 3, 49, P_COMMUN_TOUCHE_LETTRE, ".");
}

static int letters(const char *s)
{
	int n = 0;
	for (; *s; s++)
		n += (*s & 0xC0) != 0x80;
	return n;
}

static bool sentence_starts(void)
{
	int n = strlen(text);
	while (n && text[n - 1] == ' ')
		n--;
	return !n || (n < (int)strlen(text) && strchr(".!?", text[n - 1]));
}

static void put(const char *s)
{
	if (letters(text) + letters(s) <= most)
		strcat(text, s);
	else
		wm_sound(WM_SINE, 300, 220, 90, .2f);
}

static void erase(void)
{
	int n = strlen(text);
	while (n && (text[--n] & 0xC0) == 0x80)
		;
	text[n] = 0;
}

void typing_open(char *buffer, int max)
{
	text = buffer;
	most = max;
	layer = false;
	shift = sentence_starts();
	for (int i = 0; i < 4; i++)
		over[i] = -1;
	lay();
}

static void hit(const Key *k)
{
	switch (k->s[0]) {
	case SHIFT: shift = !shift; break;
	case ERASE: erase(); break;
	case LAYER: layer = !layer; break;
	case SPACE:
		put(" ");
		shift = sentence_starts();
		break;
	default:
		put(k->s);
		shift = false;
	}
	lay();
}

void keyboard_stop(void)
{
	if (started)
		KEYBOARD_Deinit();
	started = false;
}

bool keyboard_plugged(void) { return plugged; }

void keyboard_poll(void)
{
	text = NULL;
	usb();
}

void keyboard_start(void) { started = KEYBOARD_Init(NULL) >= 0; }

static void usb(void)
{
	keyboard_event e;
	for (int i = 0; started && i < 16 && KEYBOARD_GetEvent(&e); i++) {
		if (e.type == KEYBOARD_CONNECTED || e.type == KEYBOARD_DISCONNECTED)
			plugged = e.type == KEYBOARD_CONNECTED;
		if (e.type != KEYBOARD_PRESSED || !text)
			continue;
		plugged = true;
		u16 c = e.symbol;
		if (c == KS_BackSpace || c == KS_Delete)
			erase();
		else if ((c >= 32 && c < 127) || (c >= 0xA0 && c < 0x100)) {
			char s[3] = { c, 0, 0 };
			if (c >= 128) {
				s[0] = 0xC0 | c >> 6;
				s[1] = 0x80 | (c & 63);
			}
			put(s);
		}
	}
}

void typing_update(void)
{
	usb();
	for (int p = 0; p < 4; p++) {
		wm_pad_t *w = wm_pad(p);
		int was = over[p];
		over[p] = -1;
		if (!w->on || !w->aim)
			continue;
		for (int i = 0; i < key_count; i++)
			if (w->x >= keys[i].x - 2 && w->x < keys[i].x + keys[i].w + 3 && w->y >= keys[i].y - 3 && w->y < keys[i].y + 46)
				over[p] = i;
		if (over[p] < 0)
			continue;
		if (over[p] != was)
			wm_rumble(p, 34);
		held_for[p] = w->held & WM_A ? held_for[p] + 1 : 0;
		bool again = keys[over[p]].s[0] == ERASE && held_for[p] > 26 && held_for[p] % 5 == 0;
		if ((w->pressed & WM_A) || again) {
			wm_sound(WM_SINE, 900, 980, 30, .2f);
			hit(&keys[over[p]]);
		}
	}
}

void typing_draw(const char *hint)
{
	const TextDef *t = &TEXTS_IDEE[T_IDEE_TEXTE];
	const Font *f = &fonts[t->font];
	Line l[16];
	bool empty = !text[0];
	int n = empty ? 0 : font_wrap(f, text, t->box.w, 0, false, l, 16), from = n > 2 ? n - 2 : 0;
	float up = f->head->up / 64.0f, y = t->box.y + up + 1, x = t->box.x;
	if (empty)
		font_line(f, hint, -1, x, y, 1, 0, 0x55666FFF);
	for (int i = from; i < n; i++) {
		x = font_line(f, l[i].s, l[i].n, t->box.x, y + (i - from) * t->line, 1, 0, t->color);
		if (i == n - 1)
			y += (i - from) * t->line;
	}
	/* Spaces at the end are not part of a line, but the cursor must move. */
	if (!empty && text[strlen(text) - 1] == ' ')
		x += 5;
	if (now % 60 < 36)
		wm_rect(x + 1, y - up + 1, 2.5f, up + 3, 0x1598DCFF);
	text_def(&TEXTS_IDEE[T_IDEE_COMPTE], 0, "%d/%d", letters(text), most);
	for (int i = 0; i < key_count; i++) {
		Key *k = &keys[i];
		bool in = false;
		for (int p = 0; p < 4; p++)
			in |= over[p] == i;
		common_draw(k->piece, in ? ST_FOCUS : ST_REST, k->x, k->y);
		const char *s = k->s[0] == SHIFT ? "Maj" : k->s[0] == ERASE ? "Effacer" : k->s[0] == LAYER ? (layer ? "abc" : "123") : k->s[0] == SPACE ? "Espace" : k->s;
		bool word = k->s[0] <= SPACE;
		write_at(word ? F16_700 : F20_700, k->x + k->w / 2, k->y + (word ? 11 : 9), 1, 0x3B4A52FF, s);
	}
}
