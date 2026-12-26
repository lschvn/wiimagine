// Loutre Turbo: an otter in a floating kart, down a river, against the clock.
// Everything on the river comes from its distance `d`: the bends, the waves, the buoys, the trees.
#include "wiimagine.h"

#define HALF 7.0f     /* half the width of the river */
#define STEP 15       /* one thing to meet every 15 units */
#define GATE 420      /* a gate, and more time, every 420 units */
#define FAR 190

enum { TITLE, READY, RACE, OVER };
enum { NOTHING, WAVE, BUOYS, FISH };

typedef struct { float x, y, z, vx, vy, vz, life; wm_color c; } Drop;

static int state, score, best, gates, combo, stateTicks;
static float dist, speed, px, lean, height, vy, yaw, spin, stun, turbo, left_, roll_, camX;
static bool air, bigJump, boosting, record;
static int taken[64];
static Drop drops[90];
static int nextDrop;
static char message[48];
static float messageLife;
static wm_color messageColour;

static const char *const TUNE[] = {
	"@pulse v4 o4 g8 e8 g8 >c8< b8 g8 e8 g8  a8 f8 a8 >c8< a8 f8 c8 f8  g8 e8 g8 >c8 e8 c8< g8 e8  d8 g8 b8 >d8 c4< r4"
	"  g8 e8 g8 >c8< b8 g8 e8 g8  a8 f8 a8 >c8 f8 c8< a8 f8  e8 g8 >c8 e8 d8< b8 g8 b8  >c8< g8 e8 g8 c4 r4",
	"@triangle v8 o2 c4 g4 c4 g4  f4 >c4< f4 >c4<  c4 g4 c4 g4  g4 d4 c4 g4  c4 g4 e4 b4  f4 >c4< f4 a4  c4 e4 g4 d4  c4 g4 c4 r4",
	"@noise v2 o6 c16 r16 r8 c16 r16 c16 r16 c16 r16 r8 c16 r16 c16 c16", 0 };

static const char *const FISH_ART[] = {
	"....oooo...", ".o.oyyyyoo.", "oooyyyyyyyo", ".oyyyyyywyo", "oooyyyyyyyo", ".o.oyyyyoo.", "....oooo...", 0 };
static const wm_color FISH_COLOURS[] = { 'o', 0xE8862EFF, 'y', 0xFFC93CFF, 'w', 0x0B3B66FF, 0 };
static wm_sprite *fishArt;

/* ------------------------------------------------------------ the river */

static unsigned hash(int n)
{
	unsigned h = (unsigned)n * 2654435761u;
	h ^= h >> 15;
	h *= 2246822519u;
	return h ^ (h >> 13);
}
static float bend(float d) { return wm_sin(d * .62f) * 17 + wm_sin(d * 1.45f + 40) * 5; }

static int thing(int k)
{
	if (k < 4 || (k * STEP) % GATE < STEP) return NOTHING;
	int r = hash(k) % 10;
	if (r < 3) return WAVE;
	if (r < (k < 60 ? 6 : 8)) return BUOYS;
	return r < 9 ? FISH : NOTHING;
}
/** Where the i-th buoy or fish of thing k floats, across the river. */
static float lane(int k, int i)
{
	float x = (float)(hash(k * 7 + i * 31) % 100) / 100 * 2 * (HALF - 1.6f) - (HALF - 1.6f);
	if (thing(k) == FISH) return (float)(hash(k * 7) % 100) / 100 * 8 - 4 + (i - 1) * .7f;
	if (k > 90 && i == 0) x = wm_clamp(x + wm_sin(wm_time() * 90 + k * 50) * 2.4f, -HALF + 1.6f, HALF - 1.6f); /* it drifts */
	return x;
}
static int buoys(int k) { return k < 40 ? 1 : k < 110 ? 2 : 3; }

static float water(float d)
{
	float h = wm_sin(d * 14 + wm_time() * 70) * .1f;
	for (int k = (int)(d / STEP) - 1; k <= (int)(d / STEP) + 1; k++) {
		float t = (d - k * STEP) / 5;
		if (k > 0 && t > -1 && t < 1 && thing(k) == WAVE) h += (1 + wm_cos(t * 180)) * .8f;
	}
	return h;
}

/* ------------------------------------------------------------- the game */

static void say(const char *what, wm_color c)
{
	strncpy(message, what, sizeof message - 1);
	messageColour = c;
	messageLife = 1.3f;
}
static void splash(int n, float strength, wm_color c)
{
	for (int i = 0; i < n; i++) {
		drops[nextDrop] = (Drop){ px + wm_randf(-.8f, .8f), height + .2f, dist + wm_randf(-1, .6f),
			wm_randf(-.1f, .1f) * strength, wm_randf(.08f, .24f) * strength, wm_randf(-.05f, .2f), wm_randf(.5f, 1), c };
		nextDrop = (nextDrop + 1) % 90;
	}
}

void game_init(void)
{
	fishArt = wm_sprite_make(FISH_ART, FISH_COLOURS);
	state = TITLE;
	score = gates = combo = stateTicks = 0;
	dist = 30;
	speed = .3f;
	px = bend(dist);
	camX = px;
	lean = height = vy = yaw = spin = stun = roll_ = 0;
	turbo = .3f;
	left_ = 30;
	air = bigJump = boosting = record = false;
	best = wm_saved(0);
	messageLife = 0;
	nextDrop = 0;
	memset(taken, -1, sizeof taken);
	memset(drops, 0, sizeof drops);
	wm_music(TUNE, 152);
}

static void start(void)
{
	state = READY;
	stateTicks = 0;
	dist = 0;
	px = bend(0);
	speed = 0;
	wm_play(WM_SND_POWER);
	wm_event("Départ");
}

static void hurt(void)
{
	stun = 1.1f;
	speed *= .35f;
	combo = 0;
	boosting = false;
	splash(16, 1.4f, WM_WHITE);
	wm_play(WM_SND_HIT);
	wm_rumble(0, 220);
	say("Aïe !", 0xFF7A5CFF);
}

static void meet(int k)
{
	int kind = thing(k);
	float ahead = k * STEP - dist, x = px - bend(dist);
	if (kind == BUOYS && stun <= 0 && fabsf(ahead) < 1.1f) {
		for (int i = 0; i < buoys(k); i++)
			if (fabsf(x - lane(k, i)) < 1.5f && height < water(dist) + 1.5f) { hurt(); return; }
	}
	if (kind != FISH) return;
	for (int i = 0; i < 3; i++) {
		int id = k * 4 + i, slot = id % 64;
		if (taken[slot] == id || fabsf(ahead + i * 2.4f) > 1.2f || fabsf(x - lane(k, i)) > 1.7f) continue;
		taken[slot] = id;
		score += 50;
		turbo = wm_clamp(turbo + .12f, 0, 1);
		wm_play(WM_SND_COIN);
	}
}

static void land(void)
{
	air = false;
	height = water(dist);
	wm_play(WM_SND_SPLASH);
	splash(bigJump ? 22 : 10, bigJump ? 1.5f : 1, 0xE8F8FFFF);
	if (spin > 0 && spin < 300) { hurt(); say("Raté !", 0xFF7A5CFF); }
	else if (spin >= 300) {
		score += 300;
		turbo = wm_clamp(turbo + .3f, 0, 1);
		say("Pirouette ! +300", 0xC3EE4CFF);
		wm_play(WM_SND_POWER);
	} else if (!bigJump) speed *= .9f;
	spin = 0;
	bigJump = false;
}

static void race(wm_pad_t *p)
{
	float steer = p->dx, was = dist;
	if (steer == 0 && p->on && fabsf(p->roll) > 6) steer = wm_clamp(p->roll / 32, -1, 1);
	if (stun > 0) steer *= .3f;
	lean = wm_lerp(lean, steer, .16f);

	boosting = (p->held & WM_B) && turbo > 0 && stun <= 0;
	if (boosting) {
		turbo = wm_clamp(turbo - .0065f, 0, 1);
		if (stateTicks % 9 == 0) wm_sound(WM_NOISE, 900, 1500, 130, .16f);
	}
	speed = wm_approach(speed, boosting ? .98f : .62f + wm_clamp(gates * .012f, 0, .12f), boosting ? .018f : .007f);
	dist += speed;

	/* The current carries the kart along most of the bend, the player does the rest. */
	px += (bend(dist) - bend(was)) * .72f + lean * (.13f + speed * .13f);
	float side = px - bend(dist);
	if (fabsf(side) > HALF - 1) {
		px = bend(dist) + (side > 0 ? HALF - 1 : -HALF + 1);
		if (speed > .4f) { speed -= .022f; if (stateTicks % 5 == 0) splash(2, .8f, 0xE9CF92FF); }
	}

	float here = water(dist);
	if (!air) {
		height = here;
		float slope = water(dist + .6f) - water(dist - .6f);
		if ((p->pressed & WM_A) && stun <= 0) {
			bigJump = here > .45f;
			vy = bigJump ? .4f : .2f;
			air = true;
			wm_play(WM_SND_JUMP);
			if (here > 1.25f) {
				combo++;
				score += 100 * combo;
				turbo = wm_clamp(turbo + .2f, 0, 1);
				say(combo > 1 ? "Encore parfait !" : "Saut parfait !", 0xFFC93CFF);
			} else combo = 0;
		} else if (slope < -.32f && here > .9f && speed > .8f) { air = true; bigJump = true; vy = .17f; }
	} else {
		vy -= .0135f;
		height += vy;
		if ((p->pressed & WM_A) && bigJump && spin == 0 && vy > -.12f) spin = 1;
		if (spin > 0) spin = wm_clamp(spin + 11, 0, 360);
		if (height <= here && vy < 0) land();
	}
	if (!air && stateTicks % 3 == 0) splash(boosting ? 3 : 1, boosting ? 1.1f : .6f, 0xE8F8FFFF);

	for (int k = (int)(dist / STEP) - 1; k <= (int)(dist / STEP) + 1; k++) if (k > 0) meet(k);
	if (stun > 0) stun -= 1 / 60.f;

	if ((int)(dist / GATE) > gates) {
		gates = dist / GATE;
		int more = gates < 6 ? 12 - gates : 6;
		left_ += more;
		score += 500;
		static char bonus[32];
		strcpy(bonus, "+00 secondes");
		bonus[1] = more >= 10 ? '1' : '0';
		bonus[2] = '0' + more % 10;
		say(bonus, 0xC3EE4CFF);
		wm_play(WM_SND_WIN);
		wm_event("Porte passée");
	}
	if ((int)(dist / 10) > (int)(was / 10)) score += 10;

	float before = left_;
	left_ -= 1 / 60.f;
	if (left_ < 6 && (int)before != (int)left_) wm_play(WM_SND_CLICK);
	if (left_ <= 0) {
		left_ = 0;
		state = OVER;
		stateTicks = 0;
		record = score > best;
		if (record) { best = score; wm_save(0, best); }
		wm_play(record ? WM_SND_WIN : WM_SND_LOSE);
		wm_event("Fin de la course");
	}
}

void game_update(void)
{
	wm_pad_t *p = wm_pad(0);
	stateTicks++;
	if (state == TITLE) {
		dist += speed;
		px = bend(dist);
		height = water(dist);
		if (stateTicks > 20 && (p->pressed & WM_A)) start();
	} else if (state == READY) {
		height = water(dist);
		if (stateTicks == 1 || stateTicks == 45) wm_play(WM_SND_CLICK);
		if (stateTicks > 90) { state = RACE; stateTicks = 0; speed = .35f; say("Fonce !", 0xC3EE4CFF); wm_play(WM_SND_POWER); }
	} else if (state == RACE) race(p);
	else {
		speed = wm_approach(speed, .12f, .012f);
		dist += speed;
		px = wm_lerp(px, bend(dist), .04f);
		if (height > water(dist) + .1f) height -= .12f; else height = water(dist);
		if (stateTicks > 60 && (p->pressed & WM_A)) { wm_play(WM_SND_CLICK); wm_restart(); }
	}
	camX = wm_lerp(camX, px, .12f);
	if (messageLife > 0) messageLife -= 1 / 60.f;
	for (int i = 0; i < 90; i++) {
		Drop *d = &drops[i];
		if (d->life <= 0) continue;
		d->x += d->vx; d->y += d->vy; d->z += d->vz;
		d->vy -= .011f;
		d->life -= .028f;
	}
}

/* ---------------------------------------------------------- the pictures */

static void sky(void)
{
	float turn = (bend(dist + 60) - bend(dist)) * 3;
	wm_gradient(0, 0, WM_W, 250, 0x1C93DAFF, 0xBFEBFCFF);
	wm_circle(640 - turn, 92, 60, 0xFFF3C080);
	wm_circle(640 - turn, 92, 40, 0xFFF6D5FF);
	for (int i = 0; i < 6; i++) {
		float x = fmodf(i * 217 + dist * .1f - turn * 1.4f + 4000, 1140) - 140, y = 44 + (hash(i) % 90);
		wm_oval(x, y, 62, 17, 0xFFFFFFC8);
		wm_oval(x - 22, y - 13, 30, 20, 0xFFFFFFC8);
		wm_oval(x + 20, y - 17, 34, 25, 0xFFFFFFC8);
	}
	for (int i = 0; i < 9; i++) wm_oval(fmodf(i * 158 - turn * 2.2f + 4000, 1420) - 280, 246, 170, 46 + hash(i + 9) % 46, i % 2 ? 0x7CC5A6FF : 0x8FD2B4FF);
	wm_rect(0, 238, WM_W, 242, 0x8FD06AFF);
}

static void strip(float a, float b, bool light)
{
	float za = dist - a, zb = dist - b, xa = bend(a), xb = bend(b), ya = water(a), yb = water(b);
	wm_color blue = light ? 0x35B4EAFF : 0x2AA6DFFF;
	float crest = wm_clamp((ya + yb) * .5f - .35f, 0, 1);
	wm_quad3((float[]){ xa - HALF, ya, za }, (float[]){ xa + HALF, ya, za }, (float[]){ xb + HALF, yb, zb }, (float[]){ xb - HALF, yb, zb }, wm_mix(blue, 0xE6F9FFFF, crest * .8f));
	for (int s = -1; s <= 1; s += 2) {
		float in = s * (HALF - .2f), beach = s * (HALF + 1.6f), out = s * 80;
		wm_quad3((float[]){ xa + in, -.25f, za }, (float[]){ xa + beach, .55f, za }, (float[]){ xb + beach, .55f, zb }, (float[]){ xb + in, -.25f, zb }, light ? 0xF3DDA3FF : 0xEBD193FF);
		wm_quad3((float[]){ xa + beach, .55f, za }, (float[]){ xa + out, 1.6f, za }, (float[]){ xb + out, 1.6f, zb }, (float[]){ xb + beach, .55f, zb }, light ? 0x86CE46FF : 0x79C23BFF);
	}
}

static void bank(int i)
{
	float d = i * 6;
	for (int s = -1; s <= 1; s += 2) {
		unsigned h = hash(i * 2 + (s > 0));
		float off = HALF + 3.6f + h % 14, x = bend(d) + s * off, z = dist - d, k = .8f + (h >> 8) % 50 / 60.f;
		switch ((h >> 16) % 6) {
		case 0: case 1: case 2: /* a fir */
			wm_cone(x, .5f, z, .28f * k, .24f * k, 1.2f * k, 0x8A5A33FF);
			wm_cone(x, 1.4f * k, z, 1.6f * k, .5f * k, 1.9f * k, 0x2F8C46FF);
			wm_cone(x, 2.8f * k, z, 1.15f * k, 0, 2.1f * k, 0x3BA152FF);
			break;
		case 3: /* a round tree */
			wm_cone(x, .5f, z, .32f * k, .22f * k, 1.7f * k, 0x94623AFF);
			wm_ball(x, 3.2f * k, z, 1.6f * k, 1.5f * k, 1.6f * k, 0x67B83CFF);
			wm_ball(x - .5f * k, 4 * k, z + .3f, 1 * k, .9f * k, 1 * k, 0x83CF4FFF);
			break;
		case 4: /* a rock by the water */
			x = bend(d) + s * (HALF + 1);
			wm_ball(x, .5f, z, 1.1f * k, .8f * k, .9f * k, 0xA9B7BEFF);
			break;
		default: /* reeds */
			x = bend(d) + s * (HALF + .5f);
			for (int j = 0; j < 4; j++) wm_box(x + j * .3f * s, .9f + j % 2 * .3f, z + j * .25f, .1f, 1.7f, .1f, j % 2 ? 0x4C9A32FF : 0x63B23FFF);
		}
	}
}

static void meeting(int k)
{
	float d = k * STEP;
	int kind = thing(k);
	if (kind == BUOYS) {
		for (int i = 0; i < buoys(k); i++) {
			float x = bend(d) + lane(k, i), y = water(d);
			wm_push3(x, y, dist - d, 0, 0, wm_sin(wm_time() * 160 + k * 40 + i * 90) * 10, 1);
			wm_ball(0, .1f, 0, 1.05f, .5f, 1.05f, 0xF04A2EFF);
			wm_cone(0, .3f, 0, .75f, .5f, .75f, 0xF04A2EFF);
			wm_cone(0, 1.05f, 0, .5f, .3f, .55f, WM_WHITE);
			wm_cone(0, 1.6f, 0, .3f, .08f, .5f, 0xF04A2EFF);
			wm_ball(0, 2.2f, 0, .18f, .18f, .18f, 0xFFE27AFF);
			wm_pop3();
		}
	} else if (kind == FISH) {
		for (int i = 0; i < 3; i++) {
			float at = d + i * 2.4f;
			if (taken[(k * 4 + i) % 64] == k * 4 + i || at < dist - 1) continue;
			wm_push3(bend(at) + lane(k, i), water(at) + 1 + wm_sin(wm_time() * 200 + i * 60) * .18f, dist - at, wm_time() * 150 + i * 40, 0, 0, 1);
			wm_ball(0, 0, 0, .55f, .36f, .22f, 0xFFC93CFF);
			wm_cone(-.72f, -.3f, 0, .08f, .3f, .6f, 0xE8862EFF);
			wm_ball(.3f, .08f, .17f, .08f, .08f, .08f, 0x0B3B66FF);
			wm_pop3();
		}
	} else if (kind == WAVE) {
		wm_sun(.5f, .8f, .45f, .95f); /* foam has no dark side */
		for (int j = -6; j <= 6; j++) wm_ball(bend(d) + j * 1.08f, water(d), dist - d + (hash(k + j) % 5) * .12f, .8f, .1f + (j & 1) * .05f, .4f, WM_WHITE);
		wm_sun(.5f, .8f, .45f, .55f);
	}
}

static void gate(int n)
{
	float d = n * GATE, x = bend(d), z = dist - d;
	for (int s = -1; s <= 1; s += 2) for (int j = 0; j < 6; j++) wm_box(x + s * (HALF + .8f), .6f + j * 1.1f, z, .8f, 1.1f, .8f, j % 2 ? WM_WHITE : 0xF04A2EFF);
	for (int j = 0; j < 16; j++) wm_box(x - HALF - .4f + (j + .5f) * (2 * HALF + .8f) / 16, 6.8f, z, (2 * HALF + .8f) / 16, 1.3f, .7f, j % 2 ? 0x0B3B66FF : WM_WHITE);
}

static void otter(void)
{
	float wobble = stun > 0 ? stun * 660 : 0, slope = air ? wm_clamp(vy * 70, -24, 26) : (water(dist + 1) - water(dist - 1)) * 24;
	wm_push3(px, height + .15f, 0, -lean * 20 - spin + wobble, slope, -lean * 13, 1);
	/* the kart: a hull on two floats */
	for (int s = -1; s <= 1; s += 2) {
		wm_ball(s * 1.02f, .16f, 0, .4f, .34f, 1.7f, 0xFFC93CFF);
		wm_ball(s * 1.02f, .2f, -1.35f, .28f, .26f, .4f, 0xF04A2EFF);
		wm_cone(s * .45f, .55f, 1.35f, .2f, .26f, .42f, 0x44525AFF);
	}
	wm_box(0, .42f, 0, 1.6f, .42f, 2.3f, 0xE0402BFF);
	wm_ball(0, .5f, -1.15f, .8f, .34f, .85f, 0xE0402BFF);
	wm_box(0, .68f, -.95f, .34f, .12f, 1.3f, WM_WHITE);
	wm_box(0, 1, .85f, 1.3f, .7f, .2f, 0xB52C1BFF);
	wm_box(0, 1.5f, 1.2f, 1.9f, .1f, .45f, 0xFFC93CFF);
	if (boosting) {
		float f = .8f + wm_randf(0, .7f);
		for (int s = -1; s <= 1; s += 2) {
			wm_ball(s * .45f, .72f, 1.6f + f * .5f, .26f, .26f, f, 0xFF9A2EFF);
			wm_ball(s * .45f, .72f, 1.55f + f * .3f, .16f, .16f, f * .6f, 0xFFF1A8FF);
		}
	}
	/* the otter */
	wm_ball(0, 1.15f, .3f, .56f, .72f, .5f, 0x8A5A36FF);
	wm_ball(0, 1.12f, .02f, .4f, .56f, .34f, 0xE9CBA0FF);
	wm_push3(lean * .14f, 2.02f, .16f, lean * -16, 0, lean * -8, 1);
	wm_ball(0, 0, 0, .56f, .5f, .52f, 0x9A673FFF);
	wm_ball(0, -.14f, -.38f, .34f, .24f, .24f, 0xF1DAB4FF);
	wm_ball(0, -.04f, -.61f, .11f, .08f, .07f, 0x3A2517FF);
	for (int s = -1; s <= 1; s += 2) {
		wm_ball(s * .44f, .36f, .06f, .16f, .16f, .1f, 0x7A4C2BFF);
		wm_ball(s * .21f, .14f, -.43f, .15f, .16f, .1f, WM_WHITE);
		wm_ball(s * .2f, .14f, -.51f, .08f, .1f, .06f, 0x1D1A18FF);
	}
	wm_ball(0, .24f, .02f, .585f, .13f, .545f, 0x1598DCFF); /* its headband */
	wm_ball(.12f, .22f, .62f, .1f, .1f, .24f, 0x1598DCFF);
	wm_pop3();
	for (int s = -1; s <= 1; s += 2) wm_ball(s * .52f, 1.2f, -.3f, .16f, .16f, .46f, 0x8A5A36FF);
	wm_push3(0, .95f, -.72f, 0, 0, lean * -60, 1);
	wm_box(0, 0, 0, .72f, .12f, .1f, 0x37444BFF);
	wm_box(0, 0, 0, .12f, .5f, .1f, 0x37444BFF);
	wm_pop3();
	wm_ball(wm_sin(wm_time() * 260) * .16f, 1.05f, 1.35f, .19f, .16f, .75f, 0x7A4C2BFF);
	wm_pop3();
}

static void world(void)
{
	if (state == TITLE) {
		float a = 200 + wm_sin(wm_time() * 22) * 38; /* around the otter, to see its face */
		wm_3d(px + wm_sin(a) * 6.8f + .6f, height + 2.5f, wm_cos(a) * 6.8f, px + 2.1f, height + 1.3f, 0, 46);
	} else {
		float back = 8.6f + (boosting ? .9f : 0);
		wm_3d(camX * .75f + bend(dist - 8) * .25f, 4.7f + height * .45f, back, wm_lerp(px, bend(dist + 16), .55f), 1.2f + height * .3f, -14, boosting ? 62 : 55);
	}
	wm_sun(.5f, .8f, .45f, .55f);
	wm_fog(80, FAR, 0xBFE6D4FF);
	float from = floorf((dist - (state == TITLE ? 60 : 12)) / 2) * 2;
	if (state == TITLE) from = floorf((dist - 150) / 6) * 6;
	for (float d = from; d < dist + FAR;) {
		float step = fabsf(d - dist) < 54 || fmodf(d, 6) != 0 ? 2 : 6;
		strip(d, d + step, (int)floorf(d / 6) & 1);
		d += step;
	}
	int first = (state == TITLE ? dist - 110 : dist - 8) / 6, last = (dist + (state == TITLE ? 60 : 165)) / 6;
	for (int i = first; i <= last; i++) bank(i);
	for (int k = first * 6 / STEP; k <= (dist + 170) / STEP; k++) if (k > 0) meeting(k);
	int g = (int)((dist + 4) / GATE) + (fmodf(dist + 4, GATE) > 12);
	for (int n = g < 1 ? 1 : g; n * GATE < dist + FAR; n++) gate(n);
	for (int i = 0; i < 90; i++) {
		Drop *p = &drops[i];
		if (p->life > 0) wm_box(p->x, p->y, dist - p->z, .2f * p->life + .05f, .2f * p->life + .05f, .2f, p->c);
	}
	/* its shadow on the water */
	if (height > water(dist) + .3f) wm_ball(px, water(dist) + .06f, 0, 1.2f, .04f, 1.5f, 0x1B6E9CFF);
	otter();
	wm_2d();
}

static void panel(float x, float y, float w, float h)
{
	wm_round(x, y + 4, w, h, 20, 0x0B3B6640);
	wm_round(x, y, w, h, 20, 0xFFFFFFE8);
}

void game_draw(void)
{
	sky();
	world();

	if (state == TITLE) {
		wm_title(250, 46, 74, WM_CENTER, 0xFFC93CFF, 0x0B3B66FF, "Loutre");
		wm_title(276, 114, 74, WM_CENTER, WM_WHITE, 0x0B3B66FF, "Turbo");
		panel(56, 226, 392, 112);
		wm_text(252, 240, 20, WM_CENTER, 0x0B3B66FF, "Croix, ou penche la Wiimote : diriger");
		wm_text(252, 270, 20, WM_CENTER, 0x0B3B66FF, "A sur une vague : grand saut");
		wm_text(252, 300, 20, WM_CENTER, 0x0B3B66FF, "B : turbo, grâce aux poissons");
		if (stateTicks % 60 < 42) wm_title(252, 354, 30, WM_CENTER, WM_WHITE, 0x0B3B66FF, "Appuie sur A");
		if (best) wm_title(812, 34, 24, WM_RIGHT_ALIGN, WM_WHITE, 0x0B3B66FF, "Record : %d", best);
		return;
	}

	/* the score, the clock, the turbo */
	panel(34, 28, 178, 62);
	wm_text(52, 34, 18, WM_LEFT_ALIGN, 0x55666FFF, "Points");
	wm_text(52, 53, 28, WM_LEFT_ALIGN, 0x0B3B66FF, "%d", score);
	bool hurry = left_ < 6 && state == RACE;
	wm_title(427, 22, hurry ? 62 + fmodf(left_, 1) * 14 : 58, WM_CENTER, hurry ? 0xFF7A5CFF : WM_WHITE, 0x0B3B66FF, "%d", (int)ceilf(left_));
	panel(612, 28, 208, 62);
	wm_sprite_draw(fishArt, 648, 59, 4, 0, false);
	wm_round(684, 48, 118, 22, 11, 0xC3D3DBFF);
	if (turbo > .04f) wm_round(684, 48, wm_clamp(118 * turbo, 22, 118), 22, 11, boosting ? 0xFF9A2EFF : 0x6CC324FF);

	if (state == READY) wm_title(427, 170, 96, WM_CENTER, 0xFFC93CFF, 0x0B3B66FF, "%d", 2 - (stateTicks - 1) / 45 > 0 ? 2 - (stateTicks - 1) / 45 : 1);
	if (messageLife > 0 && state == RACE) {
		float pop = wm_clamp((1.3f - messageLife) * 8, 0, 1);
		wm_title(427, 128 - (1 - pop) * 14, 30 + pop * 12, WM_CENTER, wm_alpha(messageColour, wm_clamp(messageLife * 3, 0, 1)), wm_alpha(0x0B3B66FF, wm_clamp(messageLife * 3, 0, 1)), "%s", message);
	}
	if (state == OVER) {
		float t = wm_clamp(stateTicks / 18.f, 0, 1);
		wm_rect(0, 0, WM_W, WM_H, wm_alpha(0x0B3B66FF, t * .45f));
		wm_push(0, (1 - t) * 60, 0, 1);
		panel(237, 112, 380, 252);
		wm_text(427, 132, 34, WM_CENTER, 0x0A5F96FF, record ? "Nouveau record !" : "Temps écoulé");
		wm_text(427, 182, 66, WM_CENTER, 0x0B3B66FF, "%d", score);
		wm_text(427, 266, 22, WM_CENTER, 0x55666FFF, "Record : %d", best);
		wm_text(427, 296, 22, WM_CENTER, 0x55666FFF, gates > 1 ? "%d portes passées" : "%d porte passée", gates);
		wm_pop();
		if (stateTicks > 60 && stateTicks % 60 < 42) wm_title(427, 394, 30, WM_CENTER, WM_WHITE, 0x0B3B66FF, "A pour rejouer");
	}
}
