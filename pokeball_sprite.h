#pragma once
// Poke Ball originale 42x42, contour fin et teinte, eclairee en haut a gauche. Ouverte, la coque rouge
// se souleve et laisse voir la lumiere.
static const char *const POKEBALL_MAP[42] = {
  "..................oooooo..................",
  "..............oooorrrrrroooo..............",
  "............ooqqqqqrrrrrrrrroo............",
  "..........ooqqqqqqqqrrrrrrrrrroo..........",
  ".........oqqqqqqqqqqqrrrrrrrrrrro.........",
  ".......ooqqqqqqqqqqqqrrrrrrrrrrrdoo.......",
  "......ooqqhqqqqqqqqqqrrrrrrrrrrrrdoo......",
  ".....ooqhhhhhhqqqqqqqrrrrrrrrrrrrddoo.....",
  ".....oqqhhHHHHhqqqqqqrrrrrrrrrrrrdddo.....",
  "....oqqqhhHHHHHhqqqqrrrrrrrrrrrrrddddo....",
  "...oqqqqqhHHHHHHhqqqrrrrrrrrrrrrrdddddo...",
  "...oqqqqqqhHHHHHhhqrrrrrrrrrrrrrrdddddo...",
  "..oqqqqqqqqhHHHHhhrrrrrrrrrrrrrrrdddddDo..",
  "..oqqqqqqqqqhhhhhhrrrrrrrrrrrrrrddddddDo..",
  ".orqqqqqqqqqqqqhrrrrkkrrrrrrrrrrddddddDDo.",
  ".orrqqqqqqqqqqqrrkkkkkkkkrrrrrrdddddddDDo.",
  ".orrqqqqqqqqqrrrkkwwwwsskkrrrrrdddddddDDo.",
  ".orrrrqqqqqrrrrkkwwwuussskkrrrdddddddDDDo.",
  "orrrrrrrrrrrrrrkwwuuHHuusskrrrdddddddDDDDo",
  "oddddddddddddddkwwuHHHHusskdddDDDDDDDDDDDo",
  "kkkkkkkkkkkkkkkkwuHHHHHsuSkkkkkkkkkkkkkkkk",
  "kkkkkkkkkkkkkkkkwuHHHHssuSkkkkkkkkkkkkkkkk",
  "uSSSSSSSSSSSSSSkssuHHssuSSkSSSSSSSSSSSSSSu",
  "uwwwwwwwwwwwwwwkssuussuuSSkwwwwwssssssSSSu",
  ".uwwwwwwwwwwwwwkksssuuSSSkkwwwwssssssSSSu.",
  ".uwwwwwwwwwwwwwwkkssSSSSkkwwwwssssssSSSSu.",
  ".uwwwwwwwwwwwwwwwkkkkkkkkwwwwsssssssSSSgu.",
  ".uwwwwwwwwwwwwwwwwwwkkwwwwwwsssssssSSSSgu.",
  "..uwwwwwwwwwwwwwwwwwwwwwwwwsssssssSSSSgu..",
  "..uwwwwwwwwwwwwwwwwwwwwwwwsssssssSSSSggu..",
  "...uwwwwwwwwwwwwwwwwwwwwssssssssSSSSggu...",
  "...uwwwwwwwwwwwwwwwwwwwssssssssSSSSSggu...",
  "....uwwwwwwwwwwwwwwwwsssssssssSSSSSggu....",
  ".....uwwwwwwwwwwwwsssssssssssSSSSSggu.....",
  ".....uuswwwwwwwssssssssssssSSSSSggguu.....",
  "......uusssssssssssssssssSSSSSSggguu......",
  ".......uussssssssssssssSSSSSSSggguu.......",
  ".........usssssssssssSSSSSSSggggu.........",
  "..........uusssssSSSSSSSSSgggguu..........",
  "............uuSSSSSSSSSSgggguu............",
  "..............uuuuSSgggguuuu..............",
  "..................uuuuuu..................",
};
static uint16_t pokeballColor(char k) {
  switch (k) {
    case 'k': return C565(0x4a,0x42,0x5c);
    case 'o': return C565(0x70,0x14,0x2c);
    case 'u': return C565(0x70,0x76,0x96);
    case 'r': return C565(0xe4,0x34,0x34);
    case 'q': return C565(0xff,0x68,0x5c);
    case 'h': return C565(0xff,0xb0,0xa4);
    case 'd': return C565(0xb6,0x1e,0x30);
    case 'D': return C565(0x82,0x14,0x2c);
    case 'w': return C565(0xfa,0xfa,0xfc);
    case 's': return C565(0xd6,0xdc,0xea);
    case 'S': return C565(0xa8,0xb2,0xcc);
    case 'g': return C565(0x7a,0x82,0xa2);
    case 'b': return C565(0x2c,0x2a,0x3a);
    case 'H': return C565(0xff,0xff,0xff);
  }
  return UI_WHITE;
}
void drawPokeball(int cx, int cy, int s, int open) {   // open : ecart en pixels de sprite
  const int x0 = cx - 21 * s, y0 = cy - 21 * s;
  if (open > 0) {
    for (int i = 0; i < open * s; i++) {                 // faisceau entre les deux coques
      const int w = 17 * s - i * 3 * s / (open * s);
      gfx->drawFastHLine(cx - w, y0 + 21 * s - i, w * 2, lerp565(C565(0xff,0xfa,0xe0), C565(0xff,0xd8,0x60), i, open * s));
    }
    for (int d = -7; d <= 7; d++) {                      // interieur eclaire de la coque basse
      const int w = (int)(18 * s * sqrtf(1.0f - d * d / 50.0f));
      gfx->fillRect(cx - w, y0 + 21 * s + d * s / 2, w * 2, max(1, s / 2 + 1), d < -1 ? C565(0xff,0xe8,0x90) : C565(0xff,0xf8,0xd8));
    }
  }
  for (int y = 0; y < 42; y++) {
    const char *row = POKEBALL_MAP[y];
    const int py = y0 + (y - (y < 21 ? open : 0)) * s;
    for (int x = 0; x < 42;) {
      char k = row[x]; int n = 1;
      while (x + n < 42 && row[x + n] == k) n++;
      const bool button = open > 0 && y >= 21 && y < 28 && x >= 14 && x < 28;   // le bouton suit la coque haute
      if (button) k = y == 21 ? 'k' : 'w';
      if (k != '.') gfx->fillRect(x0 + x * s, py, n * s, s, pokeballColor(k));
      x += n;
    }
  }
  if (open > 0) for (int y = 21; y < 28; y++) for (int x = 14; x < 28; x++)
    if ((2 * x - 41) * (2 * x - 41) + (2 * y - 41) * (2 * y - 41) < 174) gfx->fillRect(x0 + x * s, y0 + (y - open) * s, s, s, pokeballColor(POKEBALL_MAP[y][x]));
}

// Les quatre Balls (Poke, Super, Hyper, Master), calculees a la taille voulue :
// toujours rondes, de 14 a 84 pixels, sans image etiree.
void drawCaptureBall(int cx, int cy, uint8_t ball, int size) {
  struct Tone { uint16_t base, light, shade, deep, edge; };
  static const Tone TOP[4] = {
    { C565(0xe4,0x34,0x34), C565(0xff,0x78,0x6c), C565(0xb6,0x1e,0x30), C565(0x86,0x14,0x2c), C565(0x60,0x10,0x24) },
    { C565(0x34,0x78,0xe0), C565(0x7c,0xb4,0xff), C565(0x20,0x54,0xb0), C565(0x18,0x3c,0x84), C565(0x10,0x28,0x60) },
    { C565(0x3c,0x40,0x50), C565(0x78,0x80,0x98), C565(0x28,0x2a,0x38), C565(0x1a,0x1c,0x28), C565(0x10,0x12,0x1c) },
    { C565(0x84,0x48,0xc0), C565(0xba,0x88,0xec), C565(0x60,0x2c,0x98), C565(0x44,0x1c,0x74), C565(0x30,0x10,0x58) } };
  static const Tone MARK[4] = {
    TOP[0],
    { C565(0xe8,0x3c,0x3c), C565(0xff,0x80,0x78), C565(0xb4,0x20,0x34), C565(0x8c,0x18,0x2c), 0 },
    { C565(0xfc,0xcc,0x2c), C565(0xff,0xee,0x90), C565(0xd8,0x98,0x18), C565(0xa8,0x70,0x10), 0 },
    { C565(0xf0,0x60,0xb0), C565(0xff,0xa4,0xd4), C565(0xc0,0x38,0x88), C565(0x90,0x24,0x68), 0 } };
  if (ball > 3) ball = 0;
  const int s = size >= 60 ? 2 : 1, d = size / s;        // tres grande : points doubles
  const float R = d * 0.5f, c = (d - 1) * 0.5f, rim = d < 20 ? 1.0f : d / 22.0f + 0.15f, band = max(0.6f, d * 0.045f);
  const float knob = max(1.9f, d * 0.165f);
  const int x0 = cx - d * s / 2, y0 = cy - d * s / 2;
  for (int y = 0; y < d; y++) for (int x = 0; x < d; x++) {
    const float dx = x - c, dy = y - c, q = dx * dx + dy * dy;
    if (q > R * R) continue;
    const float r = sqrtf(q), u = dx / R, v = dy / R, a = fabsf(u);
    const float light = -u * 0.5f - v * 0.62f + sqrtf(1.0f - min(1.0f, u * u + v * v)) * 0.62f;
    uint16_t color;
    if (r < knob + max(1.0f, d * 0.035f)) {               // bouton
      color = r > knob ? C565(0x34,0x30,0x44) : dx + dy < -knob * 0.3f ? UI_WHITE : dx + dy < knob * 0.7f ? C565(0xe0,0xe4,0xf0) : C565(0xa8,0xb2,0xcc);
      if (d >= 26 && r < knob * 0.55f) color = r > knob * 0.38f ? C565(0x70,0x78,0x98) : UI_WHITE;
    } else if (fabsf(dy) < band) color = C565(0x34,0x30,0x44);
    else if (dy < 0) {
      bool mark = false;
      if (ball == 1) { const float p = a - 0.60f - (v + 0.5f) * 0.35f, w = v + 0.50f; mark = p * p / 0.024f + w * w / 0.075f < 1.0f; }
      else if (ball == 2) mark = a < 0.64f && !(a < 0.27f && v > -0.60f);
      else if (ball == 3) { const float p = a - 0.60f, w = v + 0.46f; mark = p * p / 0.040f + w * w / 0.050f < 1.0f; }
      const Tone &t = mark ? MARK[ball] : TOP[ball];
      color = r > R - rim ? TOP[ball].edge : light > 0.90f ? t.light : light > 0.40f ? t.base : light > 0.06f ? t.shade : t.deep;
      if (ball == 3 && d >= 26 && a < 0.25f && v > -0.74f && v < -0.38f) {   // le M
        const float slope = -0.72f + (0.19f - a) * 1.25f;
        if (fabsf(a - 0.19f) < 0.052f || (a < 0.19f && fabsf(v - slope) < 0.062f)) color = UI_WHITE;
      }
    } else color = r > R - rim ? C565(0x64,0x6c,0x8c) : light > 0.16f ? C565(0xfa,0xfa,0xfc) : light > -0.16f ? C565(0xd8,0xde,0xec) : C565(0xa8,0xb2,0xcc);
    if (s == 1) gfx->drawPixel(x0 + x, y0 + y, color); else gfx->fillRect(x0 + x * s, y0 + y * s, s, s, color);
  }
}
