// Decors d'arene de Hoenn, calcules en volume (lancer de rayons sur champs de
// distance) puis convertis en pixel art par ../make_hoenn_arenas.py.
// Usage : scenes <0..7> <sortie.raw>  -> 233x233x3 octets
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
using std::max; using std::min;
struct V { float x, y, z; };
static V operator+(V a, V b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
static V operator-(V a, V b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
static V operator*(V a, V b) { return {a.x*b.x, a.y*b.y, a.z*b.z}; }
static V operator*(V a, float s) { return {a.x*s, a.y*s, a.z*s}; }
static float dot(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static float len(V a) { return sqrtf(dot(a, a)); }
static V norm(V a) { return a * (1 / (len(a) + 1e-9f)); }
static float cl(float v, float a = 0, float b = 1) { return v < a ? a : v > b ? b : v; }
static float ss(float a, float b, float v) { v = cl((v - a) / (b - a)); return v * v * (3 - 2 * v); }
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static V mix(V a, V b, float t) { return a + (b - a) * t; }
static float fr(float v) { return v - floorf(v); }
static float hsh(int x, int y, int z) { uint32_t h = x * 374761393u + y * 668265263u + z * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffff) / 65535.f; }
static float ns(V p) {
  int x = (int)floorf(p.x), y = (int)floorf(p.y), z = (int)floorf(p.z); float u = p.x - x, v = p.y - y, w = p.z - z;
  u = u*u*(3-2*u); v = v*v*(3-2*v); w = w*w*(3-2*w);
  auto L = [&](int k) { return mix(mix(hsh(x,y,k), hsh(x+1,y,k), u), mix(hsh(x,y+1,k), hsh(x+1,y+1,k), u), v); };
  return mix(L(z), L(z+1), w);
}
static float fb(V p, int o = 4) { float a = .5f, s = 0; for (int i = 0; i < o; i++) { s += a * ns(p); p = p * 2.03f + V{7.1f, 3.3f, 5.7f}; a *= .5f; } return s / (1 - a * 2 + 1e-9f) ; }
static float rid(V p, int o = 4) { float a = .5f, s = 0; for (int i = 0; i < o; i++) { s += a * (1 - fabsf(2 * ns(p) - 1)); p = p * 2.1f + V{3.1f, 9.3f, 1.7f}; a *= .5f; } return s; }
static float box(V p, V b, float r = .02f) { V q = {fabsf(p.x)-b.x+r, fabsf(p.y)-b.y+r, fabsf(p.z)-b.z+r}; return len({max(q.x,0.f), max(q.y,0.f), max(q.z,0.f)}) + min(max(q.x, max(q.y, q.z)), 0.f) - r; }
static float cyl(V p, float r, float h, float e = .03f) { float a = hypotf(p.x, p.z) - r + e, b = fabsf(p.y) - h + e; return min(max(a, b), 0.f) + hypotf(max(a, 0.f), max(b, 0.f)) - e; }
static float seg(V p, V a, V b, float r) { V q = p - a, d = b - a; float t = cl(dot(q, d) / dot(d, d)); return len(q - d * t) - r; }
static float hexa(V p, float r, float h) { float x = fabsf(p.x), z = fabsf(p.z); float d = max(x * .866f + z * .5f, z) - r; return max(d, fabsf(p.y) - h) ; }
// voronoi 2D : distance au bord et identifiant de cellule
static float voro(float x, float y, float &id, float *cx = 0, float *cy = 0) {
  int ix = (int)floorf(x), iy = (int)floorf(y); float a = 9, b = 9; id = 0;
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { float px = ix+i + .15f + .7f*hsh(ix+i, iy+j, 1), py = iy+j + .15f + .7f*hsh(ix+i, iy+j, 2), d = hypotf(px - x, py - y); if (d < a) { b = a; a = d; id = hsh(ix+i, iy+j, 3); if (cx) { *cx = px; *cy = py; } } else if (d < b) b = d; }
  return b - a;
}
static int S; static constexpr float PX = 2.5f, PZ = 6.23f, PR = 1.0975f, PH = .16f, CAM = 2.36f, TAU = 6.2831853f;
struct Hit { float d; int m; };
static void add(Hit &h, float d, int m) { if (d < h.d) h = {d, m}; }
enum { FLOOR = 1, PAD, WALL, A, B, C, D, EM1, EM2, LIQ };
static float room(V p, float w, float h, float zb) { return min(w - fabsf(p.x), min(h - p.y, zb - p.z)); }

static Hit map(V p) {
  Hit h = {60, 0};
  V q = p; q.x = fabsf(p.x) * PZ / max(p.z, 3.f) - PX; q.z -= PZ; q.y -= PH * .5f; add(h, cyl(q, PR, PH * .5f, .035f) * .8f, PAD);
  V s = p; s.x = fabsf(p.x); const float side = p.x < 0 ? 0.f : 7.f;
  switch (S) {
  case 0: {
    add(h, p.y + .03f * fb(p * 1.7f, 3) - .02f, FLOOR);
    float r = room(p, 8.8f, 8.2f, 17.f), n1 = fb(p * .5f, 3); if (r < 5) { r -= 2.7f * n1 + 1.1f * rid({p.x * .7f, p.y * .95f, p.z * .7f}, 4) ; r *= .5f; } else r = 1.1f;
    float mouth = 3.5f + 1.5f * (fb(p * .8f, 3) - .5f) * 2 - hypotf(p.x - .3f, (p.y - 1.7f) * .82f); if (p.z > 11) r = max(r, mouth * .6f); add(h, r, WALL);
    for (int i = 0; i < 12; i++) { float a = hsh(i, 15, 1), b = hsh(i, 15, 2), c = hsh(i, 15, 3); V o = p - V{(i & 1 ? 1 : -1) * (5.5f + 1.5f * a), .5f + 1.1f * c, 6.4f + .78f * i}; float u = a * 3, w = (b - .5f) * .9f; o = {o.x * cosf(u) - o.z * sinf(u), o.y, o.x * sinf(u) + o.z * cosf(u)}; o = {o.x * cosf(w) - o.y * sinf(w), o.x * sinf(w) + o.y * cosf(w), o.z}; float d = box(o, {.6f + .5f * b, 1.1f + 1.3f * c, .6f + .4f * a}, .1f); if (d < 1) d -= .32f * rid(p * 1.3f, 3) - .12f; add(h, d * .6f, A); }
    for (int i = 0; i < 9; i++) { float a = hsh(i, 5, 1), b = hsh(i, 5, 2), c = hsh(i, 5, 3); V k = {(i & 1 ? 1 : -1) * (4.4f + 1.7f * a), .05f, 4.2f + 10 * b}; float R = .25f + .55f * c; V o = p - k; o.y *= 1.25f; float d = len(o) - R; if (d < .8f) d -= .28f * rid(p * 1.8f, 3) - .1f; add(h, d * .6f, A); }
    for (int i = 0; i < 7; i++) { V k = {-5.1f + .27f * i + (i > 3 ? 9.1f : 0), .2f, 11.4f - .5f * (i % 3)}; V o = p - k; float t = (i - (i > 3 ? 5.f : 1.5f)) * .28f; o = {o.x * cosf(t) - o.y * sinf(t), o.x * sinf(t) + o.y * cosf(t), o.z}; add(h, max(hexa(o, .15f, 1.f), o.y * .55f + hypotf(o.x, o.z) - .36f) * .8f, EM1); }
    break; }
  case 1: {
    add(h, p.y, FLOOR); add(h, room(p, 8, 7, 15.5f) - .03f * (fr(p.y * 1.6f) < .06f), WALL);
    for (int i = 0; i < 3; i++) { float y = .75f + i * .5f; add(h, seg(s, {0, y, 10.2f}, {5.2f, y, 10.2f}, .045f), i == 1 ? B : A); add(h, seg(s, {5.2f, y, 10.2f}, {5.2f, y, 2.f}, .045f), i == 1 ? B : A); }
    add(h, cyl(s - V{5.2f, .95f, 10.2f}, .15f, .98f), C); add(h, box(s - V{5.05f, 1.25f, 10.05f}, {.17f, .62f, .17f}, .06f), A);
    for (int i = 0; i < 3; i++) { V k = {2.1f + i * 2.f, 2.7f, 13.f - (i & 1) * .7f}; add(h, seg(s, k + V{0, -.75f, 0}, k + V{0, .55f, 0}, .36f), D); add(h, seg(s, k + V{0, .8f, 0}, k + V{0, 4.4f, 0}, .025f), C); }
    add(h, box(s - V{0, 5.75f, 9.2f}, {6.4f, .06f, .06f}), C); add(h, box(s - V{0, 6.15f, 9.2f}, {6.4f, .06f, .06f}), C); { V o = s; o.x = fr(s.x / .8f + .5f) * .8f - .4f; add(h, seg(o - V{0, 0, 9.2f}, {-.4f, 5.75f, 0}, {.4f, 6.15f, 0}, .03f), C); }
    for (float x : {1.5f, 4.2f}) { add(h, box(s - V{x, 5.4f, 9.2f}, {.42f, .2f, .3f}, .05f), C); add(h, box(s - V{x, 5.18f, 9.2f}, {.34f, .04f, .24f}), EM1); }
    add(h, box(s - V{7.5f, 3.4f, 9}, {.45f, 3.6f, .45f}), WALL);
    break; }
  case 2: {
    add(h, p.y, FLOOR); add(h, room(p, 8.2f, 7.4f, 16) - .05f * (fr(p.y * .55f) < .05f || fr(p.z * .4f) < .04f), WALL);
    for (float x : {-5.f, 0.f, 5.f}) {
      V o = p - V{x, 0, 13.2f}; float R = 1.35f + .09f * (fr(o.y * 2.2f) < .5f); add(h, cyl(o - V{0, 2.6f, 0}, R, 1.9f, .1f) * .8f, A); add(h, cyl(o - V{0, .35f, 0}, 1.75f, .35f, .06f), B); add(h, cyl(o - V{0, 4.75f, 0}, 1.6f, .3f, .1f), B); add(h, cyl(o - V{0, 6.3f, 0}, .5f, 1.4f), B);
      for (float y : {1.35f, 3.9f}) add(h, cyl(o - V{0, y, 0}, 1.47f, .07f), EM1);
      add(h, cyl(o - V{0, 2.62f, 0}, 1.475f, .32f), EM2);
    }
    for (int i = 0; i < 3; i++) add(h, seg(s, {7.4f - i * .42f, 5.9f + (i & 1) * .3f, 0}, {7.4f - i * .42f, 5.9f + (i & 1) * .3f, 16}, .17f), C);
    { V o = s; o.z = fr(p.z / 3.4f) * 3.4f - 1.7f; add(h, box(o - V{7.9f, 2.6f, 0}, {.35f, 2.6f, .5f}, .05f), B); add(h, box(o - V{7.52f, 2.4f, 0}, {.04f, 1.5f, .07f}), EM1); }
    add(h, box(s - V{4.95f, .04f, 8}, {.09f, .06f, 9}), EM1);
    { V o = p - V{0, 0, 11.9f}; o.y += .5f * (ns({p.x * 1.6f, 1, 1}) - .5f) + .22f * (ns({p.x * 6, 4, 1}) - .5f); o.z += .5f * (ns({p.x * 2, 9, 1}) - .5f); add(h, seg({fabsf(o.x), o.y, o.z}, {1.45f, 3.05f, .6f}, {3.65f, 3.05f, .6f}, .022f) * .6f, LIQ); }
    break; }
  case 3: {
    float pl = max(fabsf(p.x) - 4.75f - .5f * (ns(p * 1.3f) - .5f), p.z - 10.6f - .6f * (ns(p * 1.1f) - .5f)); add(h, max(p.y, pl) * .8f, FLOOR); add(h, p.y + .42f, LIQ);
    float r = room(p, 9.6f, 8.6f, 18.5f); if (r < 5) { r -= 3.2f * fb(p * .4f, 3) + 1.0f * rid({p.x * .8f, p.y * .45f, p.z * .8f}, 4); r *= .55f; } else r = 1.2f; add(h, r, WALL);
    if (s.x > 6.0f && s.x < 9.4f) { float ix = floorf(s.x / .72f), z = p.z + (((int)ix) & 1) * .4f, iz = floorf(z / .8f); float H = -.2f + (s.x - 5.9f) * 1.5f * (.45f + 1.0f * hsh((int)ix, (int)iz, (int)side)); V o = {s.x - (ix + .5f) * .72f, p.y, z - (iz + .5f) * .8f}; add(h, hexa(o - V{0, H - 3, 0}, .37f, 3.f) * .55f, A); }
    for (float x : {-3.6f, 3.1f}) add(h, box(p - V{x + .25f * sinf(p.y * 1.4f), 3, 16.1f}, {.5f + .25f * ns({p.y, x, 1}), 4.4f, .35f}, .2f) * .7f, EM1);
    break; }
  case 4: {
    add(h, p.y, FLOOR); float r = room(p, 7.8f, 7.2f, 15.6f);
    float ax = fabsf(p.x) < 1.7f ? fabsf(p.x) : fabsf(fabsf(p.x) - 3.5f), wy = p.y - 4.3f, win = max(ax - 1.15f, wy > 0 ? hypotf(ax, wy) - 1.15f : 1.5f - p.y); if (p.z > 14) r = max(-(win) , r) ; add(h, p.z > 14 && win < 0 ? 16.3f - p.z : r, p.z > 15.9f ? EM1 : WALL);
    if (win < .2f && p.z > 14) { add(h, box({ax, p.y - 3.4f, p.z - 15.75f}, {.045f, 2.2f, .05f}), C); add(h, box({0, fr((p.y - 1.5f) / .95f) * .95f - .47f, p.z - 15.75f}, {3, .035f, .05f}), C); }
    if (p.z > 14) add(h, max(fabsf(win) - .09f, fabsf(p.z - 15.45f) - .18f), C);
    { V o = s; float iz = floorf((p.z + .4f) / 3.3f); o.z = p.z + .4f - (iz + .5f) * 3.3f; o.x -= 5.9f; float a = atan2f(o.z, o.x), fl = .028f * cosf(a * 14); add(h, cyl({o.x, o.y - 3.2f, o.z}, .44f + fl, 2.75f) * .8f, A); add(h, box({o.x, o.y - .22f, o.z}, {.66f, .22f, .66f}, .04f), A); add(h, cyl({o.x, o.y - .52f, o.z}, .57f, .1f, .08f), A); add(h, box({o.x, o.y - 6.1f, o.z}, {.68f, .2f, .68f}, .05f), A); }
    add(h, box(s - V{5.9f, 6.7f, 8}, {.62f, .42f, 9}, .05f), A); { V o = p; o.z = fr((p.z + .4f) / 3.3f) * 3.3f - 1.65f; add(h, box({p.x, p.y - 6.85f, o.z}, {6, .3f, .28f}, .04f), B); }
    add(h, box({p.x, p.y - .55f, p.z - 15.5f}, {8, .55f, .14f}), B); add(h, box({p.x, p.y - 1.14f, p.z - 15.45f}, {8, .06f, .24f}), C);
    break; }
  case 5: {
    float e = max(fabsf(p.x) - 6.3f, p.z - 11.6f); add(h, max(p.y, e), FLOOR); add(h, max(fabsf(p.y + .35f) - .22f, e - .28f), A); add(h, max(p.y + .5f, e + .4f + .9f * fb(p * .8f, 3) + max(0.f, -p.y - .5f) * .35f) * .6f, WALL);
    { V o = s; float k = 0; for (float z : {4.9f, 8.1f, 11.2f}) { float H = k == 1 && p.x < 0 ? 1.35f : k == 2 && p.x > 0 ? 2.2f : 5.2f; k++; o = s - V{5.7f, 0, z}; float a = atan2f(o.z, o.x); float d = cyl(o - V{0, H * .5f + .3f, 0}, .36f + .022f * cosf(a * 12), H * .5f); if (H < 5) d = max(d, p.y - H - .25f + .5f * ns(p * 4)); add(h, d * .8f, A); add(h, box(o - V{0, .16f, 0}, {.56f, .16f, .56f}, .04f), A); if (H > 5) add(h, box(o - V{0, 5.6f, 0}, {.58f, .18f, .58f}, .05f), A); } }
    add(h, box(p - V{-5.7f, 6.02f, 6.5f}, {.6f, .26f, 2.4f}, .05f), A);
    { V o = p; o.x = fr(p.x / .62f) * .62f - .31f; if (fabsf(p.x) < 5) add(h, cyl({o.x, p.y - .42f, p.z - 11.35f}, .1f + .05f * sinf(p.y * 7.5f), .4f) * .7f, A); add(h, box({p.x, p.y - .88f, p.z - 11.35f}, {5.2f, .08f, .2f}), A); add(h, box({p.x, p.y - .05f, p.z - 11.35f}, {5.2f, .08f, .2f}), A); }
    break; }
  case 6: {
    add(h, p.y, FLOOR);
    for (int i = 0; i < 3; i++) { float z = 9.6f + i * 4.6f, w = 4.7f, H = 5.4f; V o = p - V{0, H * .5f, z}; float d = max(box(o, {w + .38f, H * .5f + .38f, .26f}, .04f), -box(o + V{0, .3f, 0}, {w, H * .5f + .3f, 1}, .0f)); add(h, d, A); V f = o - V{0, 0, -.27f}; float g = max(box(f, {w + .1f, H * .5f + .1f, .03f}, 0), -box(f + V{0, .3f, 0}, {w, H * .5f + .3f, 1}, 0)); add(h, g, EM1); }
    for (int i = 0; i < 8; i++) { V k = {(i & 1 ? 1 : -1) * (5.9f + .8f * hsh(i, 8, 1)), 1.6f + 3.2f * hsh(i, 8, 2), 6 + 1.15f * i}; V o = p - k; float t = .5f * (hsh(i, 8, 3) - .5f), R = .22f + .22f * hsh(i, 8, 4); o = {o.x * cosf(t) - o.y * sinf(t), o.x * sinf(t) + o.y * cosf(t), o.z}; add(h, (fabsf(o.x) + fabsf(o.z) + fabsf(o.y) * .34f - R) * .6f, B); }
    { V o = p - V{0, 2.9f, 21.5f}; add(h, len(o) - 1.25f, EM2); }
    break; }
  case 7: {
    float e = max(fabsf(p.x) - 4.9f, p.z - 10.8f); add(h, max(p.y, e) , FLOOR); add(h, max(fabsf(p.y + .12f) - .1f, e - .14f), A); add(h, p.y + .3f, LIQ); add(h, room(p, 8.6f, 8.2f, 17), WALL);
    { V o = s; float iz = floorf((p.z + .3f) / 3.6f); o.z = p.z + .3f - (iz + .5f) * 3.6f; o.x -= 6.4f; float a = atan2f(o.z, o.x); add(h, cyl({o.x, o.y - 3.5f, o.z}, .5f + .03f * cosf(a * 14), 4) * .8f, A); add(h, cyl({o.x, o.y - .02f, o.z}, .74f, .3f, .08f), A); add(h, cyl({o.x, o.y - 6.6f, o.z}, .74f, .2f, .08f), A); add(h, box({o.x, o.y - 7.2f, o.z}, {.8f, .42f, 2}, .05f), A); }
    { float x = fabsf(p.x) < 1.75f ? fabsf(p.x) : fabsf(fabsf(p.x) - 3.5f); add(h, box({x, p.y - 2.7f, p.z - 16.5f + .1f * ns({p.x * 7, p.y * .8f, 1})}, {.95f, 3.1f, .12f}, .1f) * .7f, EM1); add(h, box({x, p.y - 5.95f, p.z - 16.3f}, {1.2f, .2f, .45f}, .05f), A); add(h, box({x - 1.35f, p.y - 3, p.z - 16.5f}, {.22f, 4, .4f}, .04f), A); }
    break; } }
  return h;
}
static V nrm(V p, float e = .004f) { auto f = [&](V d) { return map(p + d).d; }; return norm({f({e,0,0}) - f({-e,0,0}), f({0,e,0}) - f({0,-e,0}), f({0,0,e}) - f({0,0,-e})}); }

static V sky(V d) {
  if (S == 0) { V c = mix(V{1.5f, 1.1f, .66f}, V{.42f, .74f, 1.15f}, ss(-.02f, .3f, d.y)); float a = atan2f(d.x, d.z), H = .05f + .1f * ss(.45f, .55f, ns({a * 9 + 3, 1, 1})) + .02f * ns({a * 40, 2, 1}); if (d.y < H) c = mix(V{.62f, .34f, .2f}, V{.95f, .62f, .4f}, ss(-.02f, .12f, d.y + .03f * sinf(d.y * 160))); if (d.y < 0) c = {.9f, .62f, .38f}; return c; }
  if (S == 5) {
    V lo = {.86f, .92f, .98f}, hi = {.13f, .38f, .8f}; float t = powf(cl(d.y * 2.6f), .5f); V c = mix(lo, hi, t); V sun = norm({.42f, .3f, 1}); float s = max(0.f, dot(d, sun)); c = c + V{1, .74f, .42f} * (.3f * powf(s, 14) + .9f * powf(s, 260));
    float n = fb({d.x / (d.y + .16f) * 1.5f, 3, d.z / (d.y + .16f) * .8f}, 5), k = ss(.54f, .72f, n) * ss(0, .12f, d.y); c = mix(c, mix(V{.68f, .68f, .8f}, V{1.05f, .97f, .9f}, ss(.5f, .8f, fb({d.x / (d.y + .16f) * 1.5f + .12f, 3.1f, d.z / (d.y + .16f) * .8f}, 5) + .1f)), k * .8f);
    for (int i = 0; i < 2; i++) { float a = atan2f(d.x, d.z), H = (i ? .01f : .035f) + .16f * rid({a * (i ? 5 : 3) + i * 7, 1, 2}, 4) * (i ? .8f : 1); if (d.y < H - .06f) { float sn = ss(.02f, .1f, d.y + .05f * fb({a * 30, d.y * 40, 1}, 3)); V m = mix(V{.36f, .44f, .62f}, V{.95f, .93f, .97f}, sn); c = mix(m, lo, i ? .25f : .5f); } }
    float y = d.y - .012f * (fb({d.x * 14, 5, 1}, 4) - .5f) * 6; if (y < .012f) { float z = 3 / max(.02f, .06f - d.y); V q = {d.x * z * .5f, 0, z * .5f}; float a = fb(q, 5), b = fb(q + V{.35f, 0, .25f}, 5); V k2 = mix(V{.6f, .7f, .92f}, V{1.12f, 1.06f, 1.02f}, cl(.55f + (a - b) * 3.2f + (a - .5f) * 1.2f)); c = mix(k2, lo, ss(18, 60, z) * .7f); }
    return V{powf(c.x, 1.9f), powf(c.y, 1.8f), powf(c.z, 1.6f)} * .95f;
  }
  if (S == 6) { float n = fb(d * 3.2f, 5), m = fb(d * 5 + V{9, 2, 4}, 5); V c = V{.035f, .02f, .09f} + V{.34f, .07f, .42f} * powf(cl(n * 1.5f - .42f), 1.6f) + V{.05f, .16f, .42f} * powf(cl(m * 1.6f - .5f), 1.7f); V q = d * 260; if (hsh((int)floorf(q.x), (int)floorf(q.y), (int)floorf(q.z)) > .9992f) c = c + V{.9f, .9f, 1.1f}; return c; }
  return {0, 0, 0};
}
struct Mat { V c; float refl, spec; V em; };
static float lines(V p, float w = .05f) { // trace du terrain : cadre, ligne mediane, cercle
  float x = fabsf(p.x), z = p.z - PZ, r = hypotf(p.x, z), d = min(fabsf(r - 1.15f), r > 1.15f ? x : 9.f); d = max(d, 0.f); float in = max(x - 4.05f, fabsf(z + .34f) - 3.39f); if (in > 0) d = 9; return 1 - ss(w, w + .025f, min(d, fabsf(in)));
}
static Mat mat(V p, V n, int m) {
  Mat r = {{.5f, .5f, .5f}, 0, .15f, {0, 0, 0}}; float f = .5f + .7f * (fb(p * 1.5f, 3) - .5f), g = .5f + .3f * (fb(p * 6, 2) - .5f), id;
  if (m == PAD) {
    V q = {fabsf(p.x) * PZ / p.z - PX, 0, p.z - PZ}; float R = hypotf(q.x, q.z) / PR; static const V top[8] = {{.4f,.34f,.27f},{.5f,.1f,.09f},{.13f,.15f,.2f},{.13f,.1f,.1f},{.72f,.66f,.56f},{.74f,.76f,.8f},{.16f,.09f,.27f},{.5f,.68f,.72f}}, rim[8] = {{.62f,.54f,.42f},{.85f,.8f,.7f},{.85f,.62f,.12f},{.3f,.2f,.17f},{.55f,.2f,.13f},{.45f,.56f,.75f},{.62f,.36f,.8f},{.85f,.93f,.93f}};
    r.c = top[S] * (.75f + .5f * f) * (.9f + .2f * g); r.spec = .3f; if (n.y > .7f) { if (R > .86f) r.c = rim[S] * (.8f + .4f * g); else if (R > .5f && R < .54f) r.c = rim[S] * .75f; } else r.c = r.c * .7f;
    if (S == 2 && R > .9f && n.y > .7f && R < .95f) r.em = V{1, .7f, .15f} * 1.1f; if (S == 6 && R > .9f && n.y > .7f && R < .95f) r.em = V{.85f, .35f, 1} * 1.0f; if (S == 3 && n.y > .7f && R < .86f) { float e = voro(p.x * 3.2f, p.z * 3.2f, id); r.em = V{1.5f, .38f, .05f} * (1 - ss(.0f, .07f, e)) * ss(.3f, .6f, f) ; } r.refl = S == 2 || S == 6 ? .12f : S == 7 || S == 4 ? .08f : 0; return r;
  }
  switch (S) {
  case 0: if (m == EM1) { r.c = V{.75f, .42f, .12f} * (.6f + .7f * g); r.em = V{.5f, .22f, .03f} * .55f; r.spec = .9f; break; }
    if (m == FLOOR) { float e = voro(p.x * .62f + .3f * f, p.z * .62f, id); r.c = mix(V{.42f, .34f, .27f}, V{.56f, .46f, .37f}, f) * (.82f + .3f * id) * (.8f + .4f * g) * mix(.55f, 1.f, ss(.0f, .05f, e)); r.c = mix(r.c, V{.86f, .8f, .68f}, lines(p) * (.35f + .5f * ss(.35f, .6f, g))); }
    else { float st = .5f + .5f * sinf(p.y * 4.2f + 5 * fb(p * .5f)); r.c = mix(V{.3f, .23f, .2f}, V{.54f, .43f, .34f}, st * .6f + f * .5f) * (.7f + .6f * g); if (n.y > .55f) r.c = mix(r.c, V{.58f, .46f, .33f}, .5f); } break;
  case 1: if (m == EM1) { r.em = V{1, .93f, .78f} * 2.6f; break; }
    if (m == FLOOR) { if (fabsf(p.x) < 5.35f && p.z < 10.4f) { r.c = V{.17f, .24f, .36f} * (.86f + .28f * f) * (.93f + .14f * g); r.c = mix(r.c, V{.8f, .8f, .78f}, lines(p) * .8f); if (fabsf(p.x) > 4.85f || p.z > 9.9f) r.c = V{.45f, .08f, .08f} * (.8f + .4f * f); r.refl = .05f; } else { r.c = V{.16f, .15f, .16f} * (.7f + .6f * f); r.refl = .08f; } }
    else if (m == WALL) { float y = p.y / .3f, x = (fabsf(n.x) > .5f ? p.z : p.x) / .7f + .5f * fmodf(floorf(y), 2.f); float mo = max(ss(.08f, .0f, fr(y)), ss(.05f, .0f, fr(x))); r.c = V{.27f, .2f, .19f} * (.7f + .5f * hsh((int)floorf(x + 50), (int)floorf(y), 3)) * (.75f + .5f * g); r.c = mix(r.c, V{.12f, .1f, .1f}, mo); if (p.y < 1.3f) r.c = V{.12f, .13f, .17f} * (.8f + .4f * f); if (p.y > 1.3f && p.y < 1.4f) r.c = {.5f, .1f, .09f}; }
    else if (m == A) { r.c = V{.6f, .08f, .08f}; r.spec = .5f; } else if (m == B) { r.c = V{.75f, .74f, .7f}; r.spec = .4f; } else if (m == D) { r.c = V{.3f, .12f, .07f} * (.75f + .5f * f); if (fabsf(p.y - 3.05f) < .07f || fabsf(p.y - 2.3f) < .05f) r.c = {.08f, .07f, .07f}; r.spec = .45f; } else { r.c = {.2f, .21f, .24f}; r.spec = .7f; } break;
  case 2: if (m == EM1) { r.em = V{1, .68f, .12f} * 1.9f; break; } if (m == EM2) { float w = fb({atan2f(p.x - 5 * roundf(p.x / 5), p.z - 13.2f) * 3, p.y * 5, 2}, 4); r.em = V{.35f, .6f, 1.2f} * (.5f + 2.6f * powf(cl(w * 1.3f - .2f), 3)); break; } if (m == LIQ) { r.em = V{.8f, 1, 1.6f} * 2.2f; break; }
    if (m == FLOOR) { float x = fr(p.x / 1.25f), z = fr(p.z / 1.25f), e = min(min(x, 1 - x), min(z, 1 - z)); r.c = V{.2f, .22f, .27f} * (.85f + .25f * hsh((int)floorf(p.x / 1.25f + 20), (int)floorf(p.z / 1.25f), 2)) * (.88f + .24f * g); r.c = r.c * mix(.35f, 1.f, ss(.01f, .03f, e)); if (hypotf(min(x, 1 - x) - .1f, min(z, 1 - z) - .1f) < .03f) r.c = {.5f, .52f, .56f}; r.c = mix(r.c, V{.85f, .62f, .12f}, lines(p, .06f) * .85f); if (fabsf(p.x) > 5.05f && fabsf(p.x) < 5.5f) r.c = fr((p.z + p.x) * 1.1f) < .5f ? V{.7f, .5f, .08f} : V{.07f, .07f, .08f}; r.refl = .2f; r.spec = .7f; }
    else if (m == WALL) { r.c = V{.13f, .15f, .21f} * (.75f + .5f * f); r.spec = .4f; } else if (m == A) { r.c = V{.42f, .24f, .12f} * (.8f + .3f * g); r.spec = 1; r.refl = .12f; } else { r.c = V{.2f, .22f, .28f} * (.85f + .3f * f); r.spec = .7f; r.refl = .05f; } break;
  case 3: if (m == LIQ || m == EM1) { V q = m == LIQ ? V{p.x * .75f, 0, p.z * .75f} : V{p.x * 2.4f, p.y * .5f, 3}; float a = fb(q + V{fb(q * 1.7f, 3), 0, fb(q * 1.7f + V{5, 5, 5}, 3)} * 1.6f, 4), e = voro(q.x * 1.3f + a, q.z * 1.3f + (m == EM1 ? q.y : 0) + a, id), h = cl(1.5f * a - .28f + .45f * (1 - ss(.0f, .16f, e))); r.c = {.02f, .01f, .01f}; r.em = mix(V{.28f, .03f, .01f}, mix(V{1.25f, .27f, .03f}, V{1.8f, 1.05f, .28f}, ss(.55f, 1.f, h)), ss(.2f, .62f, h)); break; }
    if (m == FLOOR) { float e = voro(p.x * .95f + .25f * f, p.z * .95f, id); r.c = mix(V{.13f, .095f, .09f}, V{.24f, .175f, .16f}, f) * (.75f + .5f * id) * (.75f + .5f * g) * mix(.35f, 1.f, ss(0, .06f, e)); r.c = mix(r.c, V{.62f, .5f, .42f}, lines(p) * (.35f + .45f * ss(.35f, .6f, g))); if (n.y > .7f) r.em = V{1, .22f, .03f} * (1 - ss(0, .035f, e)) * ss(.52f, .68f, f) * .9f; }
    else r.c = mix(V{.13f, .1f, .11f}, V{.24f, .17f, .16f}, f) * (.6f + .8f * g); r.spec = .3f; break;
  case 4: if (m == EM1) { float t = cl((p.y - 1.4f) / 4.2f); V c = mix(V{.85f, .92f, .95f}, V{.42f, .66f, .92f}, t); float k = ss(.5f, .7f, fb({p.x * .8f, p.y * 1.6f, 3}, 4)); c = mix(c, V{1, 1, 1}, k * .7f); if (p.y < 2.1f + .5f * fb({p.x * 1.6f, 2, 1})) c = V{.3f, .46f, .3f} * (.7f + .7f * fb(p * 3)); r.em = c * 1.15f; r.c = {0, 0, 0}; break; }
    if (m == FLOOR) { float k = floorf(p.x / .34f), z = p.z / 2.3f + hsh((int)k + 90, 1, 1) * 3; float e = min(min(fr(p.x / .34f), 1 - fr(p.x / .34f)) * .34f, min(fr(z), 1 - fr(z)) * 2.3f); float gr = fb({p.x * 16, 1, p.z * 1.3f + hsh((int)k + 90, (int)floorf(z), 4) * 30}, 4); r.c = mix(V{.42f, .25f, .13f}, V{.62f, .4f, .22f}, hsh((int)k + 90, (int)floorf(z), 2) * .55f + gr * .5f) * mix(.5f, 1.f, ss(.004f, .02f, e)); r.c = mix(r.c, V{.92f, .9f, .85f}, lines(p) * .85f); r.refl = .16f; r.spec = .5f; }
    else if (m == A) r.c = V{.74f, .7f, .62f} * (.88f + .22f * f); else if (m == B) { r.c = V{.33f, .18f, .1f} * (.7f + .6f * fb({p.x * 1.2f, p.y * 14, p.z}, 3)); r.spec = .35f; if (p.y < 1.1f && fr(p.x / 1.1f) < .05f) r.c = r.c * .5f; } else if (m == C) r.c = V{.42f, .25f, .14f}; else { r.c = V{.66f, .58f, .46f} * (.9f + .18f * f); if (p.y < 1.2f) r.c = V{.33f, .18f, .1f}; } break;
  case 5: if (m == WALL) { r.c = mix(V{.36f, .31f, .3f}, V{.55f, .5f, .46f}, f) * (.7f + .6f * g); break; }
    if (m == FLOOR) { float x = fr(p.x / 1.5f), z = fr(p.z / 1.5f), e = min(min(x, 1 - x), min(z, 1 - z)); float ve = fabsf(fb(p * 1.3f + V{fb(p * 2.5f), 0, 0}, 4) - .5f); r.c = mix(V{.7f, .73f, .79f}, V{.82f, .83f, .85f}, hsh((int)floorf(p.x / 1.5f + 30), (int)floorf(p.z / 1.5f), 1)) * (.9f + .15f * g) * mix(.82f, 1.f, ss(0, .05f, ve)) * mix(.5f, 1.f, ss(.006f, .022f, e)); r.c = mix(r.c, V{.2f, .36f, .62f}, lines(p, .06f) * .8f); r.refl = .13f; }
    else r.c = V{.76f, .74f, .72f} * (.8f + .3f * f) * (.92f + .16f * g); break;
  case 6: if (m == EM1) { float t = cl((p.z - 9) / 11); r.em = mix(V{.95f, .3f, .95f}, V{.25f, .5f, 1.2f}, t) * 1.15f; break; } if (m == EM2) { r.em = mix(V{.9f, .45f, .9f}, V{1.2f, 1, 1.25f}, cl(n.y * .5f + .5f)) * (.75f + .5f * fb(p * 1.6f)); break; }
    if (m == FLOOR) { float x = fr(p.x / 1.35f + .5f), z = fr(p.z / 1.35f), e = min(min(x, 1 - x), min(z, 1 - z)); r.c = V{.085f, .06f, .15f} * (1.6f + .9f * hsh((int)floorf(p.x / 1.35f + 40.5f), (int)floorf(p.z / 1.35f), 1)); r.em = V{.35f, .14f, .6f} * (1 - ss(.006f, .02f, e)) * .3f + V{.95f, .5f, 1.1f} * lines(p, .04f) * .6f; r.refl = .42f; r.spec = .9f; }
    else if (m == B) { r.c = V{.32f, .15f, .48f}; r.em = V{.22f, .07f, .36f} * (.4f + .6f * cl(n.y + .4f)); r.spec = 1; r.refl = .2f; } else { r.c = V{.12f, .09f, .2f} * (.8f + .4f * f); r.spec = .6f; r.refl = .1f; } break;
  case 7: if (m == LIQ) { r.c = V{.02f, .13f, .18f}; r.refl = .5f; r.spec = 1; break; } if (m == EM1) { float w = fb({p.x * 6, p.y * .7f, 1}, 4); r.c = mix(V{.2f, .45f, .6f}, V{.85f, .95f, 1}, ss(.35f, .7f, w)); r.em = r.c * .42f; r.spec = .5f; break; }
    if (m == FLOOR) { float x = fr(p.x / 1.4f + .5f), z = fr(p.z / 1.4f), e = min(min(x, 1 - x), min(z, 1 - z)); int ck = ((int)floorf(p.x / 1.4f + 40.5f) + (int)floorf(p.z / 1.4f)) & 1; r.c = (ck ? V{.42f, .56f, .6f} : V{.52f, .66f, .68f}) * (.82f + .3f * f) * mix(.55f, 1.f, ss(.006f, .022f, e)); r.c = mix(r.c, V{.9f, .97f, .97f}, lines(p) * .8f); r.refl = .24f; r.spec = .7f; }
    else { r.c = (m == WALL ? V{.2f, .36f, .44f} : V{.55f, .66f, .68f}) * (.75f + .45f * f); if (m == WALL) { float y = p.y / .8f, x = (fabsf(n.x) > .5f ? p.z : p.x) / 1.6f + .5f * fmodf(floorf(y), 2.f); if (fr(y) < .04f || fr(x) < .02f) r.c = r.c * .5f; } } break;
  }
  return r;
}
struct L { V p, c; float r; bool sh; };
static std::vector<L> lights; static V amb, ambUp, fogc; static float fogd;
static void setup() {
  switch (S) {
  case 0: lights = {{{.6f, 5.2f, 13.5f}, V{1, .86f, .68f} * 30, 0, true}, {{-3.4f, 5.4f, 2}, V{1, .8f, .62f} * 52, 0, true}, {{-4.7f, 1.2f, 10.6f}, V{1, .5f, .12f} * 2.4f, 0, false}, {{4.7f, 1.2f, 10.6f}, V{1, .5f, .12f} * 2.4f, 0, false}}; amb = V{.2f, .19f, .26f}; ambUp = V{.36f, .32f, .3f}; fogc = V{.5f, .38f, .27f}; fogd = .008f; break;
  case 1: lights = {{{1.5f, 5, 8.6f}, V{1, .88f, .68f} * 24, 0, true}, {{-1.5f, 5, 8.6f}, V{1, .88f, .68f} * 24, 0, true}, {{0, 4.5f, 1}, V{.7f, .75f, 1} * 9, 0, true}, {{0, 5.6f, 13.8f}, V{1, .45f, .25f} * 9, 0, false}}; amb = V{.09f, .1f, .15f}; ambUp = V{.13f, .13f, .17f}; fogc = V{.1f, .07f, .08f}; fogd = .014f; break;
  case 2: lights = {{{-2.5f, 6.6f, 6}, V{.7f, .82f, 1} * 22, 0, true}, {{2.5f, 6.6f, 9}, V{.7f, .82f, 1} * 18, 0, true}, {{0, 3, 10.8f}, V{.4f, .6f, 1} * 9, 0, false}, {{-6.6f, 2.4f, 8}, V{1, .66f, .14f} * 5, 0, false}, {{6.6f, 2.4f, 8}, V{1, .66f, .14f} * 5, 0, false}}; amb = V{.1f, .12f, .19f}; ambUp = V{.16f, .18f, .26f}; fogc = V{.16f, .22f, .4f}; fogd = .012f; break;
  case 3: lights = {{{0, 6.2f, 4}, V{1, .78f, .72f} * 62, 0, true}, {{-6, .4f, 8}, V{1, .3f, .05f} * 13, 0, false}, {{6, .4f, 8}, V{1, .3f, .05f} * 13, 0, false}, {{0, .6f, 13}, V{1, .32f, .05f} * 13, 0, false}, {{-3.6f, 4, 14.6f}, V{1, .3f, .06f} * 6, 0, false}, {{3.1f, 4, 14.6f}, V{1, .3f, .06f} * 6, 0, false}}; amb = V{.17f, .11f, .13f}; ambUp = V{.2f, .16f, .19f}; fogc = V{.3f, .06f, .02f}; fogd = .02f; break;
  case 4: lights = {{{-1, 6.1f, 5.5f}, V{1, .92f, .78f} * 24, 0, true}, {{0, 4.6f, 13.6f}, V{.8f, .92f, 1} * 24, 0, true}, {{-3.5f, 4, 14}, V{.8f, .92f, 1} * 9, 0, false}, {{3.5f, 4, 14}, V{.8f, .92f, 1} * 9, 0, false}}; amb = V{.24f, .22f, .21f}; ambUp = V{.24f, .23f, .23f}; fogc = V{.8f, .82f, .82f}; fogd = .008f; break;
  case 5: lights = {{V{.55f, .62f, .5f} * 400, V{1, .9f, .76f} * 2.3f, 1, true}, {{0, 8, 0}, V{.8f, .88f, 1} * 14, 0, false}}; amb = V{.3f, .33f, .42f}; ambUp = V{.3f, .36f, .48f}; fogc = V{.8f, .66f, .55f}; fogd = .002f; break;
  case 6: lights = {{{0, 6.5f, 5}, V{.75f, .55f, 1} * 20, 0, true}, {{0, 3, 18}, V{1, .6f, 1} * 26, 0, false}, {{-5.5f, 3, 8}, V{.9f, .3f, 1} * 8, 0, false}, {{5.5f, 3, 8}, V{.4f, .5f, 1.2f} * 8, 0, false}}; amb = V{.1f, .07f, .17f}; ambUp = V{.13f, .1f, .22f}; fogc = V{.26f, .11f, .36f}; fogd = .012f; break;
  default: lights = {{{1.5f, 7.6f, 8}, V{.72f, .93f, 1} * 34, 0, true}, {{0, 5, 13.5f}, V{.5f, .85f, 1} * 22, 0, false}, {{-3, 5, 1}, V{.6f, .85f, 1} * 11, 0, true}}; amb = V{.08f, .16f, .26f}; ambUp = V{.12f, .22f, .32f}; fogc = V{.12f, .36f, .55f}; fogd = .015f; }
}
static float shadow(V p, V l, float dist) { float r = 1, t = .05f; for (int i = 0; i < 44 && t < dist; i++) { float d = map(p + l * t).d; if (d < .002f) return 0; r = min(r, 9 * d / t); t += cl(d, .03f, .8f); } return cl(r); }
static V trace(V o, V d, int depth, float *zout = 0) {
  float t = .02f; Hit h = {0, 0}; bool ok = false; V glow = {0, 0, 0};
  for (int i = 0; i < 190 && t < 42; i++) { V p = o + d * t; h = map(p); if (h.d < .0012f * t) { ok = true; break; }
    if (S == 2 && h.m == LIQ) glow = glow + V{.35f, .55f, 1} * (.012f / (.02f + h.d * h.d * 6)) * min(h.d, .3f); if (S == 6 && h.m == EM1) glow = glow + V{.6f, .25f, .8f} * (.006f / (.03f + h.d * h.d * 5)) * min(h.d, .4f); if ((S == 2) && h.m == EM1) glow = glow + V{.9f, .55f, .1f} * (.005f / (.03f + h.d * h.d * 5)) * min(h.d, .4f);
    t += h.d * .9f; }
  V c; V p = o + d * t; if (zout) *zout = ok ? t : 99;
  if (!ok) c = S == 0 || S == 5 || S == 6 ? sky(d) : fogc;
  else {
    V n = nrm(p, .002f + .0006f * t); if (h.m == LIQ && (S == 7)) { float e = .06f; auto w = [&](float x, float z) { return fb({x * 2.4f, 1, z * 1.5f}, 3) * .075f; }; n = norm({w(p.x - e, p.z) - w(p.x + e, p.z), 2 * e, w(p.x, p.z - e) - w(p.x, p.z + e)}); }
    Mat m = mat(p, n, h.m); { V &k = m.c; float g = S == 4 || S == 7 ? 1.9f : 1.75f; k = V{powf(k.x, g), powf(k.y, g), powf(k.z, g)} * 1.15f; } float ao = 1; if (h.m != LIQ || S == 7) { float k = 1; ao = 0; for (int i = 1; i <= 5; i++) { float a = .09f * i * i * .55f; ao += (a - map(p + n * a).d) * k; k *= .62f; } ao = cl(1 - 1.25f * ao, .12f); }
    c = m.c * mix(amb, ambUp, n.y * .5f + .5f) * ao + m.em;
    for (auto &l : lights) { V v = l.p - p; float D = len(v); v = v * (1 / D); float nl = dot(n, v); if (nl <= 0) continue; float a = l.r ? 1 : 1 / (1.5f + D * D); float s = l.sh ? shadow(p + n * .02f, v, l.r ? 14 : D) : mix(.5f, 1.f, ao); if (s <= 0) continue; V hv = norm(v - d); float sp = powf(max(0.f, dot(n, hv)), 38) * m.spec; c = c + (m.c * nl + V{sp, sp, sp} * .7f) * l.c * (a * s * mix(.7f, 1.f, ao)); }
    if (S == 4 && h.m == FLOOR) for (int i = -1; i <= 1; i++) { float x = p.x - i * 3.5f + (12.5f - p.z) * .22f, z = p.z - 9.4f; float w = ss(1.05f, .9f, fabsf(x)) * ss(3.2f, 3.0f, fabsf(z)) * (fabsf(x) > .06f) * (fabsf(fr(z / 1.3f + .5f) - .5f) > .035f); c = c + m.c * V{1, .94f, .8f} * w * .42f * ao; }
    if (S == 7) { float k = powf(1 - fabsf(2 * fb({p.x * 1.7f + p.y * .6f, p.y * 1.3f, p.z * 1.7f}, 2) - 1), 9); c = c + m.c * V{.5f, .9f, 1} * k * (h.m == WALL || h.m == A ? .9f : .35f) * ao; }
    if (m.refl > .01f && depth < 1) { V rd = d - n * (2 * dot(d, n)); if (h.m == FLOOR) rd = norm(rd + V{ns(p * 31) - .5f, 0, ns(p * 27) - .5f} * (S == 6 ? .0f : .012f)); float F = m.refl + (1 - m.refl) * powf(1 - cl(-dot(d, n)), 5) * .55f; c = c * (1 - F * .6f) + trace(p + n * .02f, rd, depth + 1) * F; }
    c = mix(fogc, c, expf(-fogd * max(0.f, t - 5) * (S == 5 ? 1 : 1.f)));
  }
  if (depth == 0 && (S == 0 || S == 7 || S == 1 || S == 4)) { // rayons de lumiere
    float a = 0; for (int i = 0; i < 26; i++) { float s = (i + .5f + .8f * (hsh((int)(d.x * 4000), (int)(d.y * 4000), i) - .5f)) / 26 * min(t, 16.f); V q = o + d * s; if (S == 0) { float r = hypotf(q.x - 1.2f + (7 - q.y) * .12f, q.z - 10.5f); a += ss(1.9f, .5f, r) * ss(-.5f, 6, q.y) * .02f; } else if (S == 7) { float x = q.x - (7 - q.y) * .28f; a += ss(.5f, .75f, ns({x * 1.2f, 3, q.z * .5f})) * ss(0, 7, q.y) * .013f; } else if (S == 1) for (float x : {-4.2f, -1.5f, 1.5f, 4.2f}) { float r = hypotf(q.x - x, q.z - 9.2f), R = .3f + (5.2f - q.y) * .33f; if (q.y < 5.2f) a += ss(R, R * .4f, r) * .009f; } else { float x = fabsf(fr((q.x + (12.5f - q.z) * .22f) / 3.5f + .5f) - .5f) * 3.5f; a += ss(1.1f, .8f, x) * (fabsf(q.x) < 5) * ss(0, 3, 6 - q.y) * ss(5, 13, q.z) * .012f; } }
    static const V tint[8] = {{1, .85f, .6f}, {1, .88f, .7f}, {}, {}, {1, .95f, .82f}, {}, {}, {.6f, .95f, 1}}; c = c + tint[S] * a; }
  return c + glow;
}
int main(int, char **v) {
  S = atoi(v[1]); setup(); const int N = 233, Q = 4; std::vector<uint8_t> out(N * N * 3); std::vector<std::thread> th; unsigned nt = max(1u, std::thread::hardware_concurrency());
  for (unsigned k = 0; k < nt; k++) th.emplace_back([&, k] { for (int y = k; y < N; y += nt) for (int x = 0; x < N; x++) { V c = {0, 0, 0}; for (int j = 0; j < Q * Q; j++) { float fx = (x + (j % Q + .5f) / Q - 116.5f) / 193, fy = (100 - y - (j / Q + .5f) / Q) / 193; V r = trace({0, CAM, 0}, norm({fx, fy, 1}), 0); c = c + V{min(r.x, 4.f), min(r.y, 4.f), min(r.z, 4.f)}; } c = c * (1.f / (Q * Q)); static const float E[8] = {1.7f, 1.85f, 1.55f, 1.45f, 1.2f, .88f, 1.35f, .95f}; c = c * E[S]; { float g = dot(c, {.3f, .59f, .11f}); c = V{max(0.f, mix(g, c.x, 1.18f)), max(0.f, mix(g, c.y, 1.18f)), max(0.f, mix(g, c.z, 1.18f))}; }
      auto tm = [](float a) { a = (a * (2.51f * a + .03f)) / (a * (2.43f * a + .59f) + .14f); return powf(cl(a), 1 / 2.2f); }; float vg = 1 - .22f * powf(hypotf(x - 116.f, y - 125.f) / 165, 2.2f); uint8_t *o = &out[(y * N + x) * 3]; o[0] = 255 * cl(tm(c.x) * vg); o[1] = 255 * cl(tm(c.y) * vg); o[2] = 255 * cl(tm(c.z) * vg); } });
  for (auto &t : th) t.join(); FILE *f = fopen(v[2], "wb"); fwrite(out.data(), 1, out.size(), f); fclose(f);
}
