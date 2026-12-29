#pragma once
// Vie des decors d'accueil de region (14-27) : phare, vapeur, braseros, neige,
// cascade, lucioles, fenetres... Tout est dessine en pixels doubles, comme les
// images et les Pokemon. backEffects passe derriere le decor, frontEffects devant.
static inline uint32_t fxHash(uint32_t n) { n = (n ^ 61) ^ (n >> 16); n *= 9; n ^= n >> 4; n *= 0x27d4eb2d; return n ^ (n >> 15); }
static void fxDot(int x, int y, int w, int h, uint16_t c) { if (y < HOME_H - 1) gfx->fillRect(x & ~1, y & ~1, w, h, c); }
// Melange un bloc 2x2 deja dessine avec une couleur, force 0-16.
static inline void fxMix(int x, int y, uint16_t c, int force) {
  x &= ~1; y &= ~1;
  if (force <= 0 || x < 0 || x > LCD_WIDTH - 2 || y < 0 || y > HOME_H - 2) return;
  uint16_t *p = gfx->getFramebuffer() + y * LCD_WIDTH + x;
  const uint16_t v = lerp565(p[0], c, min(force, 16), 16);
  p[0] = p[1] = p[LCD_WIDTH] = p[LCD_WIDTH + 1] = v;
}
static void fxGlow(int cx, int cy, int radius, uint16_t c, int force) {
  for (int y = -radius; y <= radius; y += 2) for (int x = -radius; x <= radius; x += 2) {
    const int d = (x * x + y * y) * 4 / (radius * radius);            // trois anneaux francs
    if (d < 4) fxMix(cx + x, cy + y, c, force * (d < 1 ? 4 : d < 2 ? 2 : 1) / 4);
  }
}
static void fxSteam(uint32_t now, int x0, int y0, uint8_t seed, uint16_t c, int rise = 46) {
  constexpr uint32_t LIFE = 3600;
  for (uint8_t i = 0; i < 4; i++) {
    const uint32_t t = now + i * LIFE / 4 + seed * 700UL; const int k = t % LIFE * 100 / LIFE;
    const int cx = x0 + (int)(5 * sinf(k / 16.0f + i + seed)) + k / 9, cy = y0 - k * rise / 100, r = 4 + k * 9 / 100, force = k < 15 ? k * 9 / 15 : 9 * (100 - k) / 85;
    for (int y = -r; y <= r; y += 2) for (int x = -r; x <= r; x += 2) if (x * x + y * y <= r * r) fxMix(cx + x, cy + y, c, force);
  }
}
static void fxGlints(uint32_t now, int x0, int x1, int y0, int y1, uint8_t count, uint16_t c) {
  for (uint8_t i = 0; i < count; i++) {
    const uint32_t t = now + i * 431UL, k = t % 2600, h = fxHash(t / 2600 * 31 + i);
    if (k < 1100) { const int half = 2 + (int)(7 * sinf(k * 3.1416f / 1100)), x = x0 + h % (x1 - x0), y = y0 + (h >> 12) % (y1 - y0); fxDot(x - half, y, (half * 2) & ~1, 2, c); }
  }
}
static void fxFireflies(uint32_t now, int x0, int x1, int y0, int y1, uint8_t count) {
  for (uint8_t i = 0; i < count; i++) {
    const uint32_t h = fxHash(i * 77 + 5); const float t = now / 1000.0f + i * 2.3f, pulse = sinf(t * 1.7f);
    if (pulse < -.2f) continue;
    const int x = x0 + h % (x1 - x0) + (int)(22 * sinf(t * .31f)), y = y0 + (h >> 12) % (y1 - y0) + (int)(12 * sinf(t * .47f + i));
    fxGlow(x, y, 8, C565(0xd8,0xff,0x60), (int)(9 * pulse)); fxDot(x, y, 2, 2, C565(0xf4,0xff,0xa0));
  }
}
// Feuilles, petales ou neige : tombent en se balancant.
static void fxFall(uint32_t now, uint8_t count, int speed, int sway, const uint16_t *tones, uint8_t kinds, bool wide) {
  for (uint8_t i = 0; i < count; i++) {
    const uint32_t h = fxHash(i * 131 + 9), pace = speed + h % 30, way = now / pace + (h >> 8) % 700; const float t = now / 900.0f + i;
    const int y = way % 330 - 10, x = (int)(((h >> 6) % 500 + way / 3) % 500) - 16 + (int)(sway * sinf(t));
    fxDot(x, y, wide && cosf(t) > 0 ? 6 : wide ? 4 : i % 3 ? 2 : 4, i % 3 || wide ? 2 : 4, tones[i % kinds]);
  }
}
static void fxFlame(uint32_t now, int cx, int base, uint8_t seed) {
  static const uint16_t TONE[3] = { C565(0xe8,0x48,0x18), C565(0xff,0x98,0x20), C565(0xff,0xf0,0x80) };
  const uint32_t step = now / 90 + seed * 5;
  for (uint8_t layer = 0; layer < 3; layer++) for (int i = -4 + layer; i <= 4 - layer; i++) {
    const int high = (24 - layer * 7) * (25 - i * i) / 25 + (int)(fxHash(step * 13 + i + 40) % 8) - layer * 2;
    if (high > 2) fxDot(cx + i * 2, base - high, 2, high & ~1, TONE[layer]);
  }
  for (uint8_t i = 0; i < 4; i++) {                                     // etincelles
    const uint32_t t = now + i * 450UL + seed * 211UL; const int k = t % 1800;
    fxDot(cx + (int)(fxHash(t / 1800 + i) % 17) - 8 + (int)(6 * sinf(k / 260.0f)), base - 22 - k / 26, 2, 2, TONE[1 + i % 2]);
  }
}
static void fxGulls(uint32_t now, uint16_t c) {
  for (uint8_t i = 0; i < 3; i++) {
    const int x = (int)((now / 34 + i * 41) % 760) - 60, y = 128 + i * 11 + (int)(5 * sinf(now / 700.0f + i)), wing = now / 260 + i & 1 ? 2 : -2;
    fxDot(x, y, 4, 2, c); fxDot(x - 4, y - wing, 4, 2, c); fxDot(x + 4, y - wing, 4, 2, c); fxDot(x - 8, y - wing * 2, 4, 2, c); fxDot(x + 8, y - wing * 2, 4, 2, c);
  }
}
static void fxButterflies(uint32_t now, int y0) {
  static const uint16_t TONE[3] = { C565(0xff,0xe0,0x50), C565(0xff,0x90,0xc0), C565(0x90,0xd8,0xff) };
  for (uint8_t i = 0; i < 3; i++) {
    const float t = now / 1000.0f + i * 7; const int x = 233 + (int)(170 * sinf(t * .21f + i * 2)), y = y0 + (int)(20 * sinf(t * .9f)) - i * 8, w = now / 140 + i & 1 ? 4 : 2;
    fxDot(x - w, y - 2, w, 4, TONE[i]); fxDot(x + 2, y - 2, w, 4, TONE[i]); fxDot(x, y - 2, 2, 6, C565(0x30,0x28,0x38));
  }
}
static void fxShootingStar(uint32_t now) {
  const uint32_t turn = now / 7000, k = now % 7000; if (k > 620) return;
  const uint32_t h = fxHash(turn); const int x = 150 + h % 200 + k / 4, y = 84 + (h >> 9) % 40 + k / 11;
  for (int i = 0; i < 14; i++) fxMix(x - i * 4, y - i * 3 / 2, UI_WHITE, 16 - i);
}
static void fxWaterfall(uint32_t now, uint16_t light) {
  for (uint8_t i = 0; i < 34; i++) {
    const uint32_t h = fxHash(i * 17 + 3); const int y = 84 + (now / 9 + h % 400) % 142, wide = y < 142 ? 11 : 25;
    fxMix(238 + (int)((h >> 9) % (wide * 2)) - wide, y, light, 11);
    for (int k = 2; k < 12; k += 2) fxMix(238 + (int)((h >> 9) % (wide * 2)) - wide, y - k, light, 8 - k / 2);
  }
}
static void fxLights(const uint8_t (*spot)[2], uint8_t count, uint32_t now, int radius) {
  for (uint8_t i = 0; i < count; i++) fxGlow(spot[i][0] * 2, spot[i][1], radius, C565(0xff,0xb8,0x48), 7 + (int)(1.6f * sinf(now / 330.0f + i * 1.9f)));
}

// Derriere le decor : seuls les pixels de ciel resteront visibles.
static void backEffects(uint8_t own, uint8_t phase, uint32_t now) {
  const bool night = phase == 3;
  if (own == 15) {                                                      // eoliennes
    static const int16_t AT[3][3] = { {182,96,44}, {226,82,54}, {278,94,46} };
    const uint16_t c = night ? C565(0x78,0x84,0xa8) : UI_WHITE, dim = night ? C565(0x50,0x5c,0x84) : C565(0xc4,0xd4,0xe4);
    for (uint8_t i = 0; i < 3; i++) {
      const int x = AT[i][0], y = AT[i][1] + 30, len = AT[i][2] * 7 / 10;
      gfx->fillRect(x - 2, y, 4, 200 - y, dim); gfx->fillRect(x - 2, y, 2, 200 - y, c);
      for (uint8_t b = 0; b < 3; b++) { const float a = now / (900.0f + i * 160) + b * 2.0944f + i;
        for (int r = 2; r < len; r += 2) fxDot(x + (int)(cosf(a) * r), y + (int)(sinf(a) * r), r < len / 2 ? 4 : 2, 2, c); }
      gfx->fillRect(x - 4, y - 2, 6, 6, dim);
      if (night && now / 900 % 2) fxDot(x - 2, y - 4, 2, 2, C565(0xff,0x40,0x40));
    }
  }
  if (own == 16 && night) {                                             // faisceau du phare
    const float turn = cosf(now / 1500.0f); const int side = turn < 0 ? -1 : 1, reach = (int)(fabsf(turn) * 330);
    for (int d = 4; d < reach; d += 2) { const int half = 2 + d / 9, force = 11 - d * 9 / 330;
      for (int y = -half; y <= half; y += 2) fxMix(318 + side * d, 90 + y, C565(0xff,0xf2,0xb0), abs(y) > half * 2 / 3 ? force / 2 : force); }
  }
  if (own == 26 && night) {                                             // aurore polaire
    for (int x = 0; x < LCD_WIDTH; x += 4) {
      const float t = now / 2600.0f; const int y = 122 + (int)(13 * sinf(x / 46.0f + t) + 8 * sinf(x / 19.0f - t * 1.3f)), high = 44 + (int)(16 * sinf(x / 31.0f + t * .8f)), glow = 7 + (int)(3 * sinf(x / 23.0f - t * 2));
      for (int k = 0; k < high; k += 2) { const uint16_t c = lerp565(C565(0x50,0xff,0xa8), C565(0xa0,0x60,0xff), k, high); const int f = glow * (high - k) / high; fxMix(x, y - k, c, f); fxMix(x + 2, y - k, c, f); }
    }
  }
  if (night && (own == 21 || own == 25 || own == 19)) fxShootingStar(now);
  if (own == 27 || own == 21) {                                         // montgolfiere au loin
    const int x = (int)((now / 120) % 620) - 70, y = 112 + (int)(6 * sinf(now / 1700.0f));
    static const uint8_t W[8] = { 4, 7, 8, 9, 9, 8, 6, 4 };
    static const uint16_t BAND[3] = { C565(0xe8,0x40,0x40), C565(0xff,0xd8,0x40), C565(0x40,0x88,0xe8) };
    for (uint8_t r = 0; r < 8; r++) for (int k = -W[r]; k < W[r]; k++) fxDot(x + k * 2, y + r * 2, 2, 2, lerp565(BAND[(k + 12) / 3 % 3], C565(0x10,0x18,0x48), night ? 8 : 0, 16));
    fxDot(x - 4, y + 20, 8, 6, C565(0x70,0x44,0x28));
    if (night && now / 700 % 3) fxGlow(x, y + 12, 16, C565(0xff,0xb0,0x40), 9);
  }
}

static void frontEffects(uint8_t own, uint8_t phase, uint32_t now) {
  const bool night = phase == 3;
  const uint16_t mist = night ? C565(0x9c,0xa8,0xd0) : UI_WHITE, glint = night ? C565(0x90,0xb0,0xf0) : phase == 1 ? C565(0xe4,0xfa,0xff) : C565(0xff,0xd8,0xa8);
  switch (own) {
    case 14: {                                                          // sources chaudes
      static const uint8_t L[2][2] = { {31,188}, {61,188} };
      if (night) fxLights(L, 2, now, 26);
      static const int16_t V[5][2] = { {226,168}, {268,180}, {372,198}, {414,200}, {318,236} };
      for (uint8_t i = 0; i < 5; i++) fxSteam(now, V[i][0], V[i][1], i, mist);
      fxGlints(now, 246, 400, 234, 246, 4, glint); break; }
    case 15: {                                                          // village aux eoliennes
      static const uint8_t L[6][2] = { {52,208}, {61,206}, {112,205}, {132,208}, {149,212}, {193,214} };
      static const uint16_t LEAF[3] = { C565(0xf0,0x90,0x20), C565(0xd8,0x58,0x18), C565(0xf8,0xc8,0x40) };
      if (night) { fxLights(L, 6, now, 12); fxFireflies(now, 60, 400, 235, 295, 6); } else fxFall(now, 9, 22, 16, LEAF, 3, true);
      break; }
    case 16:                                                            // phare
      fxGlints(now, 60, 420, 198, 238, 9, glint);
      if (night) { fxGlow(318, 90, 26 + (int)(6 * fabsf(sinf(now / 1500.0f))), C565(0xff,0xf0,0xa0), 13); fxGlints(now + 777, 285, 350, 196, 236, 5, C565(0xff,0xe8,0x90)); }
      else fxGulls(now, UI_WHITE);
      break;
    case 17: {                                                          // bambouseraie
      static const uint8_t L[3][2] = { {108,160}, {118,162}, {127,160} };
      static const uint16_t LEAF[2] = { C565(0xb8,0xe0,0x40), C565(0x70,0xb0,0x30) };
      fxGlints(now, 205, 300, 212, 232, 5, glint);
      if (night) { fxLights(L, 3, now, 14); fxFireflies(now, 90, 380, 190, 290, 11); } else fxFall(now, 9, 26, 14, LEAF, 2, true);
      break; }
    case 18: {                                                          // cour aux braseros
      static const uint8_t L[14][2] = { {35,166}, {41,171}, {47,174}, {56,183}, {62,187}, {69,191}, {76,195}, {155,195}, {162,191}, {169,187}, {176,183}, {185,174}, {191,171}, {197,166} };
      if (night) fxLights(L, 14, now, 10);
      for (uint8_t i = 0; i < 2; i++) { const int x = i ? 390 : 74; fxGlow(x, 232, night ? 40 : 22, C565(0xff,0x90,0x30), (night ? 8 : 4) + (int)(fxHash(now / 110 + i) % 3)); fxFlame(now, x, 242, i); }
      break; }
    case 19: {                                                          // ruines : les gravures s'eveillent la nuit
      static const uint16_t SAND[2] = { C565(0xf4,0xdc,0xa0), C565(0xd8,0xb8,0x78) };
      if (!night) { fxFall(now, 8, 40, 26, SAND, 2, false); break; }
      const int pulse = 6 + (int)(4 * sinf(now / 800.0f));
      for (uint8_t i = 0; i < 6; i++) for (uint8_t s = 0; s < 2; s++) fxGlow(s ? 276 : 190, 124 + i * 17, 9, C565(0x50,0xe8,0xff), pulse + (now / 260 % 6 == i ? 5 : 0));
      fxGlow(233, 176, 34, C565(0x80,0x50,0xf0), pulse - 1); break; }
    case 20: {                                                          // chalets sous la neige
      static const uint8_t L[6][2] = { {59,172}, {66,174}, {107,166}, {113,166}, {168,172}, {175,174} };
      static const uint16_t SNOW[2] = { UI_WHITE, C565(0xd8,0xec,0xff) };
      if (night) fxLights(L, 6, now, 15);
      fxSteam(now, 224, 118, 1, mist, 40); fxSteam(now, 136, 138, 3, mist, 34);
      fxGlints(now, 60, 420, 206, 232, 4, glint); fxFall(now, 30, 16, 10, SNOW, 2, false); break; }
    case 21:                                                            // sommet : la brume glisse sur la mer de nuages
      for (uint8_t i = 0; i < 3; i++) for (int k = 0; k < 70; k += 2) { const int x = (int)((now / (60 + i * 17) + i * 210) % 640) - 90 + k * 2, y = 176 + i * 22, f = 6 * (35 - abs(k - 35)) / 35;
        if (x > 170) for (int r = 0; r < 10; r += 2) { fxMix(x, y + r, mist, f); fxMix(x + 2, y + r, mist, f); } }
      if (!night) fxGulls(now, C565(0x40,0x50,0x70)); else fxFireflies(now, 150, 420, 250, 295, 5);
      break;
    case 22: {                                                          // champ de baies
      static const uint8_t L[2][2] = { {198,172}, {208,172} };
      if (night) { fxLights(L, 2, now, 28); fxFireflies(now, 30, 340, 150, 290, 11); } else fxButterflies(now, 222);
      break; }
    case 23: {                                                          // cite blanche
      static const uint8_t L[12][2] = { {32,124}, {42,138}, {56,122}, {74,116}, {92,112}, {112,110}, {132,110}, {152,112}, {168,116}, {184,122}, {198,130}, {210,146} };
      if (night) fxLights(L, 12, now, 9); else fxGulls(now, UI_WHITE);
      fxGlints(now, 110, 350, 146, 190, 5, glint); fxGlints(now + 500, 30, 440, 200, 240, 7, glint); break; }
    case 24:                                                            // jungle
      fxWaterfall(now, mist); fxSteam(now, 214, 236, 0, mist, 30); fxSteam(now, 240, 238, 2, mist, 34); fxSteam(now, 264, 236, 5, mist, 30);
      if (night) fxFireflies(now, 60, 410, 150, 290, 12); else fxButterflies(now, 226);
      break;
    case 25: {                                                          // desert
      static const uint8_t L[3][2] = { {180,150}, {195,150}, {177,190} };
      if (night) fxLights(L, 3, now, 12);
      for (uint8_t i = 0; i < 9; i++) { const uint32_t h = fxHash(i * 53 + 2); const int x = (int)((now / (9 + h % 6) + h % 620) % 620) - 70, y = 236 + (h >> 10) % 70;
        for (int k = 0; k < 44; k += 2) fxMix(x + k, y + (int)(2 * sinf(k / 9.0f)), night ? C565(0x90,0x88,0xa0) : C565(0xff,0xf4,0xc8), 9 - abs(k - 22) * 9 / 22); }
      fxGlints(now, 34, 110, 250, 260, 2, glint); break; }
    case 26: {                                                          // banquise
      static const uint16_t SNOW[2] = { UI_WHITE, C565(0xd0,0xe8,0xff) }; static const uint8_t L[1][2] = { {30,242} };
      if (night) fxLights(L, 1, now, 16);
      fxGlints(now, 90, 430, 174, 232, 7, glint); fxFall(now, 14, 20, 12, SNOW, 2, false); break; }
    case 27: {                                                          // terrasse aux montgolfieres
      static const uint16_t PETAL[3] = { C565(0xff,0xa8,0xc8), C565(0xff,0xf0,0xa0), UI_WHITE };
      if (night) { fxGlow(394, 128, 40, C565(0xff,0xa0,0x40), 5 + (int)(3 * sinf(now / 600.0f))); fxGlow(347, 150, 24, C565(0xff,0xa0,0x40), 5 + (int)(3 * sinf(now / 600.0f + 2))); fxGlow(436, 150, 24, C565(0xff,0xa0,0x40), 5 + (int)(3 * sinf(now / 600.0f + 4))); fxFireflies(now, 40, 420, 240, 295, 7); }
      else { fxFall(now, 9, 24, 16, PETAL, 3, true); fxButterflies(now, 236); }
      break; }
  }
}
