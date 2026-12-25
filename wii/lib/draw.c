/* Shapes, sprites and 3D, straight to the GPU. Every edge of a 2D shape fades over about a pixel. */
#include <malloc.h>
#include "core.h"

enum { NONE, FLAT, TEXTURE, MASK, SOLID3 };
static int current;
static Mtx stack[17], stack3[17], view;
static int top, top3;
static float zoom[17];
static bool in3d;
static Mtx44 persp;
static guVector sun = { .4f, .8f, .45f };
static float ambient = .45f, eye_dist_near = .3f;

static void vertex_layout(bool uv, bool normal)
{
	GX_ClearVtxDesc();
	GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
	if (normal)
		GX_SetVtxDesc(GX_VA_NRM, GX_DIRECT);
	GX_SetVtxDesc(GX_VA_CLR0, GX_DIRECT);
	if (uv)
		GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
}

static void common(int mode)
{
	current = mode;
	GX_SetNumChans(1);
	GX_SetNumTevStages(1);
	GX_SetNumIndStages(0);
	GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
	GX_SetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
	if (mode != SOLID3) {
		GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
		GX_SetZMode(in3d ? GX_TRUE : GX_FALSE, GX_LEQUAL, in3d ? GX_TRUE : GX_FALSE);
	}
}

void draw_mode_flat(void)
{
	if (current == FLAT)
		return;
	common(FLAT);
	vertex_layout(false, false);
	GX_SetNumTexGens(0);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
	GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
}

void draw_mode_tex(void)
{
	if (current == TEXTURE)
		return;
	common(TEXTURE);
	vertex_layout(true, false);
	GX_SetNumTexGens(1);
	GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GX_SetTevOp(GX_TEVSTAGE0, GX_MODULATE);
}

void draw_mode_mask(void)
{
	if (current == MASK)
		return;
	common(MASK);
	vertex_layout(true, false);
	GX_SetNumTexGens(1);
	GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
	GX_SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
	GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
	GX_SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

static void load_top(void) { GX_LoadPosMtxImm(stack[top], GX_PNMTX0); }

void draw_reset(void)
{
	Mtx44 p;
	current = NONE;
	in3d = false;
	top = top3 = 0;
	zoom[0] = 1;
	guMtxIdentity(stack[0]);
	guMtxIdentity(stack3[0]);
	guOrtho(p, 0, WM_H, 0, WM_W, 0, 10);
	GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
	GX_SetCurrentMtx(GX_PNMTX0);
	GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, (GXColor){ 0, 0, 0, 0 });
	load_top();
}

void draw_matrix_top(Mtx out) { guMtxCopy(stack[top], out); }

void wm_push(float x, float y, float angle, float scale)
{
	if (top >= 16)
		return;
	float c = wm_cos(angle) * scale, s = wm_sin(angle) * scale;
	Mtx m = { { c, -s, 0, x }, { s, c, 0, y }, { 0, 0, 1, 0 } };
	guMtxConcat(stack[top], m, stack[top + 1]);
	zoom[top + 1] = zoom[top] * fabsf(scale);
	top++;
	load_top();
}

void wm_pop(void)
{
	if (top > 0)
		top--;
	load_top();
}

wm_color wm_alpha(wm_color c, float a) { return (c & ~255u) | (u32)((c & 255) * wm_clamp(a, 0, 1)); }

wm_color wm_mix(wm_color a, wm_color b, float t)
{
	u32 r = 0;
	t = wm_clamp(t, 0, 1);
	for (int s = 24; s >= 0; s -= 8)
		r |= (u32)(((a >> s) & 255) + (float)((int)((b >> s) & 255) - (int)((a >> s) & 255)) * t) << s;
	return r;
}

static inline void v2(float x, float y, u32 c)
{
	GX_Position3f32(x, y, 0);
	GX_Color1u32(c);
}

/* The width of one TV pixel, in the units of what is being drawn. */
static inline float feather(void) { return .9f / (zoom[top] > .01f ? zoom[top] : .01f); }

void wm_rect(float x, float y, float w, float h, wm_color c) { wm_gradient(x, y, w, h, c, c); }

void wm_clear(wm_color c)
{
	int t = top;
	top = 0;
	load_top();
	wm_rect(0, 0, WM_W, WM_H, c);
	top = t;
	load_top();
}

void wm_gradient(float x, float y, float w, float h, wm_color a, wm_color b)
{
	draw_mode_flat();
	GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
	v2(x, y, a);
	v2(x + w, y, a);
	v2(x + w, y + h, b);
	v2(x, y + h, b);
	GX_End();
}

void wm_poly(const float *p, int n, wm_color c)
{
	if (n < 3 || n > 256)
		return;
	draw_mode_flat();
	/* The outward side depends on the turn of the points. */
	float area = 0;
	for (int i = 0; i < n; i++) {
		int j = (i + 1) % n;
		area += p[i * 2] * p[j * 2 + 1] - p[j * 2] * p[i * 2 + 1];
	}
	float side = area > 0 ? 1 : -1, f = feather();
	static float nx[256], ny[256];
	for (int i = 0; i < n; i++) {
		int a = (i + n - 1) % n, b = (i + 1) % n;
		float x1 = p[i * 2] - p[a * 2], y1 = p[i * 2 + 1] - p[a * 2 + 1], x2 = p[b * 2] - p[i * 2], y2 = p[b * 2 + 1] - p[i * 2 + 1];
		float l1 = sqrtf(x1 * x1 + y1 * y1), l2 = sqrtf(x2 * x2 + y2 * y2);
		if (l1 > 0) { x1 /= l1; y1 /= l1; }
		if (l2 > 0) { x2 /= l2; y2 /= l2; }
		float ox = (y1 + y2) * side, oy = -(x1 + x2) * side, l = sqrtf(ox * ox + oy * oy);
		if (l < .001f) l = 1;
		nx[i] = ox / l;
		ny[i] = oy / l;
	}
	GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT0, n);
	for (int i = 0; i < n; i++)
		v2(p[i * 2] - nx[i] * f * .5f, p[i * 2 + 1] - ny[i] * f * .5f, c);
	GX_End();
	GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, n * 2 + 2);
	for (int k = 0; k <= n; k++) {
		int i = k % n;
		v2(p[i * 2] - nx[i] * f * .5f, p[i * 2 + 1] - ny[i] * f * .5f, c);
		v2(p[i * 2] + nx[i] * f * .5f, p[i * 2 + 1] + ny[i] * f * .5f, c & ~255u);
	}
	GX_End();
}

void wm_tri(float x1, float y1, float x2, float y2, float x3, float y3, wm_color c)
{
	float p[] = { x1, y1, x2, y2, x3, y3 };
	wm_poly(p, 3, c);
}

static int round_steps(float r)
{
	int n = (int)(8 + sqrtf(fabsf(r) * zoom[top]) * 3.2f);
	return n > 64 ? 64 : n;
}

void wm_oval(float x, float y, float rx, float ry, wm_color c)
{
	float p[128];
	int n = round_steps(rx > ry ? rx : ry);
	for (int i = 0; i < n; i++) {
		float a = i * 6.2831853f / n;
		p[i * 2] = x + cosf(a) * rx;
		p[i * 2 + 1] = y + sinf(a) * ry;
	}
	wm_poly(p, n, c);
}

void wm_circle(float x, float y, float r, wm_color c) { wm_oval(x, y, r, r, c); }

void wm_round(float x, float y, float w, float h, float r, wm_color c)
{
	float p[160];
	if (r > w / 2) r = w / 2;
	if (r > h / 2) r = h / 2;
	if (r < .5f) {
		wm_rect(x, y, w, h, c);
		return;
	}
	int k = round_steps(r) / 4 + 2, n = 0;
	if (k > 18) k = 18;
	for (int q = 0; q < 4; q++) {
		float cx = q == 0 || q == 3 ? x + w - r : x + r, cy = q < 2 ? y + h - r : y + r;
		for (int i = 0; i <= k; i++) {
			float a = (q + (float)i / k) * 1.5707963f;
			p[n * 2] = cx + cosf(a) * r;
			p[n * 2 + 1] = cy + sinf(a) * r;
			n++;
		}
	}
	wm_poly(p, n, c);
}

static void band(float x, float y, float r1, float r2, float a, float b, wm_color c)
{
	int n = round_steps(r2) + 2;
	float f = feather() * .5f, r[4] = { r1 - f, r1 + f, r2 - f, r2 + f };
	if (r[0] < 0) r[0] = 0;
	if (r[1] > r[2]) r[1] = r[2] = (r1 + r2) / 2;
	draw_mode_flat();
	for (int k = 0; k < 3; k++) {
		if (r1 <= 0 && k == 0)
			continue;
		GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, (n + 1) * 2);
		for (int i = 0; i <= n; i++) {
			float t = a + (b - a) * i / n, co = wm_cos(t), si = wm_sin(t);
			float in = r1 <= 0 && k == 1 ? 0 : r[k];
			v2(x + co * in, y + si * in, k == 0 ? c & ~255u : c);
			v2(x + co * r[k + 1], y + si * r[k + 1], k == 2 ? c & ~255u : c);
		}
		GX_End();
	}
}

void wm_ring(float x, float y, float r, float t, wm_color c) { band(x, y, r - t / 2, r + t / 2, 0, 360, c); }
void wm_arc(float x, float y, float r, float a, float b, wm_color c) { band(x, y, 0, r, a, b, c); }

void wm_line(float x1, float y1, float x2, float y2, float t, wm_color c)
{
	float dx = x2 - x1, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy);
	if (l < .001f)
		return;
	dx *= t / 2 / l;
	dy *= t / 2 / l;
	float p[] = { x1 - dy, y1 + dx, x2 - dy, y2 + dx, x2 + dy, y2 - dx, x1 + dy, y1 - dx };
	wm_poly(p, 4, c);
}

/* ------------------------------------------------------------- textures */

void tex_init(Tex *t, void *data, int w, int h, int format)
{
	t->w = w;
	t->h = h;
	t->data = data;
	GX_InitTexObj(&t->obj, data, w, h, format, GX_CLAMP, GX_CLAMP, GX_FALSE);
	GX_InitTexObjLOD(&t->obj, GX_LINEAR, GX_LINEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
}

void draw_quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 c)
{
	GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
	v2(x, y, c);
	GX_TexCoord2f32(u0, v0);
	v2(x + w, y, c);
	GX_TexCoord2f32(u1, v0);
	v2(x + w, y + h, c);
	GX_TexCoord2f32(u1, v1);
	v2(x, y + h, c);
	GX_TexCoord2f32(u0, v1);
	GX_End();
}

void draw_tex(const Tex *t, float x, float y, float w, float h, u32 c)
{
	draw_mode_tex();
	GX_LoadTexObj((GXTexObj *)&t->obj, GX_TEXMAP0);
	draw_quad(x, y, w, h, 0, 0, 1, 1, c);
}

struct wm_sprite { Tex tex; int w, h; };

wm_sprite *wm_sprite_make(const char *const *rows, const wm_color *palette)
{
	int w = 0, h = 0;
	while (h < 64 && rows[h]) {
		int n = strlen(rows[h]);
		if (n > w) w = n;
		h++;
	}
	if (w > 64) w = 64;
	int W = 8, H = 8;
	while (W < w) W *= 2;
	while (H < h) H *= 2;
	wm_sprite *s = calloc(1, sizeof *s);
	u8 *d = memalign(32, W * H * 4);
	if (!s || !d || !w || !h) {
		free(s);
		free(d);
		return NULL;
	}
	memset(d, 0, W * H * 4);
	for (int y = 0; y < h; y++) {
		int n = strlen(rows[y]);
		for (int x = 0; x < w && x < n; x++) {
			wm_color c = 0;
			if (rows[y][x] != ' ' && rows[y][x] != '.')
				for (const wm_color *p = palette; *p; p += 2)
					if (p[0] == (u8)rows[y][x]) {
						c = p[1];
						break;
					}
			u8 *t = d + ((y / 4) * (W / 4) + x / 4) * 64 + ((y & 3) * 4 + (x & 3)) * 2;
			t[0] = c;
			t[1] = c >> 24;
			t[32] = c >> 16;
			t[33] = c >> 8;
		}
	}
	DCFlushRange(d, W * H * 4);
	tex_init(&s->tex, d, W, H, GX_TF_RGBA8);
	GX_InitTexObjLOD(&s->tex.obj, GX_NEAR, GX_NEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
	s->w = w;
	s->h = h;
	GX_InvalidateTexAll();
	return s;
}

void wm_sprite_draw(const wm_sprite *s, float x, float y, float size, float angle, bool flip)
{
	if (!s)
		return;
	wm_push(x, y, angle, 1);
	draw_mode_tex();
	GX_LoadTexObj((GXTexObj *)&s->tex.obj, GX_TEXMAP0);
	float u = (float)s->w / s->tex.w, v = (float)s->h / s->tex.h, w = s->w * size, h = s->h * size;
	draw_quad(-w / 2, -h / 2, w, h, flip ? u : 0, 0, flip ? 0 : u, v, WM_WHITE);
	wm_pop();
}

/* ------------------------------------------------------------- 3D */

void wm_sun(float x, float y, float z, float amb)
{
	sun = (guVector){ x, y, z };
	if (x * x + y * y + z * z < .0001f)
		sun.y = 1;
	guVecNormalize(&sun);
	ambient = wm_clamp(amb, 0, 1);
	current = NONE;
}

static void solid3(void)
{
	if (current == SOLID3)
		return;
	common(SOLID3);
	vertex_layout(false, true);
	GX_SetNumTexGens(0);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
	GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
	GXLightObj l;
	guVector d;
	guVecMultiplySR(view, &sun, &d);
	GX_InitLightPos(&l, d.x * 100000, d.y * 100000, d.z * 100000);
	u8 k = (1 - ambient) * 255, a = ambient * 255;
	GX_InitLightColor(&l, (GXColor){ k, k, k, 255 });
	GX_InitLightAttn(&l, 1, 0, 0, 1, 0, 0);
	GX_LoadLightObj(&l, GX_LIGHT0);
	GX_SetChanAmbColor(GX_COLOR0A0, (GXColor){ a, a, a, 255 });
	GX_SetChanCtrl(GX_COLOR0, GX_ENABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT0, GX_DF_CLAMP, GX_AF_NONE);
	GX_SetChanCtrl(GX_ALPHA0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
}

static void load_top3(void)
{
	Mtx m, n;
	guMtxConcat(view, stack3[top3], m);
	GX_LoadPosMtxImm(m, GX_PNMTX0);
	if (guMtxInvXpose(m, n))
		GX_LoadNrmMtxImm(n, GX_PNMTX0);
}

static float fog_a, fog_b;
static wm_color fog_c;

static void fog(void)
{
	GXColor c = { fog_c >> 24, fog_c >> 16, fog_c >> 8, 255 };
	if (in3d && fog_b > fog_a)
		GX_SetFog(GX_FOG_LIN, fog_a, fog_b, eye_dist_near, 2000, c);
	else
		GX_SetFog(GX_FOG_NONE, 0, 1, .1f, 1, c);
}

void wm_fog(float from, float to, wm_color c)
{
	fog_a = from;
	fog_b = to;
	fog_c = c;
	fog();
}

void wm_3d(float ex, float ey, float ez, float ax, float ay, float az, float fov)
{
	guVector eye = { ex, ey, ez }, at = { ax, ay, az }, up = { 0, 1, 0 };
	if (fabsf(ax - ex) < .001f && fabsf(az - ez) < .001f)
		up = (guVector){ 0, 0, -1 };
	if (ax == ex && ay == ey && az == ez)
		at.z -= 1;
	guLookAt(view, &eye, &up, &at);
	guPerspective(persp, wm_clamp(fov, 5, 150), (float)WM_W / WM_H, eye_dist_near, 2000);
	GX_LoadProjectionMtx(persp, GX_PERSPECTIVE);
	in3d = true;
	current = NONE;
	top3 = 0;
	guMtxIdentity(stack3[0]);
	load_top3();
	fog();
}

void wm_2d(void) { draw_reset(); }

void wm_push3(float x, float y, float z, float yaw, float pitch, float roll, float scale)
{
	if (top3 >= 16)
		return;
	Mtx m, r;
	guMtxScale(m, scale, scale, scale);
	guMtxRotDeg(r, 'z', roll);
	guMtxConcat(r, m, m);
	guMtxRotDeg(r, 'x', pitch);
	guMtxConcat(r, m, m);
	guMtxRotDeg(r, 'y', yaw);
	guMtxConcat(r, m, m);
	guMtxTransApply(m, m, x, y, z);
	guMtxConcat(stack3[top3], m, stack3[top3 + 1]);
	top3++;
	load_top3();
}

void wm_pop3(void)
{
	if (top3 > 0)
		top3--;
	load_top3();
}

static inline void v3(float x, float y, float z, float nx, float ny, float nz, u32 c)
{
	GX_Position3f32(x, y, z);
	GX_Normal3f32(nx, ny, nz);
	GX_Color1u32(c);
}

void wm_tri3(const float a[3], const float b[3], const float c3[3], wm_color c)
{
	guVector u = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, v = { c3[0] - a[0], c3[1] - a[1], c3[2] - a[2] }, n;
	guVecCross(&u, &v, &n);
	if (n.x * n.x + n.y * n.y + n.z * n.z < 1e-12f)
		return;
	guVecNormalize(&n);
	if (n.y < 0) /* ground is lit from above whichever way it was given */
		guVecScale(&n, &n, -1);
	solid3();
	GX_Begin(GX_TRIANGLES, GX_VTXFMT0, 3);
	v3(a[0], a[1], a[2], n.x, n.y, n.z, c);
	v3(b[0], b[1], b[2], n.x, n.y, n.z, c);
	v3(c3[0], c3[1], c3[2], n.x, n.y, n.z, c);
	GX_End();
}

void wm_quad3(const float a[3], const float b[3], const float c3[3], const float d[3], wm_color c)
{
	wm_tri3(a, b, c3, c);
	wm_tri3(a, c3, d, c);
}

void wm_box(float x, float y, float z, float w, float h, float d, wm_color c)
{
	static const float F[6][4][3] = {
		{ { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 } }, { { 1, -1, -1 }, { -1, -1, -1 }, { -1, 1, -1 }, { 1, 1, -1 } },
		{ { -1, 1, 1 }, { 1, 1, 1 }, { 1, 1, -1 }, { -1, 1, -1 } }, { { -1, -1, -1 }, { 1, -1, -1 }, { 1, -1, 1 }, { -1, -1, 1 } },
		{ { 1, -1, 1 }, { 1, -1, -1 }, { 1, 1, -1 }, { 1, 1, 1 } }, { { -1, -1, -1 }, { -1, -1, 1 }, { -1, 1, 1 }, { -1, 1, -1 } },
	};
	static const float N[6][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 0, 1, 0 }, { 0, -1, 0 }, { 1, 0, 0 }, { -1, 0, 0 } };
	solid3();
	GX_Begin(GX_QUADS, GX_VTXFMT0, 24);
	for (int f = 0; f < 6; f++)
		for (int i = 0; i < 4; i++)
			v3(x + F[f][i][0] * w / 2, y + F[f][i][1] * h / 2, z + F[f][i][2] * d / 2, N[f][0], N[f][1], N[f][2], c);
	GX_End();
}

#define AROUND 14
#define RINGS 8
static float ca[AROUND + 1], sa[AROUND + 1], cb[RINGS + 1], sb[RINGS + 1];

static void tables(void)
{
	if (cb[0])
		return;
	for (int i = 0; i <= AROUND; i++) {
		ca[i] = cosf(i * 6.2831853f / AROUND);
		sa[i] = sinf(i * 6.2831853f / AROUND);
	}
	for (int i = 0; i <= RINGS; i++) {
		cb[i] = cosf(i * 3.1415927f / RINGS);
		sb[i] = sinf(i * 3.1415927f / RINGS);
	}
}

void wm_ball(float x, float y, float z, float rx, float ry, float rz, wm_color c)
{
	tables();
	solid3();
	for (int j = 0; j < RINGS; j++) {
		GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, (AROUND + 1) * 2);
		for (int i = 0; i <= AROUND; i++)
			for (int k = j; k <= j + 1; k++)
				v3(x + ca[i] * sb[k] * rx, y + cb[k] * ry, z + sa[i] * sb[k] * rz, ca[i] * sb[k], cb[k], sa[i] * sb[k], c);
		GX_End();
	}
}

void wm_cone(float x, float y, float z, float r1, float r2, float h, wm_color c)
{
	tables();
	solid3();
	float s = h > .001f ? (r1 - r2) / h : 0, l = 1 / sqrtf(1 + s * s);
	GX_Begin(GX_TRIANGLESTRIP, GX_VTXFMT0, (AROUND + 1) * 2);
	for (int i = 0; i <= AROUND; i++) {
		v3(x + ca[i] * r1, y, z + sa[i] * r1, ca[i] * l, s * l, sa[i] * l, c);
		v3(x + ca[i] * r2, y + h, z + sa[i] * r2, ca[i] * l, s * l, sa[i] * l, c);
	}
	GX_End();
	for (int e = 0; e < 2; e++) {
		float r = e ? r2 : r1;
		if (r < .001f)
			continue;
		GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT0, AROUND);
		for (int i = 0; i < AROUND; i++)
			v3(x + ca[i] * r, y + (e ? h : 0), z + sa[i] * r, 0, e ? 1 : -1, 0, c);
		GX_End();
	}
}

bool wm_project(float x, float y, float z, float *sx, float *sy)
{
	guVector p = { x, y, z };
	guVecMultiply(stack3[top3], &p, &p);
	guVecMultiply(view, &p, &p);
	if (p.z > -eye_dist_near)
		return false;
	*sx = (1 + p.x * persp[0][0] / -p.z) * WM_W / 2;
	*sy = (1 - p.y * persp[1][1] / -p.z) * WM_H / 2;
	return true;
}
