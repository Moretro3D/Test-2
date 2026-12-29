#pragma once
// Trois regions, sept lieux chacune : carte, port, traversee en bateau et
// decors de combat. Images 466x466 sur la microSD (tools/generate_region_art.py).

enum : uint8_t { ART_MAP = 0, ART_PORT = 3, ART_COAST = 6, ART_BOAT = 9, ART_MANOR, ART_ICE, ART_ROCKS, ART_TOWER, ART_LAND, ART_MINI = 35 };
static constexpr uint32_t TRIP_MS[3] = { 6500, 6500, 7500 };
static constexpr uint8_t PORT_ZONE = 7;
static const char *const REGION_NAME[3] = { "KANTO", "JOHTO", "HOENN" };
static const uint16_t REGION_TONE[3] = { C565(0xd8,0x44,0x40), C565(0xe8,0x88,0x20), C565(0x2c,0x98,0x70) };
static const uint16_t REGION_INK = C565(0x20,0x1c,0x2c), PORT_TONE = C565(0xe0,0x9a,0x1c), PLACE_FIRE = C565(0xb8,0x44,0x28);

struct RegionArt {
  int16_t index = -1;
  uint16_t w = 0, h = 0;
  uint8_t *px = nullptr;
  uint16_t pal[256];
  bool load(uint8_t wanted) {
    if (px && index == wanted) return true;
    unload();
    const SceneArt art = sceneArt(SceneRegion, wanted);
    if (!art || art.colors != 256 || art.size < 5) return false;
    w = art.data[0] | art.data[1] << 8; h = art.data[2] | art.data[3] << 8;
    if (w && h && w <= 512 && h <= 512) px = (uint8_t *)ps_malloc((uint32_t)w * h);
    const bool ok = px && MiniInflate::inflate(art.data + 4, art.size - 4, px, (uint32_t)w * h);
    if (ok) { memcpy(pal, art.pal, sizeof(pal)); index = wanted; } else unload();
    sceneArtFree(SceneRegion);         // l'image compressee ne sert plus
    return ok;
  }
  void unload() { if (px) free(px); px = nullptr; index = -1; }
};
static RegionArt regionBack, tripCoast, tripBoat, tripPass[2];

static uint16_t artTone(uint16_t c, bool night, bool lights = true) {
  if (!night) return c;
  const int r = c >> 11, g = c >> 5 & 63, b = c & 31;
  // Flammes, lanternes et lave restent allumees.
  if (lights && r > 25 && b < 13 && r * 2 - g > 6) return lerp565(c, C565(0x18,0x18,0x48), 2, 18);
  return lerp565(c, C565(0x0a,0x12,0x40), lights ? 10 : 12, 18);
}
// Une image plein ecran ; de nuit, seule la palette change.
static bool drawFullArt(uint8_t index, bool night) {
  if (!regionBack.load(index) || regionBack.w != LCD_WIDTH || regionBack.h != LCD_HEIGHT) return false;
  // Ciels du soir et erables : oranges sans etre des lumieres.
  const bool lights = index != ART_PORT + 1 && index != ART_LAND + 7 && index != ART_LAND + 13;
  uint16_t tone[256];
  for (int i = 0; i < 256; i++) tone[i] = artTone(regionBack.pal[i], night, lights);
  uint16_t *fb = gfx->getFramebuffer();
  const uint8_t *px = regionBack.px;
  for (int32_t n = (int32_t)LCD_WIDTH * LCD_HEIGHT; n--;) *fb++ = tone[*px++];
  return true;
}

// Les sept decors d'origine : Kanto, sauf le volcan qui est a Hoenn.
static bool originalLand(uint8_t region, uint8_t biome) { return biome == 3 ? region == 2 : region == 0; }
// Decor du lieu, pour le combat. Carte pas a jour : l'ancien decor.
void drawRegionLand(uint8_t region, uint8_t biome) {
  const uint8_t b = biome < 7 ? biome : 0;
  if (originalLand(region, b) && drawBattleNight(b)) return;
  if (!drawFullArt(ART_LAND + (region % 3) * 7 + b, isNightHour())) drawBiomeCanvasBackground(b);
}
static void drawRegionSearch(uint8_t region, uint8_t biome) {
  if (originalLand(region, biome)) { drawBiomeMap(biome); return; }
  drawRegionLand(region, biome);
}

static const char *regionCity(uint8_t region) {
  switch (region) {
    case 1:  return tr6("OLIVO","OLIVINE CITY","OLIVILLE","OLIVIANA CITY","OLIVINOPOLI","OLIVINE");
    case 2:  return tr6("PORTUAL","SLATEPORT CITY","POIVRESSEL","GRAPHITPORT CITY","PORTO SELCEPOLI","SLATEPORT");
    default: return tr6("CARMIN","VERMILION CITY","CARMIN SUR MER","ORANIA CITY","ARANCIOPOLI","VERMILION");
  }
}
// Etiquette de la carte : le biome, sauf la ou il n'y a pas de volcan.
static const char *zoneName(uint8_t region, uint8_t zone) {
  if (zone == PORT_ZONE) return tr6("PUERTO","PORT","PORT","HAFEN","PORTO","PORTO");
  if (zone == 3 && region == 0) return tr6("MANSION","MANSION","MANOIR","VILLA","VILLA","MANSAO");
  if (zone == 3 && region == 1) return tr6("TORRE","TOWER","TOUR CENDREE","TURMRUINE","TORRE","TORRE");
  return battleBiomeName(zone);
}
// Nom du lieu, montre pendant la recherche.
static const char *placeName(uint8_t region, uint8_t biome) {
  switch (region * 7 + biome) {
    case 0:  return tr6("ZONA SAFARI","SAFARI ZONE","PARC SAFARI","SAFARI-ZONE","ZONA SAFARI","ZONA SAFARI");
    case 1:  return tr6("RUTA 21","ROUTE 21","CHENAL 21","ROUTE 21","PERCORSO 21","ROTA 21");
    case 2:  return tr6("BOSQUE VERDE","VIRIDIAN FOREST","FORET DE JADE","VERTANIA-WALD","BOSCO SMERALDO","FLORESTA VIRIDIAN");
    case 3:  return tr6("MANSION POKEMON","POKEMON MANSION","MANOIR POKEMON","POKEMON-HAUS","VILLA POKEMON","MANSAO POKEMON");
    case 4:  return tr6("MT. MOON","MT. MOON","MONT SELENITE","MONDBERG","MONTE LUNA","MT. MOON");
    case 5:  return tr6("ISLAS ESPUMA","SEAFOAM ISLANDS","ILES ECUME","SEESCHAUMINSELN","ISOLE SPUMARINE","ILHAS SEAFOAM");
    case 6:  return tr6("MESETA ANIL","INDIGO PLATEAU","PLATEAU INDIGO","INDIGO PLATEAU","ALTOPIANO BLU","PLANALTO INDIGO");
    case 7:  return tr6("PARQUE NACIONAL","NATIONAL PARK","PARC NATUREL","NATIONALPARK","PARCO NAZIONALE","PARQUE NACIONAL");
    case 8:  return tr6("ISLAS REMOLINO","WHIRL ISLANDS","TOURB'ILES","STRUDELINSELN","ISOLE VORTICOSE","ILHAS WHIRL");
    case 9:  return tr6("ENCINAR","ILEX FOREST","BOIS AUX CHENES","STEINEICHENWALD","BOSCO DI LECCI","FLORESTA ILEX");
    case 10: return tr6("TORRE QUEMADA","BURNED TOWER","TOUR CENDREE","TURMRUINE","TORRE BRUCIATA","TORRE QUEIMADA");
    case 11: return tr6("MT. PLATEADO","MT. SILVER","MONT ARGENTE","SILBERBERG","MONTE ARGENTO","MT. SILVER");
    case 12: return tr6("RUTA HELADA","ICE PATH","ROUTE DE GLACE","EISPFAD","VIA GELATA","CAMINHO DE GELO");
    case 13: return tr6("TORRE CAMPANA","BELL TOWER","TOUR CARILLON","GLOCKENTURM","TORRE CAMPANA","TORRE DO SINO");
    case 14: return tr6("CIUDAD ARBOREA","FORTREE CITY","CIMETRONELLE","BAUMHAUSEN CITY","FORESTOPOLI","FORTREE");
    case 15: return tr6("PUEBLO OROMAR","PACIFIDLOG TOWN","PACIFIVILLE","FLOSSBRUNN","OROCEA","PACIFIDLOG");
    case 16: return tr6("BOSQUE PETALIA","PETALBURG WOODS","BOIS CLEMENTI","BLUETENBURGWALD","BOSCO PETALO","BOSQUE PETALBURG");
    case 17: return tr6("MT. CENIZO","MT. CHIMNEY","MONT CHIMNEE","SCHLOTBERG","MONTE CAMINO","MT. CHIMNEY");
    case 18: return tr6("CASCADA METEORO","METEOR FALLS","SITE METEORE","METEORFAELLE","CASCATE METEORA","CATARATA METEORO");
    case 19: return tr6("CUEVA CARDUMEN","SHOAL CAVE","GROTTE TREFONDS","KUESTENHOEHLE","GROTTA ONDOSA","CAVERNA SHOAL");
    default: return tr6("PILAR CELESTE","SKY PILLAR","PILIER CELESTE","HIMMELTURM","TORRE DEI CIELI","PILAR CELESTE");
  }
}

// ---- carte ----
static const int16_t ZONE_X[3][8] = { {327,339,122,128,246,320,145,222}, {238,118,310,130,362,328,256,106}, {265,332,128,224,112,361,377,236} };
static const int16_t ZONE_Y[3][8] = { {190,297,225,386,108,390,155,276}, {231,371,325,134,197,122,162,231}, {250,380,256,165,160,143,262,318} };
static void zoneLabel(uint16_t tone, const char *name, int cx, int cy) {
  const int w = ((int)strlen(name) * 12 + 14) & ~1, x = (cx - w / 2) & ~1, y = (cy - 12) & ~1;
  gfx->fillRect(x + 2, y, w - 4, 26, REGION_INK); gfx->fillRect(x, y + 2, w, 22, REGION_INK);
  gfx->fillRect(x + 4, y + 2, w - 8, 20, UI_WHITE); gfx->fillRect(x + 2, y + 4, w - 4, 16, UI_WHITE);
  gfx->fillRect(x + 4, y + 4, w - 8, 16, tone);
  cardText(name, x + 8, y + 5, 2, UI_WHITE);
}
static void regionBanner(const char *title, uint16_t tone, int y, uint8_t size) {
  const int w = (int)strlen(title) * 6 * size + 26, h = 8 * size + 16;
  gfx->fillRoundRect(CX - w / 2 - 2, y - 2, w + 4, h + 4, 11, REGION_INK);
  gfx->fillRoundRect(CX - w / 2, y, w, h, 10, tone);
  cardTextC(title, CX + 1, y + 9, size, REGION_INK);
  cardTextC(title, CX, y + 8, size, UI_WHITE);
}
static void regionBackKey() {
  gfx->fillRoundRect(CX - 58, 421, 116, 28, 12, C565(0x3c,0x42,0x54));
  gfx->fillRoundRect(CX - 58, 418, 116, 28, 12, C565(0x66,0x70,0x88));
  cardTextC(T(S_LAN_BACK), CX, 425, 2, UI_WHITE);
}
static void drawAnchor(int cx, int cy) {
  gfx->fillCircle(cx, cy, 19, REGION_INK); gfx->fillCircle(cx, cy, 17, UI_WHITE); gfx->fillCircle(cx, cy, 14, PORT_TONE);
  gfx->fillCircle(cx, cy - 8, 4, UI_WHITE); gfx->fillCircle(cx, cy - 8, 2, PORT_TONE);
  gfx->fillRect(cx - 1, cy - 6, 3, 16, UI_WHITE); gfx->fillRect(cx - 5, cy - 3, 11, 3, UI_WHITE);
  gfx->fillRect(cx - 9, cy + 3, 3, 4, UI_WHITE); gfx->fillRect(cx + 7, cy + 3, 3, 4, UI_WHITE); gfx->fillRect(cx - 7, cy + 6, 15, 3, UI_WHITE);
}
static void drawRegionMap(uint8_t region) {
  const bool drawn = drawFullArt(ART_MAP + region, isNightHour());
  if (!drawn) gfx->fillScreen(C565(0x20,0x78,0xc8));
  regionBanner(REGION_NAME[region], REGION_TONE[region], 14, 3);
  if (!drawn) cardTextC(tr6("ACTUALIZA LA MICROSD","UPDATE THE MICROSD","MICROSD A METTRE A JOUR","MICROSD AKTUALISIEREN","AGGIORNA LA MICROSD","ATUALIZE O MICROSD"), CX, 62, 2, UI_WHITE);
  for (uint8_t zone = 0; zone < 8; zone++) {
    const int x = ZONE_X[region][zone], y = ZONE_Y[region][zone];
    const uint16_t tone = zone == PORT_ZONE ? PORT_TONE : zone == 3 ? PLACE_FIRE : biomeTone(zone);
    if (zone == PORT_ZONE) drawAnchor(x, y - 28);
    zoneLabel(tone, zoneName(region, zone), x, y);
  }
  regionBackKey();
}

// ---- images posees sur l'eau ----
// Pose une image a la largeur voulue. haze 0-256 : fondu vers la couleur du
// ciel. reflect : reflet ondule sous la ligne d'eau. lean : roulis du bateau.
static void blitArt(const RegionArt &art, int cx, int base, int width, uint16_t sky, int haze, bool night, bool reflect, float t, float lean) {
  if (!art.px || width < 8) return;
  uint16_t tone[256];
  for (int i = 0; i < 256; i++) { tone[i] = artTone(art.pal[i], night); if (haze > 0) tone[i] = lerp565(tone[i], sky, haze, 256); }
  const int height = (int32_t)art.h * width / art.w, x0 = cx - width / 2;
  const uint32_t step = ((uint32_t)art.w << 16) / width;
  uint16_t *fb = gfx->getFramebuffer();
  const int from = max(0, -x0), to = min(width, LCD_WIDTH - x0);
  for (int x = from; x < to; x++) {
    const int sx = min((int)art.w - 1, (int)((x * step) >> 16)), drop = (int)lroundf((x - width / 2) * lean);
    for (int y = max(0, height - base - drop); y < height; y++) {
      const int Y = base - height + y + drop;
      if (Y >= LCD_HEIGHT) break;
      const uint8_t c = art.px[min((int)art.h - 1, (int)((y * step) >> 16)) * art.w + sx];
      if (c != 255) fb[Y * LCD_WIDTH + x0 + x] = tone[c];
    }
  }
  if (!reflect) return;
  const int depth = height * 55 / 100;
  for (int r = 0; r < depth; r++) {
    const int Y = base + r, row = height - 1 - r * 3 / 2;
    if (Y >= LCD_HEIGHT || row < 0) break;
    const uint8_t *src = art.px + min((int)art.h - 1, (int)((row * step) >> 16)) * art.w;
    const int slide = x0 + (int)lroundf(3 * sinf(r * .45f + t * 4) * (r / 24.0f + .4f)), mix = 100 * (depth - r) / depth;
    uint16_t *out = fb + Y * LCD_WIDTH;
    for (int x = max(0, -slide), end = min(width, LCD_WIDTH - slide); x < end; x++) {
      const uint8_t c = src[min((int)art.w - 1, (int)((x * step) >> 16))];
      if (c != 255) out[slide + x] = lerp565(out[slide + x], tone[c], mix, 256);
    }
  }
  const uint8_t *foot = art.px + (art.h > 3 ? art.h - 3 : 0) * art.w;       // ecume au pied
  for (int x = from; x < to; x++)
    if (foot[min((int)art.w - 1, (int)((x * step) >> 16))] != 255 && (x / 6 + (int)(t * 3)) % 4)
      for (int k = 0; k < 2; k++) if (base + k < LCD_HEIGHT) { uint16_t &p = fb[(base + k) * LCD_WIDTH + x0 + x]; p = lerp565(p, C565(0xeb,0xf8,0xff), 10, 16); }
}

// ---- port ----
static uint8_t regionPage = 0;          // 0 carte, 1 port, 2 traversee
static uint8_t tripTo = 0;
static uint32_t tripStart = 0, regionTouched = 0;
static const int16_t PORT_X[2] = { 118, 348 };
static uint8_t portChoice(uint8_t slot) { const uint8_t here = pet.region; uint8_t n = 0; for (uint8_t r = 0; r < 3; r++) if (r != here && n++ == slot) return r; return here; }
static void drawPort() {
  const bool night = isNightHour();
  const float t = (millis() % 100000UL) / 1000.0f;
  if (!drawFullArt(ART_PORT + pet.region, night)) gfx->fillScreen(C565(0x20,0x78,0xc8));
  uint16_t *fb = gfx->getFramebuffer() + 318 * LCD_WIDTH;     // l'eau plus sombre sous les choix
  for (int32_t n = (int32_t)148 * LCD_WIDTH; n--; fb++) *fb = lerp565(*fb, C565(0x08,0x14,0x30), 8, 18);
  if (tripBoat.load(ART_BOAT)) blitArt(tripBoat, CX, 316 + (int)lroundf(2.4f * sinf(t * 2.4f)), 252, 0, 0, night, false, t, 0);
  regionBanner(regionCity(pet.region), PORT_TONE, 46, 2);
  for (uint8_t i = 0; i < 2; i++) {
    const uint8_t r = portChoice(i); const int cx = PORT_X[i], cy = 336;
    gfx->fillCircle(cx, cy, 60, REGION_INK); gfx->fillCircle(cx, cy, 58, REGION_TONE[r]);
    if (tripPass[i].load(ART_MINI + r)) blitArt(tripPass[i], cx, cy + 54, 108, 0, 0, false, false, 0, 0);
    const int w = 5 * 12 + 22;
    gfx->fillRoundRect(cx - w / 2 - 2, cy + 40, w + 4, 28, 8, REGION_INK);
    gfx->fillRoundRect(cx - w / 2, cy + 42, w, 24, 7, REGION_TONE[r]);
    cardTextC(REGION_NAME[r], cx, cy + 47, 2, UI_WHITE);
  }
  regionBackKey();
}
static void freeTripArt() { tripCoast.unload(); tripBoat.unload(); tripPass[0].unload(); tripPass[1].unload(); }

// ---- traversee ----
struct TripLook { uint16_t sky[4], sea[4], foam, cloud, shade; };
static const TripLook TRIP_LOOK[4] = {
  { {C565(44,120,216),C565(84,164,240),C565(140,206,250),C565(206,238,255)}, {C565(70,170,228),C565(40,132,208),C565(28,100,182),C565(20,74,150)}, C565(210,244,255), C565(255,255,255), C565(204,228,246) },
  { {C565(92,60,128),C565(196,92,120),C565(250,150,92),C565(255,208,132)}, {C565(214,130,112),C565(120,84,132),C565(64,62,120),C565(40,44,96)}, C565(255,200,140), C565(255,190,170), C565(214,120,130) },
  { {C565(34,132,200),C565(64,184,220),C565(128,220,226),C565(214,246,226)}, {C565(74,214,204),C565(38,176,190),C565(24,134,170),C565(18,96,142)}, C565(220,255,244), C565(250,255,255), C565(196,234,236) },
  { {C565(34,38,60),C565(52,58,86),C565(74,82,110),C565(104,114,138)}, {C565(74,94,122),C565(50,70,102),C565(36,52,84),C565(26,38,66)}, C565(150,170,196), C565(84,90,114), C565(60,66,90) } };
static float unit(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static uint16_t blend(uint16_t a, uint16_t b, float t) { return lerp565(a, b, (int)(unit(t) * 64), 64); }
static uint32_t tripHash(uint32_t n) { n *= 2654435761u; n ^= n >> 15; n *= 0x2C1B3C6Du; return n ^ n >> 13; }
static float slip(float x, float span) { x = fmodf(x, span); return x < 0 ? x + span : x; }

// k : 0 au depart, 1 a l'arrivee. t : secondes ecoulees.
static void drawTrip(uint8_t to, float k, float t) {
  static constexpr int SEA = 224;
  const bool night = isNightHour();
  const float storm = to == 2 ? 1 - unit((k - .36f) / .14f) : 0;
  TripLook v = TRIP_LOOK[to];
  if (storm > 0) {
    const TripLook &s = TRIP_LOOK[3];
    for (int i = 0; i < 4; i++) { v.sky[i] = blend(v.sky[i], s.sky[i], storm); v.sea[i] = blend(v.sea[i], s.sea[i], storm); }
    v.foam = blend(v.foam, s.foam, storm); v.cloud = blend(v.cloud, s.cloud, storm); v.shade = blend(v.shade, s.shade, storm);
  }
  if (night) {
    const uint16_t navy = C565(0x08,0x10,0x38);
    for (int i = 0; i < 4; i++) { v.sky[i] = blend(v.sky[i], navy, .82f - i * .06f); v.sea[i] = blend(v.sea[i], navy, .66f); }
    v.foam = blend(v.foam, navy, .35f); v.cloud = blend(v.cloud, navy, .62f); v.shade = blend(v.shade, navy, .7f);
  }
  for (int y = 0; y < SEA; y += 8) { const float q = y * 3.0f / SEA; const int i = min(2, (int)q); gfx->fillRect(0, y, LCD_WIDTH, 8, blend(v.sky[i], v.sky[i + 1], q - i)); }
  if (night) {
    if (storm < .5f) {
      for (int i = 0; i < 40; i++) { const uint32_t h = tripHash(i + 700); if ((h >> 24) % 7 != (uint32_t)(t * 2) % 7) gfx->fillRect(h % 466, (h >> 10) % 190, 2, 2, C565(200,210,250)); }
      gfx->fillCircle(150, 84, 28, C565(250,244,208)); gfx->fillCircle(162, 76, 24, blend(v.sky[0], v.sky[1], .9f));
    }
  } else if (to == 1) { const int y = 140 + (int)(k * 52); gfx->fillCircle(160, y, 44, C565(255,226,150)); gfx->fillCircle(160, y, 36, C565(255,240,190)); }
  else if (to == 0) gfx->fillCircle(346, 74, 26, C565(255,240,150));
  else if (storm < .5f) gfx->fillCircle(118, 78, 30, C565(255,244,170));
  if (storm > .6f) { const int beat = (int)(t * 10) % 23; if (beat == 3 || beat == 5) {
    gfx->fillRect(0, 0, LCD_WIDTH, SEA, C565(190,200,230));
    for (int i = -2; i <= 2; i++) { gfx->drawLine(300 + i, 20, 276 + i, 88, UI_WHITE); gfx->drawLine(276 + i, 88, 300 + i, 96, UI_WHITE); gfx->drawLine(300 + i, 96, 272 + i, 192, UI_WHITE); }
  } }
  for (int i = 0; i < 9; i++) {
    const uint32_t h = tripHash(i + 11);
    const float w = (32 + h % 36) * (1 + storm * .5f);
    const int x = (int)slip((h >> 8) % 660 - t * (11 + (h >> 20) % 20), 680) - 110, y = 36 + (h >> 14) % 130 - (int)(storm * 16);
    static const float DX[4] = {0,.25f,.53f,.74f}, DY[4] = {0,-.22f,-.05f,.05f}, RR[4] = {.28f,.23f,.25f,.17f};
    for (int j = 0; j < 4; j++) gfx->fillCircle(x + (int)(DX[j] * w), y + (int)(DY[j] * w), (int)(RR[j] * w), v.cloud);
    gfx->fillRect(x - (int)(w * .3f), y + (int)(w * .12f), (int)(w * 1.3f), (int)(w * .2f), v.shade);
  }
  for (int y = SEA; y < LCD_HEIGHT; y += 6) { const float q = (y - SEA) * 3.0f / (LCD_HEIGHT - SEA); const int i = min(2, (int)q); gfx->fillRect(0, y, LCD_WIDTH, 6, blend(v.sea[i], v.sea[i + 1], q - i)); }
  if (to == 1) for (int y = SEA + 4; y < 380; y += 10) { const int w = 16 + (y * 7 / 2 % 11) * 2 + (int)(6 * sinf(t * 5 + y)); gfx->fillRect(160 - w, y, w * 2, 4, night ? C565(150,156,190) : C565(255,206,140)); }
  for (int r = 0; r < 17; r++) {                       // vagues, plus rapides devant
    const int y = SEA + 8 + r * r * 72 / 100 + r * 32 / 10, w = 12 + r * 22 / 10;
    const uint16_t c = blend(v.sea[min(3, r / 5)], v.foam, .55f);
    for (int j = 0; j < 5; j++) gfx->fillRect((int)slip(j * 122 + r * 74 - t * (28 + r * 14), 600) - 68, y + (int)(sinf(t * 2.4f + r + j) * (1.6f + storm * 5)), w, r < 9 ? 3 : 5, c);
  }
  auto pass = [&](RegionArt &art, uint8_t index, int x, int base, int width, float haze) {
    if (x > -width / 2 && x < LCD_WIDTH + width / 2 && art.load(index)) blitArt(art, x, base, width, v.sky[3], (int)(haze * 256), night, true, t, 0);
  };
  if (to == 0) {
    const int x = 600 - (int)(k * 1280);
    pass(tripPass[0], ART_MANOR, x, SEA + 10, 192, .1f);
    for (int i = 0; i < 5; i++) gfx->fillCircle(x - 32 + i * 10, SEA - 112 - i * 14, 4 + i * 3, blend(C565(112,116,132), v.sky[1], i / 5.0f));
    pass(tripPass[1], ART_ICE, 980 - (int)(k * 1520), SEA + 8, 176, .12f);
  } else if (to == 1) pass(tripPass[0], ART_ROCKS, 600 - (int)(k * 1200), SEA + 10, 184, .1f);
  else pass(tripPass[0], ART_TOWER, 600 - (int)((k - .2f) * 1120), SEA + 12, 132, .12f + .3f * storm);
  const float a = unit((k - .5f) / .46f);
  if (a > 0 && tripCoast.load(ART_COAST + to)) {
    const float e = 1 - (1 - a) * (1 - a);
    blitArt(tripCoast, 600 - (int)(368 * e), SEA + 2 + (int)(14 * e), 208 + (int)(288 * e), v.sky[3], (int)(158 * powf(1 - e, 1.2f)), night, true, t, 0);
  }
  if (to == 1) for (int s = 0; s < 2; s++) {           // Tourb'Iles
    const int x = 600 + s * 300 - (int)(t * 1120 / 6.5f), y = s ? 372 : 412;
    if (x < -60 || x > 526) continue;
    for (int i = 0; i < 5; i++) for (int g = 0; g < 230; g += 6) {
      const float r = 44 - i * 8, ang = (t * 260 + i * 50 + g) * .0174533f;
      gfx->fillRect(x + (int)(r * cosf(ang)), y + (int)(r * .38f * sinf(ang)), 4, 3, i & 1 ? C565(255,214,190) : C565(40,36,86));
    }
  }
  if (to == 2 && storm < .3f) {                        // une grande ombre sous l'eau
    const int x = -120 + (int)((k - .45f) * 840); const uint16_t c = blend(v.sea[3], C565(8,40,80), .5f);
    for (int dy = -15; dy <= 15; dy++) { const int half = (int)(60 * sqrtf(1 - dy * dy / 256.0f)); gfx->fillRect(x - half, 408 + dy, half * 2, 1, c); }
    for (int i = 0; i < 28; i++) gfx->fillRect(x - 84 + i, 408 - (28 - i) * 16 / 28, 1, (28 - i) * 32 / 28, c);
  }
  // Le bateau : houle, roulis, fumee et ecume.
  const float amp = 3.2f + 7.2f * storm;
  const int bx = 104 + (int)(12 * sinf(t * .9f) - 92 * (1 - unit(k / .12f))), by = 224 + (int)(amp * sinf(t * 2.6f));
  const int bh = tripBoat.load(ART_BOAT) ? tripBoat.h * 252 / tripBoat.w : 100, line = by + bh - 7;
  blitArt(tripBoat, bx + 126, by + bh, 252, 0, 0, night, false, t, tanf(-(1.4f + 4 * storm) * .0174533f * sinf(t * 2.6f + 1)));
  for (int i = 0; i < 5; i++) { const float u = fmodf(t * .9f + i / 5.0f, 1); gfx->fillCircle(bx + 108 - (int)(u * 88), by + 14 - (int)(u * 48), 4 + (int)(u * 12), blend(C565(250,250,250), v.sky[1], .25f + u * .5f)); }
  for (int i = 0; i < 32; i++) { const int h = 5 + (int)(3 * sinf(t * 9 + i * 1.3f)); gfx->fillRect(bx - 52 + i * 94 / 10, line + 3 - h / 2 + (i < 6 ? 2 : 0), 10, 2 + h / 2, blend(UI_WHITE, v.foam, .3f)); }
  gfx->fillRect(bx + 12, line + 8, 228, 4, blend(v.sea[2], C565(10,16,40), .35f));
  for (int i = 0; i < 6; i++) { const float u = fmodf(t * 2 + i / 6.0f, 1); gfx->fillRect(bx + 240 + (int)(u * 20), line - 4 - (int)(sinf(u * 3.1f) * 18), 5, 5, UI_WHITE); }
  if (to == 0) for (int i = 0; i < 3; i++) {           // mouettes
    const int x = (int)slip(t * 34 + i * 140, 580) - 40, y = 88 + i * 26 + (int)(8 * sinf(t * 2 + i)), w = (int)(6 * sinf(t * 8 + i));
    for (int q = 0; q < 3; q++) { gfx->drawLine(x - 14, y - w + q, x, y + q, UI_WHITE); gfx->drawLine(x, y + q, x + 14, y - w + q, UI_WHITE); }
  }
  if (to == 1) for (int i = 0; i < 26; i++) {          // feuilles d'erable
    const uint32_t h = tripHash(i + 90); const float s = .7f + (h >> 20) % 90 / 100.0f;
    static const uint16_t LEAF[3] = { C565(236,110,48), C565(250,176,66), C565(204,58,60) };
    const int x = (int)slip(h % 520 - t * 92 * s, 524) - 28, y = (int)slip((h >> 9) % 466 + t * 34 * s + 12 * sinf(t * 3 + i), 466);
    gfx->fillRect(x, y, 8, 4, LEAF[i % 3]); gfx->fillRect(x + 2, y - 2, 4, 8, LEAF[i % 3]);
  }
  for (int i = 0, n = (int)(90 * storm); i < n; i++) { // pluie
    const uint32_t h = tripHash(i + 300); const int x = (int)slip(h % 600 - t * 180, 600) - 40, y = (int)slip((h >> 10) % 466 + t * 660, 466);
    gfx->drawLine(x, y, x - 6, y + 16, C565(170,190,220)); gfx->drawLine(x + 1, y, x - 5, y + 16, C565(170,190,220));
  }
  if (k < .3f) {
    char s[32]; snprintf(s, sizeof(s), tr6("RUMBO A %s","SAILING TO %s","CAP SUR %s","KURS AUF %s","ROTTA PER %s","RUMO A %s"), REGION_NAME[to]);
    regionBanner(s, C565(0x2c,0x34,0x54), 46, 2);
  }
}

static void endTrip() {
  freeTripArt();
  pet.setRegion(tripTo);
  regionPage = 0; biomeDirty = true;
  sfxPlay(SFX_EXPEDITION_FOUND);
}
// Appele par la boucle : fait avancer le port et la traversee.
void tickRegions(uint32_t now) {
  if (!biomeSelectOpen) { regionTouched = 0; if (regionPage) { regionPage = 0; freeTripArt(); } return; }
  if (!regionTouched) regionTouched = now;
  // Carte ou port oublie : retour a l'accueil, qui peut alors eteindre l'ecran.
  if (!biomeSearchUntil && regionPage != 2 && (int32_t)(now - regionTouched) > 90000L) {
    regionPage = 0; freeTripArt(); biomeSelectOpen = false; markUiDirty(); return;
  }
  if (biomeSearchUntil || !regionPage) return;
  static uint32_t last = 0;
  // tripStart peut etre plus recent que `now`, lu en debut de boucle : ecart signe.
  if (regionPage == 2 && (int32_t)(now - tripStart) >= (int32_t)TRIP_MS[tripTo]) { endTrip(); return; }
  if (regionPage == 2 || now - last >= 120UL) { last = now; biomeDirty = true; }
}
bool regionAnimating() { return biomeSelectOpen && regionPage != 0; }

void renderBiomeSelection() {
  biomeDirty = false;
  if (biomeSearchUntil) {
    drawRegionSearch(pet.region, biomeSelected);
    const uint8_t pulse = (millis() / 260) % 4;
    static constexpr int16_t radarRadius[4] = {32,58,87,116};
    constexpr int16_t radarSpan = radarRadius[3];
    for (uint8_t i = 0; i < 4; i++) {
      gfx->drawCircle(CX,CY,radarRadius[i]+1,C565(0x08,0x12,0x20));
      gfx->drawCircle(CX,CY,radarRadius[i],(i==pulse)?UI_WHITE:C565(0x61,0xda,0xf2));
      if (i==pulse) { gfx->drawCircle(CX,CY,radarRadius[i]-1,UI_WHITE); gfx->drawCircle(CX,CY,radarRadius[i]-2,UI_WHITE); }
    }
    gfx->drawFastHLine(CX-radarSpan,CY+1,radarSpan*2,C565(0x08,0x12,0x20));
    gfx->drawFastVLine(CX+1,CY-radarSpan,radarSpan*2,C565(0x08,0x12,0x20));
    gfx->drawFastHLine(CX-radarSpan,CY,radarSpan*2,C565(0x61,0xda,0xf2));
    gfx->drawFastVLine(CX,CY-radarSpan,radarSpan*2,C565(0x61,0xda,0xf2));
    drawBiomeSearchLabels(biomeSearchText(),placeName(pet.region,biomeSelected),biomeSelected,(int32_t)(biomeSearchUntil-millis())<700);
  } else if (regionPage == 2) {
    const uint32_t gone = min(TRIP_MS[tripTo], (uint32_t)(millis() - tripStart));
    drawTrip(tripTo, gone / (float)TRIP_MS[tripTo], gone / 1000.0f);
  } else if (regionPage == 1) drawPort();
  else drawRegionMap(pet.region);
  gfx->flush();
}

void biomeTap(int16_t x, int16_t y) {
  if (!biomeSelectOpen || biomeSearchUntil) return;
  lockTouchBrief(); biomeDirty = true; regionTouched = millis();
  if (regionPage == 2) { if (millis() - tripStart > 700UL) endTrip(); return; }   // un toucher passe la traversee
  if (y >= 410 && x > CX - 90 && x < CX + 90) {
    sfxPlay(SFX_TAP);
    if (regionPage) { regionPage = 0; freeTripArt(); } else { biomeSelectOpen = false; markUiDirty(); }
    return;
  }
  if (regionPage == 1) {
    for (uint8_t i = 0; i < 2; i++) if (abs(x - PORT_X[i]) < 72 && y > 262 && y < 412) {
      tripTo = portChoice(i); freeTripArt(); regionPage = 2;
      sfxPlay(SFX_EXPEDITION_START);
      // Tout est lu avant le depart : aucune saccade en pleine mer.
      static const uint8_t SEEN[3] = { ART_MANOR, ART_ROCKS, ART_TOWER };
      tripBoat.load(ART_BOAT); tripPass[0].load(SEEN[tripTo]); if (tripTo == 0) tripPass[1].load(ART_ICE); tripCoast.load(ART_COAST + tripTo);
      tripStart = millis(); return;
    }
    return;
  }
  // La zone la plus proche du doigt : aucun recouvrement possible.
  int32_t nearest = 80L * 80L; uint8_t zone = 8;
  for (uint8_t i = 0; i < 8; i++) {
    const int32_t dx = x - ZONE_X[pet.region][i], dy = y - (ZONE_Y[pet.region][i] - 16), d = dx * dx + dy * dy;
    if (d < nearest) { nearest = d; zone = i; }
  }
  if (zone == PORT_ZONE) { regionPage = 1; sfxPlay(SFX_MENU); }
  else if (zone < 7) {
    biomeSelected = zone;
    biomeSearchDex = pickWildSpeciesInRegion(pet.region, zone, (uint32_t)random(0x7FFFFFFF));
    biomeSearchLevel = wildLevelFor(pet.level(), (uint8_t)random(100));
    biomeSearchUntil = millis() + 2400UL;
    sfxPlay(SFX_MENU);
  }
}
