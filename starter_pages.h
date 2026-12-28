#pragma once
// Premier demarrage : langue, region, trois Balls, sortie de Ball puis accueil
// du partenaire. Les zones tactiles sont dans starterTap() (TamaPoke.ino).

static const uint16_t STARTER_TONES[3] = { C565(0x34,0x9c,0x48), C565(0xdc,0x4a,0x34), C565(0x2c,0x78,0xc8) };  // plante, feu, eau
static uint8_t starterKind(int16_t dex) {
  for (uint8_t g = 0; g < 3; g++) for (uint8_t i = 0; i < 3; i++) if (STARTER_DEX[g][i] == dex) return i;
  return 0;
}
static const char *starterRegion(uint8_t g) { return g == 0 ? "KANTO" : g == 1 ? "JOHTO" : "HOENN"; }

static void starterOutline(const char *t, int cx, int y, uint8_t s, uint16_t c) {
  const uint16_t dark = C565(0x24,0x34,0x50);
  for (int dy = -1; dy <= 2; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) cardTextC(t, cx + dx, y + dy, s, dark);
  cardTextC(t, cx, y, s, c);
}
static void starterShadow(int cx, int y, int half, int tall, uint16_t c) {
  for (int d = -tall; d <= tall; d++) {
    const int w = (int)(half * sqrtf(1.0f - (float)d * d / (tall * tall + 1)));
    gfx->drawFastHLine(cx - w, y + d, w * 2, c);
  }
}
static void starterBack() { battleKey(136, 372, 194, 44, T(S_LAN_BACK), C565(0x66,0x70,0x88)); }

static void starterFlag(int x, int y, uint8_t lang) {   // 36 x 24
  const uint16_t red = C565(0xd0,0x28,0x30), yellow = C565(0xf8,0xc8,0x28), blue = C565(0x20,0x40,0x98), green = C565(0x20,0x88,0x48);
  gfx->fillRect(x - 1, y - 1, 38, 26, C565(0x28,0x2c,0x38));
  switch (lang) {
    case LANG_ES: gfx->fillRect(x, y, 36, 24, red); gfx->fillRect(x, y + 6, 36, 12, yellow); break;
    case LANG_EN:
      gfx->fillRect(x, y, 36, 24, blue);
      for (int i = 0; i < 36; i++) { const int d = i * 22 / 35; gfx->fillRect(x + i, y + max(0, d - 2), 1, 6 - max(0, d - 18), UI_WHITE); gfx->fillRect(x + i, y + max(0, 20 - d), 1, 4, UI_WHITE); }
      for (int i = 0; i < 36; i++) { const int d = i * 22 / 35; gfx->fillRect(x + i, y + d, 1, 2, red); gfx->fillRect(x + i, y + 22 - d, 1, 2, red); }
      gfx->fillRect(x + 13, y, 10, 24, UI_WHITE); gfx->fillRect(x, y + 7, 36, 10, UI_WHITE);
      gfx->fillRect(x + 15, y, 6, 24, red); gfx->fillRect(x, y + 9, 36, 6, red); break;
    case LANG_FR: gfx->fillRect(x, y, 12, 24, blue); gfx->fillRect(x + 12, y, 12, 24, UI_WHITE); gfx->fillRect(x + 24, y, 12, 24, red); break;
    case LANG_DE: gfx->fillRect(x, y, 36, 8, C565(0x18,0x18,0x18)); gfx->fillRect(x, y + 8, 36, 8, red); gfx->fillRect(x, y + 16, 36, 8, yellow); break;
    case LANG_IT: gfx->fillRect(x, y, 12, 24, green); gfx->fillRect(x + 12, y, 12, 24, UI_WHITE); gfx->fillRect(x + 24, y, 12, 24, red); break;
    default: gfx->fillRect(x, y, 14, 24, green); gfx->fillRect(x + 14, y, 22, 24, red); gfx->fillCircle(x + 14, y + 12, 5, yellow); gfx->fillCircle(x + 14, y + 12, 2, red); break;
  }
}

static void renderStarterLanguage() {
  static const char *const NAMES[6] = { "ESPANOL", "ENGLISH", "FRANCAIS", "DEUTSCH", "ITALIANO", "PORTUGUES" };
  sceneBackdrop(2, false);
  starterOutline("PokeTama", CX, 52, 5, C565(0xff,0xd8,0x40));
  drawPokeball(CX, 116, 1, 0);
  gfx->fillRect(CX - 96, 115, 70, 3, UI_WHITE); gfx->fillRect(CX + 26, 115, 70, 3, UI_WHITE);
  for (uint8_t i = 0; i < 6; i++) {
    const int x = STARTER_LANG_X(i), y = STARTER_LANG_Y(i);
    cardPanel(x, y, STARTER_LANG_W, STARTER_LANG_H, cardTrack());
    starterFlag(x + 14, y + 17, i);
    cardText(NAMES[i], x + 60, y + 22, cardFit(NAMES[i], STARTER_LANG_W - 64, 2), uiInk());
  }
}

// Bouton de region : un paysage arrondi, voile de la couleur de la region.
static void starterRegionKey(uint8_t g) {
  static const uint16_t C[3] = { C565(0xd4,0x40,0x3c), C565(0xd8,0x8c,0x1c), C565(0x1c,0x8c,0x78) };
  static const uint8_t PLACE[3] = { 2, 4, 1 }, TOP[3] = { 62, 62, 66 };   // foret, montagne, plage
  const int x0 = STARTER_GEN_X, y0 = STARTER_GEN_Y + g * STARTER_GEN_STEP, w = STARTER_GEN_W, h = STARTER_GEN_H, r = 22;
  gfx->fillRoundRect(x0, y0 + 5, w, h, r, cardDeep(C[g], 6));
  const uint16_t *runs, *palette;
  const uint32_t count = biomeRuns(PLACE[g], runs, palette);
  uint16_t *fb = gfx->getFramebuffer();
  uint32_t at = 0;
  const uint32_t from = (uint32_t)TOP[g] * RADAR_BIOME_W, to = from + (uint32_t)(h / 2) * RADAR_BIOME_W;
  for (uint32_t i = 0; i < count && at < to; i++) {
    const uint16_t packed = pgm_read_word(&runs[i]);
    const uint16_t color = pgm_read_word(&palette[packed & 0x3f]);
    for (uint16_t n = packed >> 6; n; n--, at++) {
      if (at < from || at >= to) continue;
      const int sx = at % RADAR_BIOME_W * 2, row = (int)((at - from) / RADAR_BIOME_W) * 2;
      if (sx < x0 || sx >= x0 + w) continue;
      const int veil = max(3, 17 - (sx - x0) * 17 / w);      // opaque a gauche, paysage a droite
      const uint16_t c = lerp565(color, C[g], veil, 18);
      for (int py = row; py < row + 2; py++) for (int px = sx; px < sx + 2; px++) {
        const int ex = px - x0 < r ? r - (px - x0) : px - x0 >= w - r ? px - x0 - (w - r) + 1 : 0;
        const int ey = py < r ? r - py : py >= h - r ? py - (h - r) + 1 : 0;
        const int d = ex && ey ? ex * ex + ey * ey : 0;
        if (d > r * r) continue;
        const bool rim = py < 3 || py >= h - 3 || px - x0 < 3 || px - x0 >= w - 3 || d > (r - 3) * (r - 3);
        fb[(uint32_t)(y0 + py) * LCD_WIDTH + px] = rim ? UI_WHITE : c;
      }
    }
  }
  const int cy = y0 + h / 2;
  drawPokeball(x0 + 40, cy, 1, 0);
  starterOutline(starterRegion(g), x0 + 148, cy - 15, 4, UI_WHITE);
  gfx->fillCircle(x0 + w - 36, cy, 17, UI_WHITE);
  gfx->fillTriangle(x0 + w - 41, cy - 9, x0 + w - 41, cy + 9, x0 + w - 27, cy, C[g]);
}
static void renderStarterRegions() {
  sceneBackdrop(0, false);
  cardHeader(tr6("TU AVENTURA","ADVENTURE","TON AVENTURE","ABENTEUER","AVVENTURA","AVENTURA"), 74);
  starterOutline(tr6("Elige una region","Choose a region","Choisis ta region","Waehle eine Region","Scegli una regione","Escolhe uma regiao"), CX, 100, 2, UI_WHITE);
  for (uint8_t g = 0; g < 3; g++) starterRegionKey(g);
  starterBack();
}

// Socle : blanc tant que la Ball est fermee, puis a la couleur du type.
static const uint16_t STARTER_WHITE = C565(0xe6,0xea,0xf4);
static void starterStand(int cx, int y, int half, int tall, uint16_t tone) {
  starterShadow(cx, y + 8, half, tall, tone == STARTER_WHITE ? C565(0x8c,0x96,0xb4) : cardDeep(tone, 6));
  starterShadow(cx, y, half, tall, tone);
  starterShadow(cx, y - 1, half * 5 / 6, tall * 3 / 4, lerp565(tone, UI_WHITE, 4, 10));
}
static void renderStarterBalls(uint32_t now) {
  const uint8_t g = starterGeneration - 1;
  sceneBackdrop(0, false);
  cardHeader(starterRegion(g), 74);
  starterOutline(tr6("Elige tu companero","Choose your partner","Choisis ton partenaire","Waehle deinen Partner","Scegli il compagno","Escolhe o parceiro"), CX, 112, 2, UI_WHITE);
  // Une Ball saute a la fois, chacune sur son socle.
  const uint32_t beat = now % 2700;
  for (uint8_t i = 0; i < 3; i++) {
    const int x = STARTER_BALL_X[i], t = (int)beat - i * 900;
    const int hop = t >= 0 && t < 700 ? (int)(26 * fabsf(sinf(t * (float)PI / 350)) * (t < 350 ? 1.0f : 0.4f)) : 0;
    starterStand(x, 288, 58, 16, STARTER_WHITE);
    starterShadow(x, 288, 34 - hop / 3, 7, C565(0xa4,0xae,0xc8));
    drawPokeball(x, 247 - hop, 2, 0);
  }
  starterBack();
}

static void starterSparkles(uint32_t t, int cy) {
  for (int i = 0; i < 12; i++) {
    const float a = i * (float)PI / 6; const int d = 50 + (int)(t / 6) + (i & 1) * 22, s = 7 - (int)min(6U, (unsigned)(t / 130));
    const int x = CX + (int)(cosf(a) * d), y = cy + (int)(sinf(a) * d * 0.8f); const uint16_t c = i & 1 ? C565(0xff,0xe0,0x60) : UI_WHITE;
    if (y > 294) continue;
    gfx->fillRect(x - s, y - 1, s * 2 + 1, 3, c); gfx->fillRect(x - 1, y - s, 3, s * 2 + 1, c);
  }
}
// Un Pokemon en grand (zoom entier), pose sur ses pieds.
static void starterBigFrom(PmdMon &m, int feet, uint32_t t, int tall) {
  const PmdAct &a = m.acts[PMD_IDLE];
  if (!a.frames) return;
  int top = a.h, low = -1, sole = 0;           // sole : point le plus bas de toute l'animation
  for (uint32_t i = 0, n = (uint32_t)a.frames * a.w * a.h; i < n; i++) if (a.data[i] != 0xFF) {
    const int y = i / a.w % a.h;
    sole = max(sole, y);
    if (i < (uint32_t)a.w * a.h) { top = min(top, y); low = y; }
  }
  const int zoom = 256 * constrain((tall + (low - top) / 2) / max(1, low - top + 1), 2, 6);
  drawSpriteZoom(gfx->getFramebuffer(), LCD_WIDTH, LCD_HEIGHT, a.data + (uint32_t)pmdFrameAt(a, t, true) * a.w * a.h, a.w, {0,0,a.w,a.h}, m.pal,
                 CX - a.w * zoom / 512, feet - (sole + 1) * zoom / 256, zoom, false, INK_K);
}
static void starterBig(int16_t dex, int feet, uint32_t t) {
  if (!galleryPmd.loaded || !galleryPmd.acts[PMD_IDLE].frames) { drawStarterThumbCentered((starterPreviewShiny ? shinyThumbs : thumbs).get(dex), dex, CX, feet - 66, 8); return; }
  starterBigFrom(galleryPmd, feet, t, 112);
}
static void renderStarterReveal(uint32_t now) {
  static const uint8_t PLACE[3] = { 2, 3, 1 };              // foret, volcan, plage
  const int16_t dex = starterPreviewDex;
  const uint8_t kind = starterKind(dex);
  const uint16_t tone = STARTER_TONES[kind];
  const uint32_t t = now - starterPreviewAt;
  const bool party = starterWelcomeAt;
  const uint32_t w = party ? now - starterWelcomeAt : 0;
  // Decor neutre jusqu'a l'eclair : rien ne trahit le Pokemon.
  sceneBackdrop(t < STARTER_OPEN_MS ? 0 : PLACE[kind], false);
  if (t < STARTER_OPEN_MS) {
    const int shake = t < STARTER_SHAKE_MS ? (int)(12 * sinf(t / 42.0f)) : 0;
    starterStand(CX, 262, 104, 22, STARTER_WHITE);
    starterShadow(CX, 262, 44, 9, C565(0xa4,0xae,0xc8));
    drawPokeball(CX + shake, 203, 3, t < STARTER_SHAKE_MS ? 0 : min(12, (int)(t - STARTER_SHAKE_MS) / 12));
    if (t >= 860) gfx->fillCircle(CX, 205, 60 + (int)(t - 860) * 280 / (STARTER_OPEN_MS - 860), UI_WHITE);
    return;
  }
  const uint32_t shown = t - STARTER_OPEN_MS;
  const int hop = party ? (int)(18 * fabsf(sinf(w * (float)PI / 420))) : 0;
  starterStand(CX, 262, 104, 22, tone);
  starterShadow(CX, 262, 56 - hop / 2, 9, cardDeep(tone, 3));
  starterBig(dex, 266 - hop, now);
  if (shown < 800) {
    starterSparkles(shown, 200);
    if (shown < 330) for (int k = 0; k < 9; k++) gfx->drawCircle(CX, 200, 60 + (int)shown / 2 + k, UI_WHITE);
  }
  if (starterPreviewShiny) for (int i = 0; i < 9; i++) {      // etoiles dorees qui scintillent
    const int beat = (int)((now / 70 + i * 5) % 18), s = beat < 9 ? beat : 18 - beat;
    const float a = i * 2 * (float)PI / 9 + now / 2600.0f;
    const int x = CX + (int)(cosf(a) * (92 + (i % 3) * 16)), y = 190 + (int)(sinf(a) * (66 + (i % 3) * 8));
    const uint16_t gold = i % 3 ? C565(0xff,0xd4,0x38) : C565(0xff,0xf6,0xb8);
    for (int d = 0; d <= s; d++) { const int k = (s - d) / 3; gfx->drawFastVLine(x + d, y - k, 2 * k + 1, gold); gfx->drawFastVLine(x - d, y - k, 2 * k + 1, gold); gfx->drawFastHLine(x - k, y + d, 2 * k + 1, gold); gfx->drawFastHLine(x - k, y - d, 2 * k + 1, gold); }
  }
  if (party) {
    static const uint16_t COLORS[5] = { C565(0xf4,0x50,0x48), C565(0xff,0xd0,0x38), C565(0x50,0xc0,0x60), C565(0x48,0x98,0xf0), C565(0xf0,0x80,0xc0) };
    for (int i = 0; i < 34; i++) {
      const int y = (int)(w / (5 + i % 4)) + (i * 53) % 300 - 180;
      if (y < 0 || y > 290) continue;
      const int x = (i * 71) % 420 + 23 + (int)(10 * sinf(w / 220.0f + i));
      gfx->fillRect(x, y, (w / 120 + i) & 1 ? 9 : 5, (w / 120 + i) & 1 ? 5 : 9, COLORS[i % 5]);
    }
    starterOutline(tr6("BIENVENIDO!","WELCOME!","BIENVENUE !","WILLKOMMEN!","BENVENUTO!","BEM-VINDO!"), CX, 58, 4, UI_WHITE);
  } else starterOutline(starterRegion(starterGeneration ? starterGeneration - 1 : 0), CX, 46, 3, UI_WHITE);
  // Panneau du bas a la couleur du type.
  gfx->fillRect(0, 296, 466, 170, uiBg()); gfx->fillRect(0, 296, 466, 5, tone);
  const char *name = dexName(dex);
  cardTextC(name, CX, party ? 324 : 312, party ? 4 : 3, darkMode ? lerp565(tone, UI_WHITE, 4, 10) : tone);
  if (party) {
    cardTextC(tr6("es tu companero!","is your partner!","est ton partenaire !","ist dein Partner!","e il tuo compagno!","e teu parceiro!"), CX, 374, 2, uiInk());
    return;
  }
  const char *type = battleTypeName(DEX_TBL[dex].type1);
  const int chip = (int)strlen(type) * 6 + 18, x = CX - (chip + (starterPreviewShiny ? 66 : 0)) / 2;
  cardTypeChip(x, 342, DEX_TBL[dex].type1);
  if (starterPreviewShiny) {
    gfx->fillRoundRect(x + chip + 8, 342, 58, 18, 9, C565(0xb8,0x7c,0x10));
    gfx->fillRoundRect(x + chip + 9, 343, 56, 16, 8, C565(0xff,0xcc,0x30));
    cardTextC("SHINY", x + chip + 37, 347, 1, C565(0x50,0x30,0x08));
  }
  battleKey(88, 368, 140, 46, T(S_LAN_BACK), C565(0x66,0x70,0x88));
  battleKey(238, 368, 140, 46, tr6("ELEGIR","CHOOSE","CHOISIR","WAEHLEN","SCEGLI","ESCOLHER"), tone);
}

void renderStarterSelect() {
  if (!starterDirty) { perfRenderSkipCount++; return; }
  starterDirty = false;
  const uint32_t now = millis();
  if (!starterLanguageChosen) renderStarterLanguage();
  else if (starterPreviewDex > 0) renderStarterReveal(now);
  else if (starterGeneration == 0) renderStarterRegions();
  else renderStarterBalls(now);
  gfx->flush();
}
