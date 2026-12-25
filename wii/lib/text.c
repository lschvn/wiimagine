/* Letters photographed from the design's own font, at twice the TV's horizontal grid. */
#include "core.h"

int fonts_open(void *file, Font *out, int max)
{
	u8 *b = file;
	if (memcmp(b, "WMLT", 4))
		return 0;
	int n = *(u32 *)(b + 4);
	if (n > max)
		n = max;
	for (int i = 0; i < n; i++) {
		Font *f = out + i;
		f->head = (FontHead *)(b + 8 + i * 32);
		f->glyph = (Glyph *)(b + f->head->glyphs);
		u32 size = f->head->w * f->head->h;
		tex_init(&f->tex, b + f->head->texture, f->head->w, f->head->h, GX_TF_I8);
		DCFlushRange(f->tex.data, size);
		memset(f->ascii, 255, sizeof f->ascii);
		for (int g = 0; g < f->head->count; g++)
			if (f->glyph[g].code < 128)
				f->ascii[f->glyph[g].code - 32] = g;
	}
	GX_InvalidateTexAll();
	return n;
}

u32 utf8_next(const char **s)
{
	const u8 *p = (const u8 *)*s;
	u32 c = *p++;
	int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
	if (more) {
		c &= 0x3F >> more;
		while (more-- && (*p & 0xC0) == 0x80)
			c = c << 6 | (*p++ & 0x3F);
	}
	*s = (const char *)p;
	/* What the font does not have, written with what it has. */
	if (c == 0x202F || c == 0x2009 || c == 0xA0)
		c = ' ';
	if (c == 0x2212 || c == 0x2010 || c == 0x2011)
		c = '-';
	return c;
}

static const Glyph *find(const Font *f, u32 c)
{
	if (c < 128)
		return c > 32 && f->ascii[c - 32] != 255 ? f->glyph + f->ascii[c - 32] : NULL;
	int lo = 0, hi = f->head->count - 1;
	while (lo <= hi) {
		int m = (lo + hi) / 2;
		if (f->glyph[m].code == c)
			return f->glyph + m;
		if (f->glyph[m].code < c)
			lo = m + 1;
		else
			hi = m - 1;
	}
	return NULL;
}

static float advance(const Font *f, u32 c, const Glyph **g)
{
	*g = find(f, c);
	return (*g ? (*g)->advance : f->head->space) / 64.0f;
}

float font_width(const Font *f, const char *s, int bytes, float spacing)
{
	const char *end = bytes < 0 ? s + strlen(s) : s + bytes;
	const Glyph *g;
	float w = 0;
	while (s < end)
		w += advance(f, utf8_next(&s), &g) + spacing;
	return w > 0 ? w - spacing : 0;
}

float font_line(const Font *f, const char *s, int bytes, float x, float base, float k, float spacing, u32 rgba)
{
	const char *end = bytes < 0 ? s + strlen(s) : s + bytes;
	const Glyph *g;
	float iw = 1.0f / f->head->w, ih = 1.0f / f->head->h, up = f->head->up / 64.0f;
	const float HX = 854.0f / 1280.0f * k;
	draw_mode_mask();
	GX_LoadTexObj((GXTexObj *)&f->tex.obj, GX_TEXMAP0);
	/* At its own size, a line sits on whole TV lines: sharper. */
	float y0 = k == 1 ? floorf(base - up + .5f) : base - up * k;
	while (s < end) {
		float a = advance(f, utf8_next(&s), &g);
		if (g && g->w)
			draw_quad(x + g->dx * HX, y0 + g->dy * k, g->w * HX, g->h * k, g->x * iw, g->y * ih, (g->x + g->w) * iw, (g->y + g->h) * ih, rgba);
		x += (a + spacing) * k;
	}
	return x;
}

static int cut(const Font *f, const char *s, float width, float spacing, Line *out, int max)
{
	int n = 0;
	const Glyph *g;
	while (*s && n < max) {
		while (*s == ' ')
			s++;
		const char *start = s, *good = NULL;
		float w = 0, gw = 0;
		while (*s && *s != '\n') {
			const char *p = s;
			u32 c = utf8_next(&s);
			if (c == ' ') {
				good = p;
				gw = w;
			}
			float a = advance(f, c, &g) + spacing;
			if (w + a - spacing > width && p > start) {
				if (good)
					s = good;
				else {
					good = s = p;
					gw = w;
				}
				goto next;
			}
			w += a;
		}
		good = s;
		gw = w;
	next:
		out[n++] = (Line){ start, good - start, gw > 0 ? gw - spacing : 0 };
		if (*s == '\n')
			s++;
	}
	return n;
}

int font_wrap(const Font *f, const char *s, float width, float spacing, bool balance, Line *out, int max)
{
	int n = cut(f, s, width, spacing, out, max);
	if (balance && n > 1) {
		float lo = width / 3, hi = width;
		for (int i = 0; i < 8; i++) {
			float m = (lo + hi) / 2;
			Line tmp[12];
			if (cut(f, s, m, spacing, tmp, 12) > n)
				lo = m;
			else
				hi = m;
		}
		n = cut(f, s, hi, spacing, out, max);
	}
	return n;
}
