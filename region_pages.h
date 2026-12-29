#pragma once
// Trois regions, sept lieux chacune : carte, port, traversee en bateau et
// decors de combat. Images 466x466 sur la microSD (tools/generate_region_art.py).

enum : uint8_t { ART_MAP = 0, ART_PORT = 3, ART_COAST = 6, ART_BOAT = 9, ART_MANOR, ART_ICE, ART_ROCKS, ART_TOWER, ART_LAND, ART_MINI = 35, ART_SKY = 38, ART_SEA = 43 };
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
static RegionArt regionBack, tripCoast, tripBoat, tripPass[2], tripSky[2], tripSea[2];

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
static void freeTripArt() { tripCoast.unload(); tripBoat.unload(); tripPass[0].unload(); tripPass[1].unload(); for (uint8_t i = 0; i < 2; i++) { tripSky[i].unload(); tripSea[i].unload(); } }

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

// Fondu rapide, sans division : les trois couleurs en un seul calcul. f : 0-32.
static inline uint32_t spread565(uint16_t c) { return (c | (uint32_t)c << 16) & 0x07E0F81Fu; }
static inline uint16_t fuse565(uint32_t a, uint32_t b, uint32_t f, uint32_t bias = 0x02008010u) { const uint32_t m = ((a * (32 - f) + b * f + bias) >> 5) & 0x07E0F81Fu; return m | m >> 16; }
#pragma GCC push_options
#pragma GCC optimize("O2")
// Melange un point deja dessine avec une couleur, force 0-16.
static inline void tripMix(int x, int y, int w, int h, uint16_t c, int force) {
  const int x1 = min(x + w, (int)LCD_WIDTH), y1 = min(y + h, (int)LCD_HEIGHT);
  if (force <= 0) return;
  const uint32_t ink = spread565(c), f = min(force, 16) * 2;
  for (y = max(y, 0); y < y1; y++) { uint16_t *p = gfx->getFramebuffer() + y * LCD_WIDTH; for (int q = max(x, 0); q < x1; q++) p[q] = fuse565(spread565(p[q]), ink, f, (q ^ y) & 1 ? 0x03E0F81Fu : 0);   /* arrondi alterne : aucune teinte ne derive */ }
}
// Bouffee douce : opaque au centre, fondue au bord.
static void tripPuff(int cx, int cy, int r, uint16_t c, int force) {
  if (force <= 0 || r < 2) return;
  for (int y = -r; y <= r; y++) { const int wide = (int)sqrtf(r * r - y * y); tripMix(cx - wide, cy + y, wide * 2, 1, c, (force + 1) / 2); if (abs(y) * 3 < r * 2) { const int in = (int)sqrtf(r * r * 4 / 9 - y * y); tripMix(cx - in, cy + y, in * 2, 1, c, (force + 1) / 2); } }
}
static constexpr int TRIP_SEA = 224, TRIP_SKY_W = 512;
// Images de la traversee. Vers Hoenn : l'orage, puis l'eclaircie.
static void loadTripViews(uint8_t to, bool night) {
  tripSky[0].load(ART_SKY + (to == 2 ? 2 : night ? 4 : to == 1 ? 0 : 1)); tripSea[0].load(ART_SEA + (to == 2 ? 1 : 0));
  if (to == 2) { tripSky[1].load(ART_SKY + (night ? 4 : 3)); tripSea[1].load(ART_SEA); }
}
// Eclairs : 0 rien, 1 plein eclat. Deux battements, puis le ciel s'eteint.
static float tripFlash(float t, uint32_t &seed) {
  static constexpr float GAP = 1.15f;
  seed = tripHash((uint32_t)(t / GAP) + 40); const float at = fmodf(t, GAP) - .12f - (seed >> 24) / 700.0f;
  if ((seed & 3) == 3 || at < 0 || at > .46f) return 0;
  return at < .07f ? 1 : at < .12f ? .35f : at < .2f ? .9f : .9f * (1 - (at - .2f) / .26f);
}
static void tripBolt(int x, int y, int foot, uint32_t seed, int width, float power) {
  float lean = ((int)(seed >> 6 & 31) - 15) / 22.0f, px = x;
  for (uint32_t n = 0; y < foot; n++) {
    const uint32_t h = tripHash(seed + n * 7); const int step = 7 + h % 9, jump = (int)(h >> 8 & 31) - 15;
    const float nx = px + lean * step + jump * .55f;
    for (int k = 0; k < step && y < foot; k++, y++) {
      const int q = (int)(px + (nx - px) * k / step);
      tripMix(q - width * 4, y, width * 8, 1, C565(0x88,0xa0,0xff), (int)(2.6f * power)); tripMix(q - width * 2, y, width * 4, 1, C565(0xb8,0xc8,0xff), (int)(6 * power));
      tripMix(q - width / 2, y, max(1, width), 1, UI_WHITE, (int)(16 * power));
    }
    px = nx;
    if (width > 1 && (h >> 16 & 7) < 2) tripBolt((int)px, y, min(foot, y + 26 + (int)(h >> 20 & 31)), h, 1, power * .75f);   // branche
  }
}
// Ciel et mer, a partir des images de la microSD et de l'heure du jeu.
static void drawTripViews(const TripLook &v, uint8_t to, float k, float t, float storm, bool night, float flash) {
  static uint16_t tone[2][256], sea[8][256];
  uint16_t *fb = gfx->getFramebuffer();
  const int mix = to == 2 ? (int)((1 - storm) * 32.99f) : 0, slide = (int)(k * (TRIP_SKY_W - LCD_WIDTH));
  const uint16_t cold = C565(0xc0,0xcc,0xff);
  if (!tripSky[0].px) for (int y = 0; y < TRIP_SEA + 8; y += 8) { const float q = y * 3.0f / TRIP_SEA; const int i = min(2, (int)q); gfx->fillRect(0, y, LCD_WIDTH, 8, blend(v.sky[i], v.sky[i + 1], q - i)); }
  else {
    for (uint8_t s = 0; s < 2; s++) if (tripSky[s].px) for (int i = 0; i < 256; i++) {
      uint16_t c = tripSky[s].pal[i]; if (night && to == 2 && !s) c = lerp565(c, C565(0x08,0x0c,0x28), 6, 16);
      tone[s][i] = flash > 0 && !s ? lerp565(c, cold, (int)(flash * 7), 16) : c;
    }
    for (int y = 0; y < TRIP_SEA + 6; y++) {
      const uint8_t *a = tripSky[0].px + y * TRIP_SKY_W + slide, *b = mix && tripSky[1].px ? tripSky[1].px + y * TRIP_SKY_W + slide : nullptr;
      uint16_t *out = fb + y * LCD_WIDTH;
      if (!b) for (int x = 0; x < LCD_WIDTH; x++) out[x] = tone[0][a[x]];
      else if (mix >= 32) for (int x = 0; x < LCD_WIDTH; x++) out[x] = tone[1][b[x]];
      else for (int x = 0; x < LCD_WIDTH; x++) out[x] = fuse565(spread565(tone[0][a[x]]), spread565(tone[1][b[x]]), mix);
    }
  }
  const RegionArt &wave = tripSea[to == 2 && mix >= 16 && tripSea[1].px ? 1 : 0];
  if (!wave.px) { for (int y = TRIP_SEA; y < LCD_HEIGHT; y += 6) { const float q = (y - TRIP_SEA) * 3.0f / (LCD_HEIGHT - TRIP_SEA); const int i = min(2, (int)q); gfx->fillRect(0, y, LCD_WIDTH, 6, blend(v.sea[i], v.sea[i + 1], q - i)); } return; }
  // La houle du dessin prend les couleurs du voyage ; au loin elle se perd dans le ciel.
  const uint16_t RAMP[5] = { v.sea[3], v.sea[2], v.sea[1], v.sea[0], v.foam };
  const uint16_t far = blend(v.sky[3], v.sea[0], .45f);
  for (int i = 0; i < 256; i++) {
    const uint16_t c = wave.pal[i]; const int light = min(255, ((c >> 11) * 5 + (c >> 5 & 63) * 5 + (c & 31) * 3) * 255 / 500 * (storm > .5f ? 5 : 4) / 4), at = light * 4 / 256;
    uint16_t made = lerp565(RAMP[at], RAMP[at + 1], light * 4 - at * 256, 256);
    if (!night) made = lerp565(made, c, to == 1 ? 3 : 7, 16);
    if (flash > 0) made = lerp565(made, cold, (int)(flash * 4), 16);
    for (uint8_t d = 0; d < 8; d++) sea[d][i] = lerp565(made, far, max(0, 11 - d * 3), 16);
  }
  const float swell = 1.6f + storm * 3.2f;
  for (int y = TRIP_SEA; y < LCD_HEIGHT; y++) {
    const int r = y - TRIP_SEA; const float depth = r / 242.0f;
    const int row = max(0, min(249, r + (int)(swell * (.4f + depth * 1.8f) * sinf(t * (2.1f + storm) - r * .045f))));
    const uint32_t shift = (uint32_t)(int32_t)(t * (16 + 210 * depth * sqrtf(depth)) + 3 * depth * swell * sinf(t * 1.7f + r * .06f) + 5120);
    const uint8_t *src = wave.px + row * 512; const uint16_t *pal = sea[min(7, r / 9)]; uint16_t *out = fb + y * LCD_WIDTH;
    for (int x = 0; x < LCD_WIDTH; x++) out[x] = pal[src[(x + shift) & 511]];
  }
  // L'astre se reflete : une colonne de paillettes qui s'elargit vers nous.
  if (storm > .4f) return;
  const int lamp = (night ? 164 : to == 1 ? 256 : to == 0 ? 381 : 118) - slide; const float shine = 1 - storm * 2.5f;
  const uint16_t gold = night ? C565(0xd8,0xe4,0xff) : to == 1 ? C565(0xff,0xe0,0x90) : C565(0xff,0xfa,0xd8);
  for (int i = 0; i < 74; i++) {
    const uint32_t cycle = (uint32_t)(t * 3 + i * .37f), h = tripHash(cycle * 101 + i); const float life = fmodf(t * 3 + i * .37f, 1), q = (i + .5f) / 74;
    const int y = TRIP_SEA + 3 + (int)(q * q * 226), spread = 10 + (int)(q * 74), w = 5 + (int)(q * 30) + (h >> 20) % 9, x = lamp + (int)(h % (spread * 2)) - spread;
    const int force = (int)(13 * shine * sinf(life * 3.1416f) * (1 - q * .45f));
    tripMix(x - w / 2, y, w, 1 + (int)(q * 2.5f), gold, force); tripMix(x - w / 4, y - 1, w / 2, 1, gold, force / 2);
  }
}
// k : 0 au depart, 1 a l'arrivee. t : secondes ecoulees.
static void drawTrip(uint8_t to, float k, float t) {
  static constexpr int SEA = TRIP_SEA;
  const bool night = isNightHour();
  const float storm = to == 2 ? 1 - unit((k - .36f) / .14f) : 0;
  TripLook v = TRIP_LOOK[night && to == 1 ? 0 : to];   // de nuit, la mer du soir redevient bleue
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
  uint32_t bolt = 0; const float flash = storm > .55f ? tripFlash(t, bolt) : 0;
  drawTripViews(v, to, k, t, storm, night, flash);
  if (flash > .3f) tripBolt(70 + bolt % 330, 46 + (int)(bolt >> 12) % 40, SEA + 2, bolt, 3, flash);
  auto pass = [&](RegionArt &art, uint8_t index, int x, int base, int width, float haze) {
    if (x > -width / 2 && x < LCD_WIDTH + width / 2 && art.load(index)) blitArt(art, x, base, width, v.sky[3], (int)(haze * 256), night, true, t, 0);
  };
  if (to == 0) {
    const int x = 600 - (int)(k * 1280);
    pass(tripPass[0], ART_MANOR, x, SEA + 10, 192, .1f);
    for (int i = 0; i < 6; i++) { const float u = fmodf(t * .22f + i / 6.0f, 1); tripPuff(x - 32 + (int)(u * 58), SEA - 108 - (int)(u * 66), 5 + (int)(u * 13), C565(112,116,132), (int)(11 * (1 - u))); }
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
    for (int dy = -17; dy <= 17; dy++) { const int half = (int)(46 * sqrtf(1 - dy * dy / 306.0f)); tripMix(x - half, y + dy, half * 2, 1, C565(24,22,70), 6 - abs(dy) / 5); tripMix(x - half / 2, y + dy, half, 1, C565(12,10,44), 5 - abs(dy) / 4); }
    for (int i = 0; i < 4; i++) for (int g = 0; g < 200; g += 4) {   // bras d'ecume qui s'effilent vers le centre
      const float r = 48 * (1 - g / 260.0f), ang = t * 4.2f + i * 1.5708f + g * .021f;
      tripMix(x + (int)(r * cosf(ang)), y + (int)(r * .38f * sinf(ang)), 5 - g / 60, 2, C565(255,224,206), 13 - g / 18);
    }
  }
  if (to == 2 && storm < .3f) {                        // une grande ombre sous l'eau
    const int x = -120 + (int)((k - .45f) * 840); const uint16_t deep = C565(6,30,66);
    for (int dy = -15; dy <= 15; dy++) { const int half = (int)(60 * sqrtf(1 - dy * dy / 256.0f)), sway = (int)(2 * sinf(t * 3 + dy * .4f)); tripMix(x - half + sway, 408 + dy, half * 2, 1, deep, 7); tripMix(x - half * 3 / 4 + sway, 408 + dy, half * 3 / 2, 1, deep, 4); }
    const float tail = sinf(t * 5) * 7;
    for (int i = 0; i < 30; i++) { const int hh = 2 + (30 - i) * 26 / 30; tripMix(x - 86 + i, 408 - hh / 2 + (int)(tail * (30 - i) / 30), 1, hh, deep, 9); }
  }
  // Le bateau : houle, roulis, fumee et ecume.
  const float amp = 3.2f + 7.2f * storm;
  const int bx = 104 + (int)(12 * sinf(t * .9f) - 92 * (1 - unit(k / .12f))), by = 224 + (int)(amp * sinf(t * 2.6f));
  const int bh = tripBoat.load(ART_BOAT) ? tripBoat.h * 252 / tripBoat.w : 100, line = by + bh - 7;
  blitArt(tripBoat, bx + 126, by + bh, 252, 0, 0, night, false, t, tanf(-(1.4f + 4 * storm) * .0174533f * sinf(t * 2.6f + 1)));
  for (int i = 0; i < 14; i++) {                       // fumee : beaucoup de petites bouffees qui se fondent
    const uint32_t h = tripHash(i + 820); const float u = fmodf(t * .55f + i / 14.0f, 1);
    tripPuff(bx + 108 - (int)(u * 104) + (int)(4 * sinf(t * 1.6f + i * 2)), by + 14 - (int)(sqrtf(u) * 44) + (int)(h % 7) - 3, 4 + (int)(u * 13) + (int)(h >> 9) % 3, night ? C565(120,132,176) : lerp565(C565(250,250,250), v.sky[2], (int)(u * 5), 16), (int)(8 * (1 - u) * (1 - u) + 1.5f));
  }
  // Ecume le long de la coque, sillage qui s'ouvre derriere et gerbe a l'etrave.
  const uint16_t froth = night ? C565(170,190,226) : UI_WHITE;
  tripMix(bx + 6, line + 5, 238, 9, C565(10,16,40), 6); tripMix(bx + 22, line + 14, 206, 5, C565(10,16,40), 3);
  for (int i = 0; i < 120; i++) { const float w = sinf(t * 7 + i * .55f) + sinf(t * 4.3f - i * .23f); const int h = 3 + (int)(1.6f * w + 1.6f); tripMix(bx + 2 + i * 2, line + 2 - h / 2, 2, h + 1, froth, 14); tripMix(bx + 2 + i * 2, line + 3 + h / 2, 2, 2, froth, 6); }
  for (int i = 0; i < 40; i++) { const uint32_t h = tripHash(i + 500); const float u = fmodf(t * (.55f + (h >> 24) / 700.0f) + i / 40.0f, 1); tripMix(bx + 4 - (int)(u * 120) - (int)(h % 16), line + 2 + (int)((h >> 8) % 7) + (int)(u * ((h >> 12) % 26)), 5 + (int)(u * 14), 2, froth, (int)(12 * (1 - u))); }
  for (int i = 0; i < 26; i++) { const uint32_t h = tripHash(i + 600); const float u = fmodf(t * 1.7f + i / 26.0f, 1); const int x = bx + 236 + (int)(u * (10 + h % 20)), y = line - (int)(sinf(u * 3.1f) * (8 + (h >> 8) % 16)) + (int)(u * 4), s = 2 + (h >> 14) % 3; tripMix(x, y, s, s, froth, (int)(15 * (1 - u * .7f))); }
  if (to == 0) for (int i = 0; i < 3; i++) {           // mouettes
    const int x = (int)slip(t * 34 + i * 140, 580) - 40, y = 88 + i * 26 + (int)(8 * sinf(t * 2 + i)), w = (int)(6 * sinf(t * 8 + i));
    for (int q = 0; q < 3; q++) { gfx->drawLine(x - 14, y - w + q, x, y + q, UI_WHITE); gfx->drawLine(x, y + q, x + 14, y - w + q, UI_WHITE); }
  }
  if (to == 1) for (int i = 0; i < 26; i++) {          // feuilles d'erable
    const uint32_t h = tripHash(i + 90); const float s = .7f + (h >> 20) % 90 / 100.0f;
    static const uint16_t LEAF[3] = { C565(236,110,48), C565(250,176,66), C565(204,58,60) };
    const int x = (int)slip(h % 520 - t * 92 * s, 524) - 28, y = (int)slip((h >> 9) % 466 + t * 34 * s + 12 * sinf(t * 3 + i), 466);
    static const uint8_t SHAPE[3][7] = { {0x08,0x1c,0x7f,0x3e,0x1c,0x36,0x08}, {0x18,0x3c,0x3e,0x7f,0x1e,0x0c,0x08}, {0x00,0x10,0x38,0x7e,0x3c,0x08,0x00} };
    const uint8_t *leaf = SHAPE[(int)(t * 5 + i) % 3]; const uint16_t c = night ? lerp565(LEAF[i % 3], C565(0x10,0x14,0x40), 7, 16) : LEAF[i % 3];
    for (int py = 0; py < 7; py++) for (int px = 0; px < 7; px++) if (leaf[py] >> px & 1) tripMix(x + px, y + py, 1, 1, px == py ? lerp565(c, UI_WHITE, 5, 16) : c, 15);
  }
  for (int i = 0, n = (int)(130 * storm); i < n; i++) { // pluie : fine au loin, longue devant, et ses impacts sur l'eau
    const uint32_t h = tripHash(i + 300); const int near = 1 + i % 3, x = (int)slip(h % 620 - t * (110 + near * 45), 620) - 40, y = (int)slip((h >> 10) % 486 + t * (430 + near * 130), 486) - 20;
    for (int q = 0; q < near * 7; q++) tripMix(x - q / 3, y + q, 1, 1, C565(200,214,240), 2 + near * 2 + q / 4);
    if (i % 3 == 0) { const float u = fmodf(t * 2.6f + i * .13f, 1); const uint32_t s = tripHash((uint32_t)(t * 2.6f + i * .13f) * 71 + i); const int w = 2 + (int)(u * 9); tripMix(s % 466 - w, SEA + 20 + (s >> 9) % 210, w * 2, 1, C565(200,214,240), (int)(8 * (1 - u))); }
  }
  if (k < .3f) {
    char s[32]; snprintf(s, sizeof(s), tr6("RUMBO A %s","SAILING TO %s","CAP SUR %s","KURS AUF %s","ROTTA PER %s","RUMO A %s"), REGION_NAME[to]);
    regionBanner(s, C565(0x2c,0x34,0x54), 46, 2);
  }
}

#pragma GCC pop_options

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
      tripBoat.load(ART_BOAT); loadTripViews(tripTo, isNightHour()); tripPass[0].load(SEEN[tripTo]); if (tripTo == 0) tripPass[1].load(ART_ICE); tripCoast.load(ART_COAST + tripTo);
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
