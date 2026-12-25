/* The picture: 854 x 480 logical, full screen on a wide TV, with bars above and below on a square one. */
#include <malloc.h>
#include <ogc/conf.h>
#include "core.h"

#define FIFO_SIZE (256 * 1024)
static GXRModeObj *mode;
static void *xfb[2];
static int which;
static bool wide = true, first = true;
static int scale = 100;
static float black;
bool video_fast;
u32 video_frames;

bool video_is_wide(void) { return wide; }

static void viewport(void)
{
	float W = mode->fbWidth, H = mode->efbHeight, w = W * scale / 100, h = H * scale / 100;
	if (!wide)
		h = h * 3 / 4;
	float x = (W - w) / 2, y = (H - h) / 2;
	GX_SetViewport(x, y, w, h, 0, 1);
	GX_SetScissor((u32)x, (u32)y, (u32)(w + .5f), (u32)(h + .5f));
}

void video_scale(int percent)
{
	scale = percent < 80 ? 80 : percent > 100 ? 100 : percent;
	if (mode)
		viewport();
}

void video_init(void)
{
	VIDEO_Init();
	mode = VIDEO_GetPreferredMode(NULL);
	wide = CONF_GetAspectRatio() == CONF_ASPECT_16_9;
	for (int i = 0; i < 2; i++)
		xfb[i] = MEM_K0_TO_K1(SYS_AllocateFramebuffer(mode));
	VIDEO_Configure(mode);
	VIDEO_ClearFrameBuffer(mode, xfb[0], COLOR_BLACK);
	VIDEO_ClearFrameBuffer(mode, xfb[1], COLOR_BLACK);
	VIDEO_SetNextFramebuffer(xfb[0]);
	VIDEO_SetBlack(true);
	VIDEO_Flush();
	VIDEO_WaitVSync();

	void *fifo = memalign(32, FIFO_SIZE);
	memset(fifo, 0, FIFO_SIZE);
	GX_Init(MEM_K0_TO_K1(fifo), FIFO_SIZE);
	GX_SetCopyClear((GXColor){ 0, 0, 0, 255 }, GX_MAX_Z24);
	float ys = GX_GetYScaleFactor(mode->efbHeight, mode->xfbHeight);
	GX_SetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
	GX_SetDispCopyDst(mode->fbWidth, GX_SetDispCopyYScale(ys));
	GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
	GX_SetFieldMode(mode->field_rendering, mode->viHeight == 2 * mode->xfbHeight ? GX_ENABLE : GX_DISABLE);
	GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
	GX_SetDither(GX_TRUE);
	GX_SetCullMode(GX_CULL_NONE);
	GX_SetDispCopyGamma(GX_GM_1_0);
	GX_CopyDisp(xfb[1], GX_TRUE);

	GX_ClearVtxDesc();
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
	GX_InvVtxCache();
	GX_InvalidateTexAll();
}

/* Draws on a corner of the picture to keep it as a texture. w, h: TV pixels, multiples of 4. */
void video_canvas(int w, int h)
{
	Mtx44 p;
	draw_reset();
	GX_SetViewport(0, 0, w, h, 0, 1);
	GX_SetScissor(0, 0, w, h);
	guOrtho(p, 0, h, 0, UX(w), 0, 10);
	GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
}

bool video_canvas_keep(Tex *t, int w, int h)
{
	int size = w * h * 2;
	void *d = memalign(32, size);
	if (d) {
		DCInvalidateRange(d, size);
		GX_DrawDone();
		GX_SetTexCopySrc(0, 0, w, h);
		GX_SetTexCopyDst(w, h, GX_TF_RGB565, GX_FALSE);
		GX_SetCopyFilter(GX_FALSE, NULL, GX_FALSE, NULL);
		GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
		GX_CopyTex(d, GX_TRUE);
		GX_PixModeSync();
		GX_DrawDone();
		GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
		DCInvalidateRange(d, size);
		tex_init(t, d, w, h, GX_TF_RGB565);
		GX_InvalidateTexAll();
	}
	viewport();
	draw_reset();
	return d != NULL;
}

void video_fade(float b) { black = b; }

void video_begin(void)
{
	/* The clear leaves black behind; bars and margins stay that way. */
	GX_InvVtxCache();
	viewport();
	draw_reset();
}

void video_end(void)
{
	if (black > 0) {
		draw_reset();
		wm_rect(0, 0, WM_W, WM_H, WM_RGBA(0, 0, 0, (int)(wm_clamp(black, 0, 1) * 255)));
	}
	GX_DrawDone();
	which ^= 1;
	GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
	GX_SetAlphaUpdate(GX_TRUE);
	GX_SetColorUpdate(GX_TRUE);
	GX_CopyDisp(xfb[which], GX_TRUE);
	GX_Flush();
	VIDEO_SetNextFramebuffer(xfb[which]);
	if (first) {
		VIDEO_SetBlack(false);
		first = false;
	}
	VIDEO_Flush();
	if (!video_fast)
		VIDEO_WaitVSync();
	video_frames++;
}

bool video_shot(const char *path)
{
	int w = mode->fbWidth, h = mode->efbHeight & ~3, size = w * h * 2;
	u16 *tiled = memalign(32, size), *flat = memalign(32, size + 32);
	if (!tiled || !flat) {
		free(tiled);
		free(flat);
		return false;
	}
	DCInvalidateRange(tiled, size);
	GX_DrawDone();
	GX_SetTexCopySrc(0, 0, w, h);
	GX_SetTexCopyDst(w, h, GX_TF_RGB565, GX_FALSE);
	GX_SetCopyFilter(GX_FALSE, NULL, GX_FALSE, NULL);
	GX_CopyTex(tiled, GX_FALSE);
	GX_PixModeSync();
	GX_DrawDone();
	GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
	DCInvalidateRange(tiled, size);
	const u16 *t = tiled;
	for (int by = 0; by < h; by += 4)
		for (int bx = 0; bx < w; bx += 4)
			for (int y = by; y < by + 4; y++)
				for (int x = bx; x < bx + 4; x++)
					flat[y * w + x] = *t++;
	bool ok = false;
	FILE *f = fopen(path, "wb");
	if (f) {
		u16 head[4] = { 0x574D, 0x5058, w, h };
		ok = fwrite(head, 1, 8, f) == 8 && fwrite(flat, 1, size, f) == (size_t)size;
		ok = fclose(f) == 0 && ok;
	}
	free(tiled);
	free(flat);
	return ok;
}
