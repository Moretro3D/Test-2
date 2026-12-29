#pragma once
// Ciel et animations de l'accueil : nuages en pixels, iles qui flottent, fumee
// du volcan et reflets du lac. Tout est lent pour laisser la vedette au Pokemon.
#include "mini_inflate.h"
static const char *const CLOUD_0[] = {
  "                       oooooooo",
  "                     o++##+++##++",
  "                   ++############++",
  "                  +##++#########+##o",
  "                 o+################+",
  "                 o+################+",
  "                 +##################",
  "                 ###################++++++++",
  "          ++++++++#################+########+",
  "         +#####################++####+++++++#+",
  "        o#+##################################+",
  "        +############+#######+#++++###########+",
  "        +############+#######+#++++###########+",
  "     ooo+##+++#####++++##++++#+++++#######+###+oo",
  "   o+##############+++o+#####++oo++##############++",
  " ++#++++###++++###+++ooo+++++oooo+++##+++++###+++##++",
  "+########++oooo+++oooooooooooooooooo+oooooo++########+",
  "o++++++++ooooooooooooooooooooooooooooooooooo++++++++++",
  "            oooooo   ooooooo     ooooooo",
  "            oooooo   ooooooo     ooooooo" };
static const char *const CLOUD_1[] = {
  "              o+++++++o",
  "             +#########+",
  "            +#########+#+",
  "            +#########+#+",
  "          oo#+#########+#oo",
  "          ++#############++",
  "         o++#############++oo",
  "      o+#+++##################+",
  "      #########################+",
  "     +#+#####++######+++#######+",
  "     +#+#####++######+++#######+",
  "   oo+#######+o+####+oo+######+#++oo",
  " ++#######+++ooo++++oooo++++++#####+++",
  "+#####+o++oooooooooooooooooooo+++++++++",
  "oooooooooooo ooooooooooo      oooooooo" };

static void drawPixelCloud(int left, int top, uint8_t kind, uint16_t white, uint16_t shade) {
  const char *const *rows = kind ? CLOUD_1 : CLOUD_0;
  const uint8_t count = kind ? sizeof(CLOUD_1) / sizeof(CLOUD_1[0]) : sizeof(CLOUD_0) / sizeof(CLOUD_0[0]);
  for (uint8_t r = 0; r < count; r++) for (int c = 0; rows[r][c];) {
    const char tone = rows[r][c]; const int from = c;
    while (rows[r][c] == tone) c++;
    if (tone != ' ') gfx->fillRect(left + from * 2, top + r * 2, (c - from) * 2, 2,
                                   tone == '#' ? white : lerp565(white, shade, tone == '+' ? 3 : 7, 18));
  }
}
// Trois nuages traversent le ciel, quatre dans l'habitat Vol.
static void drawSkyClouds(uint32_t now, uint16_t white, uint16_t shade, bool many) {
  static const struct { int16_t start, y; uint8_t speed, kind; } C[4] = { {90,150,95,1}, {470,46,60,0}, {330,92,75,1}, {260,176,120,1} };
  for (uint8_t i = 0; i < (many ? 4 : 3); i++)
    drawPixelCloud((int)((now / C[i].speed + C[i].start) % 620) - 130, C[i].y - 20, C[i].kind, white, shade);
}

// ---- decors scene_home_N.art : 466x312 en pleine definition, couleur 0 = ciel ----
static constexpr int HOME_W = 466, HOME_H = 312, HOME_ISLES = 76;
static uint8_t *homeView = nullptr;
static uint16_t homePal[256];                    // en RAM interne
// Couleur de nuit d'une image de region.
static uint16_t artTone(uint16_t c, bool night, bool lights = true) {
  if (!night) return c;
  const int r = c >> 11, g = c >> 5 & 63, b = c & 31;
  // Flammes, lanternes et lave restent allumees.
  if (lights && r > 25 && b < 13 && r * 2 - g > 6) return lerp565(c, C565(0x18,0x18,0x48), 2, 18);
  return lerp565(c, C565(0x0a,0x12,0x40), lights ? 10 : 12, 18);
}
// Decor propre a la region (14-27), ou 0 : les originaux servent a Kanto, et le
// volcan a Hoenn. Ces images n'existent que de jour : la nuit est une palette.
static uint8_t regionHome(uint8_t biome) {
  if (pet.region == 0) return biome == 3 ? 14 : 0;
  if (pet.region == 1) return 15 + biome;
  return biome == 3 ? 0 : 22 + biome - (biome > 3);
}
static bool loadHomeScene(uint8_t biome, uint8_t phase, uint8_t own) {
  static int16_t loaded = -1; static uint8_t tinted = 255; static uint32_t failedAt = 0;
  const uint8_t index = own ? own : biome + (phase == 3 ? 7 : 0);
  if (loaded == index && tinted == phase) return true;
  if (loaded != index && failedAt && millis() - failedAt < 3000UL) return false;
  const SceneArt art = sceneArt(SceneHome, index);
  if (!art || art.colors != 256) return false;
  if (loaded != index) {
    if (!homeView) homeView = (uint8_t *)ps_malloc(HOME_W * (HOME_H + HOME_ISLES));
    if (!homeView) return false;
    loaded = -1;
    if (!MiniInflate::inflate(art.data, art.size, homeView, HOME_W * (HOME_H + (!own && biome == 6 ? HOME_ISLES : 0)))) { failedAt = millis() | 1; return false; }
    failedAt = 0; loaded = index;
  }
  // Lumiere chaude au lever et au coucher ; la lave garde son eclat.
  // Chalets : fenetres allumees la nuit ; ailleurs home_effects.h s'en charge.
  const bool lights = own == 20;
  for (int i = 0; i < 256; i++) {
    const uint16_t c = art.pal[i];
    if (own && phase == 3) { homePal[i] = artTone(c, true, lights); continue; }
    int r = (c >> 11) << 3, g = (c >> 5 & 63) << 2, b = (c & 31) << 3;
    if ((phase == 0 || phase == 2) && !(!own && biome == 3 && r > 200 && b < 90)) { r = min(255, r * 98 / 100 + 9); g = g * 79 / 100; b = min(255, b * 76 / 100 + 10); }
    homePal[i] = C565(r, g, b);
  }
  tinted = phase;
  return true;
}
#pragma GCC push_options
#pragma GCC optimize("O2")
// Copie des lignes [row, row+rows[ du decor, colonnes [from, to[, vers l'ecran.
static void blitHome(int row, int rows, int from, int to, int top) {
  for (int r = 0; r < rows; r++) {
    const int y = top + r;
    if (y < 0 || y > 465) continue;
    const uint8_t *src = homeView + (row + r) * HOME_W;
    uint16_t *out = gfx->getFramebuffer() + y * LCD_WIDTH;
    for (int c = from; c < to; c++) if (const uint8_t v = src[c]) out[c] = homePal[v];
  }
}
static void drawVolcanoSmoke(uint32_t now, uint8_t phase) {
  uint16_t *fb = gfx->getFramebuffer();
  const uint16_t tone = phase == 3 ? C565(0x5c,0x56,0x78) : phase == 1 ? C565(0x74,0x6c,0x78) : C565(0x60,0x40,0x58);
  constexpr uint32_t LIFE = 7200; constexpr uint8_t PUFFS = 8;
  for (uint8_t i = 0; i < PUFFS; i++) {
    const uint32_t t = now + i * (LIFE / PUFFS), age = t % LIFE, seed = (t / LIFE * 7 + i * 5) % 9;
    const int k = age * 100 / LIFE;                                  // 0..100
    const int cx = 158 + (int)(k * k / 240) + (int)(sinf(age / 900.0f + i) * 2), cy = 76 - k * 50 / 100, rad = 4 + k * (9 + seed % 3) / 100;
    const int strength = k < 7 ? k * 2 : 14 * (100 - k) / 93;           // apparait puis se dissipe
    for (int dy = -rad; dy <= rad; dy++) for (int dx = -rad; dx <= rad; dx++) {
      const int d = dx * dx + dy * dy, x = (cx + dx) * 2, y = (cy + dy) * 2;
      if (d > rad * rad || x < 0 || x > 464 || y < 0) continue;
      const uint16_t c = lerp565(fb[y * LCD_WIDTH + x], dx + dy < -rad / 2 ? lerp565(tone, UI_WHITE, 3, 12) : tone, strength, 16);
      uint16_t *q = fb + y * LCD_WIDTH + x;
      q[0] = q[1] = q[LCD_WIDTH] = q[LCD_WIDTH + 1] = c;
    }
  }
}
#pragma GCC pop_options
static void drawLakeGlints(uint32_t now, uint8_t phase) {
  static const uint8_t G[14][2] = { {92,118},{104,126},{118,112},{126,130},{137,122},{146,110},{152,133},{161,127},{170,114},{178,131},{186,120},{196,113},{204,134},{141,129} };
  const uint16_t c = phase == 3 ? C565(0x90,0xb0,0xf0) : phase == 1 ? C565(0xd8,0xf6,0xff) : C565(0xff,0xd0,0xa0);
  for (uint8_t i = 0; i < 14; i++) {
    const uint32_t t = (now + i * 613UL) % 3200; if (t > 1500) continue;
    const int half = (int)(5 * sinf(t * 3.1416f / 1500)) + 1, x = G[i][0] + (int)(((now + i * 613UL) / 3200 * 5) % 9) - 4;
    gfx->fillRect((x - half) * 2, G[i][1] * 2, half * 4, 2, c);
  }
}
#include "home_effects.h"
// Renvoie false si la microSD n'a pas encore ces decors : l'ancien sol sert alors.
static bool drawHomeScenery(uint8_t biome, uint8_t phase, uint32_t now) {
  if (biome > 6) return false;
  // Decor de la region absent de la microSD : l'original, nouvel essai dans 30 s.
  static uint32_t missingAt = 0;
  uint8_t own = missingAt && now - missingAt < 30000UL ? 0 : regionHome(biome);
  if (own) {
    if (loadHomeScene(biome, phase, own)) {
      missingAt = 0;
      backEffects(own, phase, now); blitHome(0, HOME_H, 0, HOME_W, 0); frontEffects(own, phase, now);
      return true;
    }
    missingAt = now | 1;
  }
  if (!loadHomeScene(biome, phase, 0)) return false;
  if (biome == 3) drawVolcanoSmoke(now, phase);
  if (biome == 6) {
    // Trois iles, chacune a son rythme.
    blitHome(HOME_H, 76, 384, 466, 77 + (int)lroundf(4 * sinf(now / 1900.0f)));
    blitHome(HOME_H, 38, 64, 104, 155 + (int)lroundf(4 * sinf(now / 1500.0f + 2)));
    blitHome(HOME_H, 34, 326, 370, 149 + (int)lroundf(3 * sinf(now / 1300.0f + 4)));
  }
  blitHome(0, HOME_H, 0, HOME_W, 0);
  if (biome == 1) drawLakeGlints(now, phase);
  return true;
}
