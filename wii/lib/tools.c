#include "core.h"

int wm_rand(int n) { return n < 1 ? 0 : rand() % n; }
float wm_randf(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
float wm_clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
float wm_lerp(float a, float b, float t) { return a + (b - a) * t; }
float wm_approach(float v, float to, float step) { return v < to ? (v + step > to ? to : v + step) : (v - step < to ? to : v - step); }
float wm_dist(float a, float b, float c, float d) { return sqrtf((c - a) * (c - a) + (d - b) * (d - b)); }
bool wm_hit(float x1, float y1, float w1, float h1, float x2, float y2, float w2, float h2) { return x1 < x2 + w2 && x2 < x1 + w1 && y1 < y2 + h2 && y2 < y1 + h1; }
float wm_sin(float d) { return sinf(d * .017453293f); }
float wm_cos(float d) { return cosf(d * .017453293f); }
