#pragma once
#include "mini_inflate.h"
#include "region_map.h"
// Habillage commun des pages de la fiche : bandeau a la couleur du Pokemon,
// cartes avec ombre, badges d'icones et jauges. Chaque couleur a sa version
// claire et sombre ; aucun texte d'information n'est plus petit que la taille 2
// sauf les libelles secondaires.

enum CardIcon : uint8_t { IC_STAR, IC_HEART, IC_FLAME, IC_BERRY, IC_CLOCK, IC_SWORD, IC_SHIELD, IC_BOLT,
                          IC_BALL, IC_SMILE, IC_LOCK, IC_CHECK, IC_GIFT, IC_FIST, IC_MEDAL, IC_BRUSH, IC_GRASS,
                          IC_GEAR, IC_BAG, IC_PAD, IC_BOOK, IC_NOTE, IC_MOON, IC_FRAME, IC_BOX, IC_GYM, IC_GLOBE, IC_LEAF, IC_TRASH, IC_HELP, IC_WARN, IC_FOOD, IC_RUN, IC_EYE,
                          // Variantes sans dessin monochrome : toujours un objet en couleur.
                          IC_CARE, IC_CATCH, IC_MEMO, IC_TYPE, IC_SHINY, IC_SNACK, IC_TONIC, IC_KIT, IC_TOKEN, IC_WILD, IC_COURIER, IC_ASLEEP, IC_WATER };
static const uint16_t CARD_ICONS[][12] = {
  {0x060,0x060,0x0F0,0x0F0,0xFFF,0x7FE,0x3FC,0x1F8,0x3FC,0x39C,0x70E,0x402},  // etoile
  {0x000,0x30C,0x79E,0xFFF,0xFFF,0xFFF,0x7FE,0x3FC,0x1F8,0x0F0,0x060,0x000},  // coeur
  {0x040,0x060,0x070,0x0F8,0x1F8,0x3FC,0x7FC,0x7BE,0x71E,0x71C,0x398,0x1F0},  // flamme
  {0x018,0x030,0x26C,0x1F8,0x3FC,0x7FE,0x6FE,0x6FE,0x7FE,0x3FC,0x1F8,0x0F0},  // baie
  {0x1F8,0x30C,0x606,0x463,0xC63,0xC63,0xC7B,0xC03,0x402,0x606,0x30C,0x1F8},  // horloge
  {0x007,0x00F,0x01E,0x03C,0x078,0x0F0,0x9E0,0xDC0,0x780,0x700,0xF80,0xCC0},  // epee
  {0xFFF,0xFFF,0xF9F,0xF9F,0xE07,0xF9F,0xF9F,0x79E,0x7FE,0x3FC,0x1F8,0x060},  // bouclier
  {0x03E,0x07C,0x0F8,0x1F0,0x3FE,0x7FC,0x0F8,0x1F0,0x1E0,0x380,0x300,0x400},  // eclair
  {0x1F8,0x3FC,0x7FE,0xFFF,0xF9F,0x0F0,0x8F1,0xC63,0xC03,0x606,0x39C,0x1F8},  // ball
  {0x1F8,0x7FE,0x7FE,0xF6F,0xF6F,0xFFF,0xDFB,0xCF3,0xE07,0x7FE,0x7FE,0x1F8},  // sourire
  {0x0F0,0x198,0x30C,0x30C,0x30C,0x7FE,0x7FE,0x79E,0x79E,0x7FE,0x7FE,0x000},  // cadenas
  {0x000,0x003,0x007,0x00E,0x01C,0xC38,0xE70,0x7E0,0x3C0,0x180,0x000,0x000},  // coche
  {0x198,0x264,0x3FC,0xFFF,0xF9F,0xF9F,0x000,0x79E,0x79E,0x79E,0x79E,0x79E},  // cadeau
  {0x000,0x1B0,0x6DA,0x6DA,0x7FE,0xFFE,0xFFE,0xFFE,0x7FE,0x3FC,0x3F8,0x3F8},  // poing
  {0xE07,0x70E,0x39C,0x1F8,0x1F8,0x3FC,0x39C,0x30C,0x39C,0x3FC,0x1F8,0x0F0},  // medaille
  {0x003,0x007,0x00E,0x01C,0x038,0x1F0,0x3E0,0x7E0,0x7C0,0xF80,0xF00,0xC00},  // pinceau
  {0x040,0x064,0x26C,0x36C,0x1F8,0x9F9,0xDFB,0x7FE,0x3FC,0x3FC,0x1F8,0x1F8},  // herbe
  {0x0F0,0x4F2,0x7FE,0x3FC,0xF0F,0xE07,0xE07,0xF0F,0x3FC,0x7FE,0x4F2,0x0F0},  // gear
  {0x0F0,0x108,0x3FC,0x7FE,0x7FE,0x70E,0x6F6,0x6F6,0x6F6,0x606,0x7FE,0x3FC},  // bag
  {0x000,0x060,0x020,0x3FC,0x7FE,0xDFB,0x8F3,0xDE7,0xFFF,0xF0F,0xE07,0x402},  // pad
  {0x000,0xE07,0xF9F,0xF9F,0xF9F,0xF9F,0xF9F,0xF9F,0xF9F,0x79E,0x198,0x060},  // book
  {0x03F,0x03F,0x033,0x033,0x033,0x033,0x033,0x3F3,0x7F3,0x7BE,0x33E,0x01C},  // note
  {0x0F0,0x3C0,0x780,0x700,0xF00,0xF00,0xF01,0xF83,0x7FE,0x7FE,0x3FC,0x0F0},  // moon
  {0xFFF,0x801,0xBFD,0xA05,0xAC5,0xAC5,0xA15,0xA7D,0xAFD,0xBFD,0x801,0xFFF},  // frame
  {0x000,0x7FE,0xFFF,0xFFF,0x000,0x7FE,0x79E,0x79E,0x7FE,0x7FE,0x7FE,0x000},  // box
  {0x060,0x1F8,0x7FE,0xFFF,0x000,0x6F6,0x6F6,0x696,0x696,0x696,0xFFF,0xFFF},  // gym
  {0x0F0,0x36C,0x462,0x492,0xFFF,0x891,0x891,0xFFF,0x492,0x462,0x36C,0x0F0},  // globe
  {0x00F,0x07F,0x1FF,0x3EF,0x7DF,0x7BE,0x77E,0x6FC,0x5F8,0x3E0,0x400,0x800},  // leaf
  {0x0F0,0x7FE,0x000,0x7FE,0x7FE,0x5B6,0x5B6,0x5B6,0x5B6,0x5B6,0x7FE,0x3FC},  // trash
  {0x1F8,0x3FC,0x70E,0x70E,0x00E,0x01C,0x078,0x070,0x060,0x000,0x070,0x070},  // help
  {0x060,0x0F0,0x0F0,0x1F8,0x198,0x39C,0x39C,0x79E,0x7FE,0xF9F,0xF9F,0xFFF},  // warn
  {0x1F8,0x3FC,0x7FE,0x6DE,0x7B6,0x7FE,0xFFF,0xADA,0x7FE,0x7FE,0x3FC,0x000},  // food
  {0x018,0x03C,0x018,0x1F0,0x374,0x07C,0x070,0x0F8,0x1CC,0xF0C,0x006,0x000},  // run
  {0x000,0x000,0x1F8,0x70E,0xCF3,0x999,0x999,0xCF3,0x70E,0x1F8,0x000,0x000},  // eye
};
static void cardIcon(int x, int y, uint8_t icon, uint8_t s, uint16_t c) {
  for (int r = 0; r < 12; r++) for (int b = 0; b < 12; b++)
    if (CARD_ICONS[icon][r] >> (11 - b) & 1) gfx->fillRect(x + b * s, y + r * s, s, s, c);
}

// ---- palette ----
// Couleur du Pokemon ravivee : les accents d'origine sont un peu ternes.
static uint16_t cardAccent() {
  // Oeuf ou premier demarrage : bleu neutre.
  if (pet.isEgg() || pet.speciesId < 1 || pet.speciesId > DEX_COUNT) return C565(0x4c,0x86,0xc4);
  const uint16_t a = DEX_TBL[pet.speciesId].accent;
  const int r = (a >> 11) << 3, g = (a >> 5 & 63) << 2, b = (a & 31) << 3, m = max(r, max(g, b)), low = min(r, min(g, b));
  // Gris et beiges : on les garde tels quels, sinon le texte blanc disparait.
  if (m < 1 || m >= 212 || low * 10 > m * 6) return a;
  return C565(r * 212 / m, g * 212 / m, b * 212 / m);
}
// Teinte de fond d'une couleur, lisible dans les deux modes.
static uint16_t cardTint(uint16_t c) { return lerp565(c, uiPanel(), darkMode ? 16 : 15, 18); }
// Fond derriere un Pokemon : teinte claire, ou bleu nuit neutre en sombre.
static uint16_t cardTile() { return darkMode ? C565(0x22,0x2d,0x48) : cardTint(cardAccent()); }
// Accent assez lumineux pour ressortir sur le bleu nuit.
static uint16_t cardGlow() {
  const uint16_t a = cardAccent();
  const int lum = ((a >> 11) * 8 * 3 + (a >> 5 & 63) * 4 * 6 + (a & 31) * 8) / 10;
  return lum < 120 ? lerp565(a, UI_WHITE, 4, 10) : lerp565(a, UI_WHITE, 1, 10);
}
static uint16_t cardShadow() { return darkMode ? C565(0x04,0x06,0x0c) : C565(0xd6,0xd0,0xba); }
static uint16_t cardSub() { return darkMode ? C565(0xa9,0xb4,0xcf) : C565(0x6a,0x68,0x74); }
static uint16_t cardTrack() { return darkMode ? C565(0x2c,0x36,0x50) : C565(0xe6,0xe1,0xd0); }
static uint16_t cardDeep(uint16_t c, int n) { return lerp565(c, darkMode ? C565(0x05,0x07,0x10) : C565(0x18,0x18,0x28), n, 10); }

static void cardText(const char *t, int x, int y, uint8_t s, uint16_t c) {
  gfx->setTextSize(s); gfx->setTextColor(c); gfx->setCursor(x, y); gfx->print(t);
}
static void cardTextC(const char *t, int cx, int y, uint8_t s, uint16_t c) { cardText(t, cx - (int)strlen(t) * 3 * s, y, s, c); }
static void cardTextR(const char *t, int rx, int y, uint8_t s, uint16_t c) { cardText(t, rx - (int)strlen(t) * 6 * s, y, s, c); }
static uint8_t cardFit(const char *t, int w, uint8_t big) {
  while (big > 1 && (int)strlen(t) * 6 * big > w) big--;
  return big;
}

static void cardPanel(int x, int y, int w, int h, uint16_t edge) {
  gfx->fillRoundRect(x, y + 4, w, h, 14, cardShadow());
  gfx->fillRoundRect(x, y, w, h, 14, uiPanel());
  gfx->drawRoundRect(x, y, w, h, 14, edge);
}
#include "card_items.h"
static uint16_t itemColor(char k, uint16_t c) {
  switch (k) {
    case 'K': return C565(0x20,0x1c,0x2c); case 'W': return UI_WHITE; case 'w': return C565(0xc8,0xc8,0xd4);
    case 'R': return C565(0xd8,0x30,0x38); case 'r': return C565(0xff,0x78,0x70); case 'B': return C565(0x30,0x78,0xc8);
    case 'b': return C565(0x80,0xd0,0xf4); case 'Y': return C565(0xfc,0xd0,0x40); case 'G': return C565(0x38,0x98,0x48);
    case 'g': return C565(0x90,0xd8,0x70); case 'O': return C565(0xe0,0x78,0x28); case 'o': return C565(0xfc,0xb4,0x54);
    case 'M': return C565(0xe0,0x40,0x78); case 'm': return C565(0xff,0x98,0xb8); case 'X': return C565(0xa8,0x28,0x58);
    case 'y': return C565(0xff,0xf0,0xa0); case 's': return C565(0x88,0x90,0xa4); case 'N': return C565(0x90,0x58,0x30);
    case 'v': return C565(0x58,0x34,0x90);
    case 'P': return C565(0x80,0x50,0xc0); case 'p': return C565(0xbc,0x94,0xf0); case 'D': return C565(0x2c,0x44,0x38);
    case '1': return c; case '2': return lerp565(c, UI_WHITE, 4, 10); case '3': return lerp565(c, C565(0x20,0x1c,0x2c), 3, 10);
    default: return UI_WHITE;
  }
}
static void cardItem(int cx, int cy, uint8_t item, uint8_t s, uint16_t c) {
  for (int r = 0; r < 16; r++) for (int b = 0; b < 16; b++) {
    const char k = CARD_ITEMS[item][r][b];
    if (k != '.') gfx->fillRect(cx - 8 * s + b * s, cy - 8 * s + r * s, s, s, itemColor(k, c));
  }
}
static int8_t cardItemFor(uint8_t icon) {
  switch (icon) {
    case IC_STAR: return IT_STAR;
    case IC_HEART: return IT_HEART;
    case IC_CARE: return IT_POTION;
    case IC_FLAME: return IT_FLAME;
    case IC_BERRY: return IT_BERRY;
    case IC_CLOCK: return IT_CLOCK;
    case IC_FIST: return IT_GLOVE;
    case IC_SHIELD: return IT_SHIELD;
    case IC_BOLT: return IT_BOLT;
    case IC_SWORD: return IT_SWORD;
    case IC_BRUSH: return IT_BUBBLES;
    case IC_SMILE: return IT_TOYBALL;
    case IC_FOOD: return IT_APPLE;
    case IC_BAG: return IT_BACKPACK;
    case IC_PAD: return IT_GAMEPAD;
    case IC_GEAR: return IT_GEAR;
    case IC_BOX: return IT_CRATE;
    case IC_NOTE: return IT_NOTE;
    case IC_MOON: return IT_MOON;
    case IC_FRAME: return IT_PAINTING;
    case IC_GLOBE: return IT_GLOBE;
    case IC_LEAF: return IT_LEAF;
    case IC_TRASH: return IT_TRASH;
    case IC_HELP: return IT_HELPBOOK;
    case IC_WARN: return IT_WARN;
    case IC_EYE: return IT_SCREEN;
    case IC_CATCH: return IT_NET;
    case IC_MEMO: return IT_SIMON;
    case IC_TYPE: return IT_TYPES;
    case IC_RUN: return IT_SHOE;
    case IC_WILD: return IT_GRASS;
    case IC_COURIER: return IT_GIFT;
    case IC_SNACK: return IT_SNACK;
    case IC_TONIC: return IT_TONIC;
    case IC_KIT: return IT_KIT;
    case IC_TOKEN: return IT_DISC;
    case IC_BOOK: return IT_DEX;
    case IC_SHINY: return IT_SHINYDEX;
    case IC_GYM: return IT_GYM;
    case IC_ASLEEP: return IT_MOONZ;
    case IC_WATER: return IT_WATER;
    default: return -1;
  }
}
// Dessine l'objet en couleur (ou la Ball) d'une icone ; faux s'il n'y en a pas.
static bool cardArt(int cx, int cy, int room, uint8_t icon, uint16_t c) {
  if (icon == IC_BALL) { const int s = room * 9 / 10; drawBattleCaughtBall(cx, cy, s, s + 1); return true; }
  if (room >= 28) switch (icon) {                // dessins detailles 28x28
    case IC_BOOK: drawSideIcon(SIDE_POKEDEX, cx, cy); return true;
    case IC_SHINY: drawSideIcon(SIDE_SHINYDEX, cx, cy); return true;
    case IC_GYM: drawSideIcon(SIDE_GYM, cx, cy); return true;
    case IC_GEAR: drawSideIcon(SIDE_GEAR, cx, cy); return true;
  }
  const int8_t item = cardItemFor(icon);
  if (item < 0) return false;
  cardItem(cx, cy, item, room >= 48 ? 3 : room >= 32 ? 2 : 1, c);
  return true;
}
static void cardBadge(int x, int y, int size, uint8_t icon, uint16_t c) {
  if (cardItemFor(icon) >= 0 || icon == IC_BALL) {
    gfx->fillRoundRect(x, y, size, size, 10, darkMode ? lerp565(c, C565(0x22,0x2d,0x48), 13, 18) : lerp565(c, UI_WHITE, 13, 18));
    cardArt(x + size / 2, y + size / 2, size - 2, icon, c);
    return;
  }
  gfx->fillRoundRect(x, y, size, size, 9, c);
  gfx->fillRoundRect(x + 3, y + 2, size - 6, 3, 1, lerp565(c, UI_WHITE, 4, 10));
  const uint8_t s = size >= 34 ? 2 : 1;
  cardIcon(x + (size - 12 * s) / 2, y + (size - 12 * s) / 2 + 1, icon, s, UI_WHITE);
}
static void cardGauge(int x, int y, int w, int h, int value, int maxValue, uint16_t c) {
  gfx->fillRoundRect(x, y, w, h, h / 2, cardTrack());
  int f = maxValue ? (int)((int32_t)w * (value > maxValue ? maxValue : value) / maxValue) : 0;
  if (value > 0 && f < h) f = h;
  if (f > 0) {
    gfx->fillRoundRect(x, y, f, h, h / 2, c);
    if (f > h && h >= 8) gfx->fillRoundRect(x + h / 2, y + 2, f - h, 2, 1, lerp565(c, UI_WHITE, 5, 10));
  }
}

// Bandeau bombe a la couleur du Pokemon, avec une Ball en filigrane.
static void cardHeader(const char *title, int depth) {
  // Clair : bandeau colore. Sombre : bleu nuit souligne d'un trait lumineux.
  const uint16_t top = darkMode ? uiPanel() : cardDeep(cardAccent(), 2), low = darkMode ? uiPanel2() : cardAccent();
  const uint16_t mark = darkMode ? lerp565(uiPanel2(), cardAccent(), 5, 18) : lerp565(low, UI_WHITE, 2, 12);
  for (int y = 0; y < depth + 16; y++) {
    int half = 233;
    if (y > depth) { float k = (y - depth) / 16.0f; half = (int)(233 * sqrtf(1.0f - k)); }
    gfx->drawFastHLine(233 - half, y, half * 2, lerp565(top, low, y, depth + 16));
  }
  if (darkMode) for (int x = 0; x < 466; x++) {
    const float k = (x - 233) / 233.0f;
    gfx->drawFastVLine(x, depth + (int)(16 * (1.0f - k * k)) - 1, 3, cardGlow());
  }
  // Ball en filigrane, coupee au bord du bandeau.
  for (int dy = -46; dy <= 46; dy++) for (int dx = -46; dx <= 46; dx++) {
    const int q = dx * dx + dy * dy, y = 44 + dy;
    const bool ring = (q <= 46 * 46 && q >= 39 * 39) || (q <= 16 * 16 && q >= 10 * 10) || (q > 16 * 16 && q < 39 * 39 && dy >= -3 && dy <= 3);
    if (ring && y >= 0 && y < depth - 2) gfx->drawPixel(368 + dx, y, mark);
  }
  if (title) {
    const uint8_t s = cardFit(title, 250, 3);
    cardTextC(title, CX + 2, 38 + (3 - s) * 4 + 2, s, (darkMode ? cardShadow() : cardDeep(cardAccent(), 6)));
    cardTextC(title, CX, 38 + (3 - s) * 4, s, UI_WHITE);
  }
}
static void cardDots(uint8_t page, uint8_t count) {
  int x = CX - (count - 1) * 7;
  for (uint8_t i = 0; i < count; i++, x += 14)
    if (i == page) gfx->fillRoundRect(x - 6, 413, 12, 7, 3, darkMode ? cardGlow() : cardAccent());
    else gfx->fillCircle(x, 416, 2, cardSub());
}
static void cardNav(bool arrows = true, const char *label = nullptr) {
  const uint16_t ink = uiInk();
  if (!label) label = T(S_LAN_BACK);
  if (arrows) {
  cardPanel(76, 360, 52, 42, cardTrack()); cardTextC("<", 103, 371, 3, ink);
  cardPanel(338, 360, 52, 42, cardTrack()); cardTextC(">", 365, 371, 3, ink);
  }
  if (darkMode) {
    cardPanel(136, 360, 194, 42, cardGlow());
    gfx->drawRoundRect(137, 361, 192, 40, 13, cardGlow());
    cardTextC(label, CX, 374, 2, cardGlow());
  } else {
    gfx->fillRoundRect(136, 364, 194, 42, 14, cardDeep(cardAccent(), 5));
    gfx->fillRoundRect(136, 360, 194, 42, 14, cardDeep(cardAccent(), 1));
    cardTextC(label, CX, 374, 2, UI_WHITE);
  }
}
static void cardTypeChip(int x, int y, uint8_t type) {
  const char *t = battleTypeName(type); const int w = strlen(t) * 6 + 18;
  gfx->fillRoundRect(x, y, w, 18, 9, UI_WHITE);
  gfx->fillRoundRect(x + 1, y + 1, w - 2, 16, 8, battleTypeColor(type));
  cardTextC(t, x + w / 2, y + 5, 1, uiContrastText(battleTypeColor(type)));
}
static void cardMini(int x, int y, int w, uint8_t icon, uint16_t c, const char *label, const char *value) {
  cardPanel(x, y, w, 52, cardTrack());
  cardBadge(x + 8, y + 8, 36, icon, c);
  cardText(label, x + 52, y + 10, 1, cardSub());
  cardText(value, x + 52, y + 25, cardFit(value, w - 58, 2), uiInk());
}
// Petite scene : ciel, sol et ombre sous le Pokemon.
static void cardStage(int x, int y, int w, int h) {
  const uint16_t a = cardAccent();
  gfx->fillRoundRect(x, y + 4, w, h, 18, cardShadow());
  gfx->fillRoundRect(x, y, w, h, 18, cardTile());
  gfx->fillRoundRect(x + 4, y + h / 2, w - 8, h / 2 - 4, 14, darkMode ? C565(0x2e,0x3c,0x5e) : lerp565(a, uiPanel(), 11, 18));
  gfx->drawRoundRect(x, y, w, h, 18, lerp565(a, uiPanel(), 6, 18));
}
static void cardGroundShadow(int cx, int y, int half) {
  const uint16_t c = darkMode ? C565(0x0a,0x0e,0x1a) : cardDeep(lerp565(cardAccent(), uiPanel(), 9, 18), 4);
  for (int r = -7; r <= 7; r++) { int k = (int)(half * sqrtf(1.0f - r * r / 64.0f)); gfx->drawFastHLine(cx - k, y + r, k * 2, c); }
}

// ---- pages ----
void renderCardProfile() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  cardHeader(nullptr, 84);
  char name[28]; snprintf(name, sizeof(name), "%s%s", pet.shiny ? "*" : "", pet.nick[0] ? pet.nick : dexName(pet.speciesId));
  const uint8_t s = cardFit(name, 216, 3); const int y = 30 + (3 - s) * 4;
  cardTextC(name, CX - 8 + 2, y + 2, s, (darkMode ? cardShadow() : cardDeep(cardAccent(), 6))); cardTextC(name, CX - 8, y, s, UI_WHITE);
  cardIcon(CX - 8 + (int)strlen(name) * 3 * s + 8, 34, IC_BRUSH, 1, UI_WHITE);  // toucher le nom : renommer
  const int w1 = strlen(battleTypeName(d.type1)) * 6 + 18;
  const int w2 = d.type2 ? strlen(battleTypeName(d.type2)) * 6 + 18 : 0;
  int x = CX - (w1 + (w2 ? w2 + 6 : 0)) / 2;
  cardTypeChip(x, 64, d.type1); if (w2) cardTypeChip(x + w1 + 6, 64, d.type2);

  cardStage(50, 112, 204, 172);
  cardGroundShadow(152, 236, 46);
  drawCollectionFrame(152, 194, 72, pet.collectionFrame);
  if (pmd.loaded) drawPmdAct(PMD_IDLE, 152, 238, millis(), true, false, 3);

  char v[24];
  snprintf(v, sizeof(v), T(S_LVL_FMT), pet.level()); cardMini(264, 112, 152, IC_STAR, C565(0xe8,0xa2,0x2c), T(S_PROGRESS), v);
  snprintf(v, sizeof(v), "%u/100", pet.bond);        cardMini(264, 172, 152, IC_HEART, C565(0xd8,0x4c,0x7c), T(S_VIN), v);
  snprintf(v, sizeof(v), "%u / %u", pet.streak, pet.bestStreak); cardMini(264, 232, 152, IC_FLAME, C565(0xe6,0x5c,0x30), tr6("RACHA / MAX","STREAK / BEST","SERIE / MAX","SERIE / MAX","SERIE / MAX","SERIE / MAX"), v);

  const uint16_t berryC = !pet.berryKnown ? C565(0x86,0x8c,0x9c) : pet.lovesBerry(0) ? C565(0xd8,0x40,0x44) : pet.lovesBerry(1) ? C565(0x3c,0x74,0xd0) : C565(0x44,0xa0,0x58);
  const char *berry = !pet.berryKnown ? T(S_BERRY_UNK) : pet.lovesBerry(0) ? T(S_BERRY_RED) : pet.lovesBerry(1) ? T(S_BERRY_BLUE) : T(S_BERRY_GREEN);
  cardMini(60, 296, 184, IC_BERRY, berryC, tr6("FAVORITA","FAVOURITE","PREFEREE","LIEBLING","PREFERITA","FAVORITA"), berry);
  snprintf(v, sizeof(v), pet.ageMinutes / 1440 == 1 ? tr6("%lu dia","%lu day","%lu jour","%lu Tag","%lu giorno","%lu dia") : tr6("%lu dias","%lu days","%lu jours","%lu Tage","%lu giorni","%lu dias"), (unsigned long)(pet.ageMinutes / 1440));
  cardMini(252, 296, 154, IC_CLOCK, C565(0x4c,0x86,0xc4), tr6("EDAD","AGE","AGE","ALTER","ETA","IDADE"), v);
}

static void cardStatRow(int y, uint8_t icon, const char *label, uint16_t value, uint16_t c) {
  cardPanel(52, y, 362, 41, cardTrack());
  cardBadge(59, y + 3, 34, icon, c);
  cardText(label, 104, y + 13, 2, uiInk());
  cardGauge(152, y + 14, 192, 13, value, 260, c);
  char n[8]; snprintf(n, sizeof(n), "%u", value); cardTextR(n, 402, y + 13, 2, uiInk());
}
static void cardButton(int y, const char *label, uint8_t icon, uint16_t c) {  // 96..370
  gfx->fillRoundRect(96, y + 4, 274, 38, 13, cardDeep(c, 5));
  gfx->fillRoundRect(96, y, 274, 38, 13, darkMode ? cardDeep(c, 2) : c);
  const int w = strlen(label) * 12 + 34, x = CX - w / 2;
  if (icon == IC_CHECK || !cardArt(x + 10, y + 18, 38, icon, c)) cardIcon(x, y + 7, icon <= IC_EYE ? icon : IC_GRASS, 2, UI_WHITE);
  cardText(label, x + 34, y + 12, 2, UI_WHITE);
}
void renderCardStats() {
  cardHeader(T(S_BATTLE), 74);
  cardStatRow(96, IC_FIST, T(S_STAT_ATK), pet.atkStat(), C565(0xe0,0x50,0x3c));
  cardStatRow(143, IC_SHIELD, T(S_STAT_DEF), pet.defStat(), C565(0x40,0x82,0xcc));
  cardStatRow(190, IC_BOLT, T(S_STAT_SPE), pet.speStat(), C565(0xe0,0x9c,0x24));
  char v[18];
  snprintf(v, sizeof(v), T(S_WL_FMT), pet.battleWins, pet.battleLosses); cardText(v, 58, 243, cardFit(v, 126, 2), cardSub());
  snprintf(v, sizeof(v), T(S_BSTREAK_FMT), pet.battleStreak); cardTextC(v, CX + 14, 243, cardFit(v, 112, 2), cardSub());
  snprintf(v, sizeof(v), T(S_BBEST_FMT), pet.bestBattleStreak); cardTextR(v, 408, 243, cardFit(v, 96, 2), cardSub());
  cardButton(266, T(S_WILD_BATTLE), IC_WILD, C565(0x3c,0x9c,0x60));
  cardButton(312, T(S_TRAIN_STR), IC_FIST, C565(0xdc,0x4c,0x3a));
}

void renderCardPersonality() {
  const PetPersonality p = pet.personality(); const uint16_t c = personalityColor(p);
  cardHeader(T(S_PERSONALITY), 74);
  cardPanel(50, 102, 366, 112, cardTrack());
  gfx->fillRoundRect(58, 110, 104, 96, 12, cardTile());
  cardGroundShadow(110, 194, 28);
  if (pmd.loaded) drawPmdAct(PMD_IDLE, 110, 196, millis(), true, false, 2);
  const char *n = T(personalityNameId(p)), *h = T(personalityHintId(p));
  cardText(n, 178, 128, cardFit(n, 226, 3), darkMode ? lerp565(c, UI_WHITE, 3, 10) : cardDeep(c, 3));
  gfx->fillRoundRect(178, 160, 40, 4, 2, c);
  cardText(h, 178, 176, cardFit(h, 226, 2), cardSub());

  cardPanel(50, 226, 366, 54, cardTrack());
  cardText(T(S_VIN), 66, 234, 1, cardSub());
  char v[12]; snprintf(v, sizeof(v), "%u/100", pet.bond); cardTextR(v, 402, 246, 2, uiInk());
  for (int i = 0; i < 10; i++) cardIcon(66 + i * 25, 248, IC_HEART, 2, pet.bond > i * 10 ? C565(0xdc,0x4c,0x80) : cardTrack());
  cardPanel(50, 290, 366, 54, cardTrack());
  cardText(T(S_BAR_JOY), 66, 298, 1, cardSub());
  snprintf(v, sizeof(v), "%u/100", pet.joy); cardTextR(v, 402, 310, 2, uiInk());
  cardGauge(66, 314, 238, 14, pet.joy, 100, C565(0xe8,0xa2,0x2c));
}

static uint8_t dailyGoalIcon(uint8_t t) {
  switch (t) {
    case DAILY_GOAL_CARE: return IC_CARE; case DAILY_GOAL_PLAY: return IC_SMILE; case DAILY_GOAL_BATTLE: return IC_SWORD;
    case DAILY_GOAL_CATCH: return IC_BALL; case DAILY_GOAL_FEED: return IC_FOOD; case DAILY_GOAL_MEMO: return IC_MEMO; case DAILY_GOAL_CLEAN: return IC_BRUSH;
    default: return IC_STAR;
  }
}
void drawDailyGoalRow(int y, uint8_t i) {
  const uint8_t type = pet.dailyGoalType[i], target = pet.dailyGoalTarget(type);
  const uint8_t progress = pet.dailyGoalProgress[i] > target ? target : pet.dailyGoalProgress[i];
  const bool done = pet.dailyGoalComplete(i);
  const uint16_t c = dailyGoalColor(type), ok = C565(0x40,0xa4,0x5c);
  cardPanel(48, y, 370, 58, done ? ok : cardTrack());
  if (done) gfx->fillRoundRect(49, y + 1, 368, 56, 13, cardTint(ok));
  cardBadge(57, y + 10, 38, dailyGoalIcon(type), c);
  const char *label = type == DAILY_GOAL_FEED ? tr6("ALIMENTAR","FEED","NOURRIR","FUETTERN","NUTRIRE","ALIMENTAR") : T(dailyGoalLabelId(type));
  cardText(label, 108, y + 12, 2, uiInk());
  if (done) { gfx->fillCircle(388, y + 21, 13, ok); cardIcon(382, y + 15, IC_CHECK, 1, UI_WHITE); cardTextR(T(S_DONE), 368, y + 12, 2, darkMode ? lerp565(ok, UI_WHITE, 4, 10) : cardDeep(ok, 3)); }
  else { char v[12]; snprintf(v, sizeof(v), "%u/%u", progress, target); cardTextR(v, 402, y + 12, 2, uiInk()); }
  cardGauge(108, y + 38, 294, 10, progress, target, done ? ok : c);
}
void renderCardDaily() {
  pet.ensureDailyGoals();
  cardHeader(T(S_DAILY), 78);
  cardTextC(T(dayPhaseTextId(currentDayPhase())), CX, 67, 2, UI_WHITE);
  const uint16_t gold = C565(0xe8,0xa2,0x2c);
  gfx->fillRoundRect(76, 99, 314, 30, 15, darkMode ? uiPanel() : cardTint(gold)); gfx->drawRoundRect(76, 99, 314, 30, 15, gold);
  if (!cardArt(100, 113, 34, IC_COURIER, gold)) cardIcon(92, 108, IC_GIFT, 1, darkMode ? gold : cardDeep(gold, 5));
  char v[40]; snprintf(v, sizeof(v), "%s  +1", T(dailyRewardLabelId(pet.dailyRewardItem())));
  cardTextC(v, CX + 8, 107, 2, uiInk());
  for (uint8_t i = 0; i < DAILY_GOAL_COUNT; i++) drawDailyGoalRow(136 + i * 69, i);
}

void renderCardMedals() {
  int got = 0; for (int i = 0; i < MED_COUNT; i++) if (pet.hasMedal(1 << i)) got++;
  char h[24]; snprintf(h, sizeof(h), T(S_MEDALS_FMT), got, MED_COUNT);
  cardHeader(h, 74);
  const uint16_t gold = C565(0xec,0xac,0x2c);
  for (int i = 0; i < MED_COUNT; i++) {
    const bool on = pet.hasMedal(1 << i); const int x = 40 + (i % 2) * 196, y = 102 + (i / 2) * 62;
    cardPanel(x, y, 190, 52, on ? gold : cardTrack());
    const int cx = x + 28, cy = y + 26;
    if (on) {
      gfx->fillCircle(cx, cy, 19, cardDeep(gold, 3)); gfx->fillCircle(cx, cy, 17, gold); gfx->fillCircle(cx, cy, 13, lerp565(gold, UI_WHITE, 4, 10));
      cardIcon(cx - 6, cy - 6, IC_STAR, 1, cardDeep(gold, 4));
    } else { gfx->fillCircle(cx, cy, 19, cardTrack()); cardIcon(cx - 6, cy - 6, IC_LOCK, 1, cardSub()); }
    // Libelle long : coupe sur deux lignes au dernier espace qui tient.
    char line[32]; snprintf(line, sizeof(line), "%s", medalDesc(i));
    const uint16_t ink = on ? uiInk() : cardSub();
    char *cut = nullptr;
    if ((int)strlen(line) * 12 > 134) for (char *q = line; *q; q++) if (*q == ' ' && (q - line) * 12 <= 134) cut = q;
    if (cut) { *cut = 0; cardText(line, x + 52, y + 9, 2, ink); cardText(cut + 1, x + 52, y + 28, cardFit(cut + 1, 134, 2), ink); }
    else { const uint8_t s = cardFit(line, 134, 2); cardText(line, x + 52, y + 26 - 4 * s, s, ink); }
  }
}

void renderCardProgress() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  const bool top = pet.level() >= MAX_LEVEL;
  const uint8_t into = top ? MINUTES_PER_LEVEL : pet.ageMinutes % MINUTES_PER_LEVEL;
  const uint16_t c = darkMode ? cardGlow() : cardAccent();
  cardHeader(T(S_PROGRESS), 74);
  // Anneau de niveau : il se remplit jusqu'au niveau suivant.
  const int cx = 134, cy = 184; const int lit = 60 * into / MINUTES_PER_LEVEL;
  gfx->fillCircle(cx, cy + 4, 76, cardShadow()); gfx->fillCircle(cx, cy, 76, uiPanel());
  for (int i = 0; i < 60; i++) {
    const float a = i * (float)PI / 30.0f - (float)PI / 2.0f;
    gfx->fillCircle(cx + (int)roundf(cosf(a) * 64), cy + (int)roundf(sinf(a) * 64), i < lit ? 6 : 3, i < lit ? c : cardTrack());
  }
  char v[34]; cardTextC(tr6("NIVEL","LEVEL","NIVEAU","LEVEL","LIVELLO","NIVEL"), cx, cy - 34, 1, cardSub());
  snprintf(v, sizeof(v), "%u", pet.level()); cardTextC(v, cx, cy - 18, 5, uiInk());
  cardPanel(224, 118, 188, 60, cardTrack()); cardBadge(232, 129, 38, IC_CLOCK, C565(0x4c,0x86,0xc4));
  cardText(tr6("SIGUIENTE NIVEL","NEXT LEVEL","NIVEAU SUIVANT","NAECHSTES LEVEL","PROSSIMO LIVELLO","PROXIMO NIVEL"), 280, 130, 1, cardSub());
  if (top) snprintf(v, sizeof(v), "MAX"); else snprintf(v, sizeof(v), "%u min", MINUTES_PER_LEVEL - into);
  cardText(v, 280, 148, 2, uiInk());
  cardPanel(224, 190, 188, 60, cardTrack()); cardBadge(232, 201, 38, IC_HEART, C565(0xd8,0x4c,0x7c));
  cardText(T(S_VIN), 280, 202, 1, cardSub()); snprintf(v, sizeof(v), "%u/100", pet.bond); cardText(v, 280, 220, 2, uiInk());

  // Evolution : forme actuelle -> silhouette de la suivante.
  cardPanel(58, 272, 350, 76, cardTrack());
  const uint8_t *me = (pet.shiny ? shinyThumbs : thumbs).get(pet.speciesId);
  gfx->fillRoundRect(64, 280, 58, 60, 10, cardTile()); drawMiniature(me, 93, 310, 54, 2, false);
  if (d.evolvesTo) {
    gfx->fillRoundRect(344, 280, 58, 60, 10, cardTile());
    if (pet.speciesId == DEX_EEVEE) cardTextC("?", 374, 296, 4, uiInk());  // forme au choix du joueur
    else drawMiniature(thumbs.get(d.evolvesTo), 373, 310, 54, 2, !pet.isRegistered(d.evolvesTo));
  }
  const int tx = d.evolvesTo ? CX : 262, tw = d.evolvesTo ? 218 : 270;
  cardTextC(T(S_EVO_LABEL), tx, 286, 1, cardSub());
  uint16_t ec = uiInk();
  if (!d.evolvesTo) snprintf(v, sizeof(v), "%s", T(S_FINAL_FORM));
  else if (pet.level() >= d.evolveLevel) { snprintf(v, sizeof(v), "%s", T(S_EVO_READY)); ec = C565(0x40,0xa4,0x5c); }
  else snprintf(v, sizeof(v), T(S_EVO_IN_FMT), d.evolveLevel - pet.level());
  const uint8_t es = cardFit(v, tw, 2); cardTextC(v, tx, 302 + (2 - es) * 4, es, ec);
  if (d.evolvesTo) {
    const int gw = 176; cardGauge(CX - gw / 2, 326, gw, 9, pet.level(), d.evolveLevel, c);
  }
}

// ---- combat : fiches de vie et boutons d'action ----
void battlePanel(const char *name, uint8_t level, uint8_t sex, uint8_t type, bool shiny, int x, int y, int w, uint16_t hp, uint16_t maxHp) {
  if (!maxHp) maxHp = 1;
  if (hp > maxHp) hp = maxHp;
  const uint16_t edge = battleTypeColor(type);
  cardPanel(x, y, w, 58, edge);
  gfx->drawRoundRect(x + 1, y + 1, w - 2, 56, 12, edge);
  cardText(name, x + 13, y + 9, cardFit(name, w - 44, 2), shiny ? C565(0xe8,0xa2,0x2c) : uiInk());
  drawBattleSex(sex, x + w - 22, y + 16);
  cardGauge(x + 12, y + 29, w - 24, 10, hp, maxHp, hp * 2 > maxHp ? UI_BAR_OK : hp * 4 > maxHp ? C565(0xf0,0xb0,0x30) : C565(0xe8,0x40,0x38));
  char v[16];
  snprintf(v, sizeof(v), T(S_LVL_FMT), (unsigned)level); cardText(v, x + 13, y + 44, 1, cardSub());
  snprintf(v, sizeof(v), "%u/%u", (unsigned)hp, (unsigned)maxHp); cardTextR(v, x + w - 13, y + 44, 1, uiInk());
}
// Barre compacte, quand deux adversaires partagent l'ecran.
// `turn` : c'est son tour, contour epais et fleche.
void battlePanelSmall(const char *name, uint8_t type, int x, int y, int w, uint16_t hp, uint16_t maxHp, bool turn, bool shiny) {
  if (!maxHp) maxHp = 1;
  const uint16_t edge = turn && hp ? battleTypeColor(type) : cardTrack();
  gfx->fillRoundRect(x, y + 3, w, 36, 12, cardShadow()); gfx->fillRoundRect(x, y, w, 36, 12, uiPanel());
  for (int i = 0; i < (turn && hp ? 3 : 1); i++) gfx->drawRoundRect(x + i, y + i, w - 2 * i, 36 - 2 * i, 12 - i, edge);
  if (turn && hp) { gfx->fillTriangle(x - 17, y + 4, x - 17, y + 32, x - 1, y + 18, UI_WHITE); gfx->fillTriangle(x - 15, y + 8, x - 15, y + 28, x - 4, y + 18, C565(0xe8,0x40,0x38)); }
  cardText(name, x + 12, y + 6, cardFit(name, w - 72, 2), !hp ? cardSub() : shiny ? C565(0xe8,0xa2,0x2c) : uiInk());
  char v[16]; if (hp) snprintf(v, sizeof(v), "%u/%u", (unsigned)hp, (unsigned)maxHp); else snprintf(v, sizeof(v), "K.O.");
  cardTextR(v, x + w - 12, y + 10, 1, hp ? uiInk() : cardSub());
  cardGauge(x + 12, y + 24, w - 24, 7, hp, maxHp, hp * 2 > maxHp ? UI_BAR_OK : hp * 4 > maxHp ? C565(0xf0,0xb0,0x30) : C565(0xe8,0x40,0x38));
}
static void battleKey(int x, int y, int w, int h, const char *label, uint16_t c, const char *sub = nullptr) {
  gfx->fillRoundRect(x, y + 4, w, h - 4, 14, cardDeep(c, 5));
  gfx->fillRoundRect(x, y, w, h - 4, 14, c);
  gfx->fillRoundRect(x + 10, y + 3, w - 20, 3, 1, lerp565(c, UI_WHITE, 5, 10));
  if (sub) { cardTextC(label, x + w / 2, y + 13, cardFit(label, w - 8, 2), UI_WHITE); cardTextC(sub, x + w / 2, y + 36, 2, lerp565(c, UI_WHITE, 13, 18)); return; }
  cardTextC(label, x + w / 2, y + h / 2 - 9, cardFit(label, w - 12, 2), UI_WHITE);
}
void battleKeys(bool attacks, uint8_t rests) {
  gfx->fillRect(0, 320, 466, 146, darkMode ? uiBg() : C565(0xf2,0xec,0xdc));
  gfx->fillRect(0, 317, 466, 4, darkMode ? cardGlow() : C565(0x24,0x28,0x3c));
  const uint16_t red = C565(0xd8,0x48,0x40), blue = C565(0x34,0x78,0xc4), amber = C565(0xd8,0x8a,0x20);
  if (attacks) {
    battleKey(68, 344, 104, 64, T(S_QUICK_ATTACK), blue, "85%");
    battleKey(181, 344, 104, 64, T(S_NORMAL_ATTACK), red, "100%");
    battleKey(294, 344, 104, 64, T(S_HEAVY_ATTACK), amber, "125%");
    return;
  }
  char rest[18]; snprintf(rest, sizeof(rest), "%s %u", T(S_REST), rests);
  battleKey(68, 330, 158, 50, T(S_ATTACK), red);
  battleKey(240, 330, 158, 50, T(S_DODGE), blue);
  battleKey(92, 383, 134, 50, rest, amber);
  battleKey(240, 383, 134, 50, T(S_RUN_BATTLE), C565(0x66,0x70,0x88));
}

// Couleurs de chaque Ball : bandeau puis lisere.
static uint16_t ballTone(uint8_t ball) {
  return ball == 0 ? C565(0xd6,0x40,0x3c) : ball == 1 ? C565(0x2c,0x70,0xc8) : ball == 2 ? C565(0x34,0x36,0x42) : C565(0x74,0x3c,0xae);
}
static uint16_t ballTrim(uint8_t ball) {
  return ball == 0 ? C565(0xff,0xff,0xff) : ball == 1 ? C565(0xf0,0x58,0x50) : ball == 2 ? C565(0xf6,0xc6,0x34) : C565(0xf0,0x78,0xc0);
}
// Bandeau de titre sur toute la largeur, suivi de la zone des boutons.
static void battleRibbon(const char *title, uint16_t tone, uint16_t trim, int y, int h) {
  gfx->fillRect(0, y, 466, h, tone);
  gfx->fillRect(0, y, 466, 3, trim);
  gfx->fillRect(0, y + h - 3, 466, 3, cardDeep(tone, 5));
  const uint8_t s = cardFit(title, 280, 3);
  const int ty = y + (h - 8 * s) / 2 + 1;
  cardTextC(title, CX + 2, ty + 2, s, cardDeep(tone, 6));
  cardTextC(title, CX, ty, s, UI_WHITE);
}
static void battleSheet() { gfx->fillRect(0, 336, 466, 130, darkMode ? uiBg() : C565(0xf2,0xec,0xdc)); }
// Resultat du combat et de la capture : victoire doree, defaite ardoise,
// capture aux couleurs de la Ball lancee.
void drawBattleResult() {
  const uint16_t gold = C565(0xd2,0x92,0x1c), slate = C565(0x58,0x64,0x80), green = C565(0x34,0x96,0x58);
  const bool thrown = battleCatchTried && battleCatchAnimPhase;
  const bool flying = battleCatchAnimPhase == 1 || battleCatchAnimPhase == 2;
  const bool won = battleTurn.playerWon;
  char line[48]; line[0] = 0;
  uint16_t lineColor = uiInk();
  battleSheet();
  if (thrown) {
    const uint8_t b = battleBallUsed < 4 ? battleBallUsed : 0;
    const bool ok = battleCatchSuccess && !flying;
    const bool lost = !battleCatchSuccess && !flying;
    const char *title = flying ? captureBallName(b) : ok ? T(S_CAUGHT_OK) : tr6("SE ESCAPO!","IT ESCAPED!","ECHAPPE !","ENTKOMMEN!","SCAPPATO!","ESCAPOU!");
    battleRibbon(title, lost ? slate : ballTone(b), ballTrim(b), 296, 44);
    const int half = (int)strlen(title) * 3 * cardFit(title, 280, 3);
    drawBonusBall(CX - half - 30, 318, b, 34, 36);
    if (!flying) drawBonusBall(CX + half + 30, 318, b, 34, 36);
    if (flying) {
      // Un point s'allume a chaque secousse de la Ball.
      const uint32_t e = millis() - battleCatchAnimStart;
      const int lit = e < 650UL ? 0 : min(3, 1 + (int)((e - 650UL) / 1000UL));
      for (int i = 0; i < 3; i++) {
        gfx->fillCircle(CX - 38 + i * 38, 384, 11, i < lit ? (b == 2 ? ballTrim(b) : ballTone(b)) : cardTrack());
        if (i < lit) gfx->fillCircle(CX - 41 + i * 38, 380, 3, UI_WHITE);
      }
      return;
    }
    if (ok) snprintf(line, sizeof(line), tr6("%s es tuyo!","%s is yours!","%s est a toi !","%s gehoert dir!","%s e tuo!","%s e seu!"), dexName(battleDex));
    else snprintf(line, sizeof(line), tr6("%s ha huido","%s ran away","%s s'est enfui","%s ist weg","%s e fuggito","%s fugiu"), dexName(battleDex));
  } else {
    battleRibbon(won ? T(S_WIN) : T(S_LOSS), won ? gold : slate, won ? C565(0xff,0xe6,0x8c) : C565(0x9a,0xa6,0xc0), 296, 44);
    if (won && battleArena && battleArenaBadgeWon) {
      snprintf(line, sizeof(line), "%s", tr6("INSIGNIA GANADA","BADGE EARNED","BADGE OBTENU","ORDEN ERHALTEN","MEDAGLIA OTTENUTA","INSIGNIA OBTIDA"));
      lineColor = darkMode ? C565(0xff,0xd4,0x60) : C565(0x9a,0x62,0x08);
    } else if (won) {
      battleRewardText(line, sizeof(line));
      lineColor = darkMode ? C565(0x78,0xdc,0x98) : C565(0x1e,0x7c,0x40);
      if (!line[0]) { snprintf(line, sizeof(line), tr6("%s vencido","%s fainted","%s est K.O.","%s besiegt","%s e K.O.","%s derrotado"), dexName(battleDex)); lineColor = uiInk(); }
    } else if (battleRespectCatch && battleCatchOffered && !battleCatchDone) snprintf(line, sizeof(line), "%s", T(S_CLOSE_CHANCE));
    else snprintf(line, sizeof(line), "%s", tr6("Intentalo otra vez !","Try again !","Retente ta chance !","Versuch es nochmal!","Riprova !","Tente de novo !"));
  }
  cardTextC(line, CX, 353, cardFit(line, 330, 2), lineColor);
  if (battleCatchOffered && !battleCatchDone) {
    battleKey(92, 382, 136, 50, T(S_CATCH_WILD), ballTone(0));
    battleKey(238, 382, 136, 50, T(S_LEAVE_WILD), C565(0x66,0x70,0x88));
  } else battleKey(148, 382, 170, 50, T(S_OK), green);
}
// Choix de la Ball : une ligne par Ball, a ses couleurs, avec la chance de
// capture en grand et le stock. Une Ball absente est grisee.
void drawBallPicker() {
  gfx->fillScreen(uiBg());
  if (battleMasterConfirm) {
    battleRibbon("MASTER BALL", ballTone(3), ballTrim(3), 76, 48);
    drawBonusBall(CX, 192, 3, 84, 88);
    cardTextC("100%", CX, 252, 4, darkMode ? ballTrim(3) : ballTone(3));
    cardTextC(tr6("Usarla ?","Use it ?","L'utiliser ?","Benutzen ?","Usarla ?","Usar ?"), CX, 300, 2, uiInk());
    battleKey(101, 342, 129, 50, tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"), C565(0x66,0x70,0x88));
    battleKey(236, 342, 129, 50, tr6("LANZAR","THROW","LANCER","WERFEN","LANCIA","LANCAR"), ballTone(3));
    return;
  }
  cardTextC(tr6("ELIGE UNA BALL","CHOOSE A BALL","CHOISIS TA BALL","BALL WAEHLEN","SCEGLI LA BALL","ESCOLHA A BALL"), CX, 78, 2, uiInk());
  cardTextC(dexName(battleDex), CX, 104, 2, cardSub());
  cardTextR(tr6("PROB.","CHANCE","CHANCE","CHANCE","PROB.","CHANCE"), 376, 119, 1, cardSub());
  for (uint8_t i = 0; i < 4; i++) {
    const int y = 131 + i * 48;
    const uint8_t stock = i ? pet.captureBalls[i - 1] : 1;
    const uint16_t tone = stock ? ballTone(i) : cardTrack();
    const uint8_t chance = i ? Pet::boostedCatchChance(battleCatchChance, i) : battleCatchChance;
    gfx->fillRoundRect(80, y + 3, 306, 41, 13, cardShadow());
    gfx->fillRoundRect(80, y, 306, 41, 13, uiPanel());
    gfx->fillRoundRect(80, y, 50, 41, 13, tone);
    gfx->fillRect(116, y, 14, 41, tone);
    gfx->fillRect(130, y, 3, 41, stock ? ballTrim(i) : cardTrack());
    gfx->drawRoundRect(80, y, 306, 41, 13, tone);
    drawBonusBall(106, y + 20, i, 29, 30);
    cardText(captureBallName(i), 143, y + 4, 2, stock ? uiInk() : cardSub());
    char v[18];
    if (i) { snprintf(v, sizeof(v), "x%u", (unsigned)stock); cardText(v, 143, y + 22, 2, stock ? uiInk() : cardSub()); }
    cardGauge(i ? 184 : 143, y + 27, i ? 117 : 158, 8, stock ? chance : 0, 100, i == 2 ? ballTrim(2) : tone);
    snprintf(v, sizeof(v), "%u%%", (unsigned)chance);
    cardTextR(v, 376, y + 13, 2, stock ? uiInk() : cardSub());
  }
  battleKey(153, 342, 160, 48, tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"), C565(0x66,0x70,0x88));
}

// Bas du combat entre deux appareils. Le bandeau change de couleur selon la
// situation, puis montre la victoire ou la defaite comme en combat sauvage.
uint16_t duelTone(DuelMood mood) {
  return mood == DUEL_TURN || mood == DUEL_HEAL ? C565(0x2c,0x86,0x4e) : mood == DUEL_HIT ? C565(0x2c,0x70,0xc8)
       : mood == DUEL_HURT ? C565(0xc8,0x3c,0x38) : C565(0x4a,0x56,0x72);
}
void drawDuelStatus(const char *status, DuelMood mood) {
  const uint16_t tone = duelTone(mood);
  gfx->fillRect(0, 320, 466, 146, darkMode ? uiBg() : C565(0xf2,0xec,0xdc));
  gfx->fillRect(0, 297, 466, 25, tone);
  gfx->fillRect(0, 297, 466, 2, lerp565(tone, UI_WHITE, 5, 10));
  gfx->fillRect(0, 320, 466, 2, cardDeep(tone, 5));
  const uint8_t s = cardFit(status, 410, 2);
  cardTextC(status, CX, s == 2 ? 302 : 306, s, UI_WHITE);
}
void drawDuelKeys(bool attack, bool dodge, bool heal, uint8_t heals) {
  const uint16_t off = darkMode ? C565(0x34,0x3e,0x56) : C565(0xa8,0xa8,0xae);
  char h[18];
  snprintf(h, sizeof(h), tr6("CURA %u","HEAL %u","SOIN %u","HEILEN %u","CURA %u","CURA %u"), (unsigned)heals);
  battleKey(68, 330, 158, 50, T(S_ATTACK), attack ? C565(0xd8,0x48,0x40) : off);
  battleKey(240, 330, 158, 50, T(S_DODGE), dodge ? C565(0x34,0x78,0xc4) : off);
  battleKey(92, 383, 134, 50, h, heal ? C565(0xd8,0x8a,0x20) : off);
  battleKey(240, 383, 134, 50, tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"), C565(0x66,0x70,0x88));
}
void drawDuelEnd(bool won, const char *beaten) {
  battleSheet();
  battleRibbon(won ? T(S_WIN) : T(S_LOSS), won ? C565(0xd2,0x92,0x1c) : C565(0x58,0x64,0x80),
               won ? C565(0xff,0xe6,0x8c) : C565(0x9a,0xa6,0xc0), 296, 44);
  char line[48];
  snprintf(line, sizeof(line), tr6("%s vencido","%s fainted","%s est K.O.","%s besiegt","%s e K.O.","%s derrotado"), beaten);
  cardTextC(line, CX, 353, cardFit(line, 330, 2), uiInk());
  battleKey(148, 382, 170, 50, T(S_OK), C565(0x34,0x96,0x58));
}
void drawDuelWait(bool confirm, bool confirmed) {
  if (confirm) battleKey(118, 337, 230, 52, confirmed ? tr6("CONFIRMADO","CONFIRMED","CONFIRME","BESTAETIGT","CONFERMATO","CONFIRMADO")
                                       : tr6("CONFIRMAR","CONFIRM","CONFIRMER","BESTAETIGEN","CONFERMA","CONFIRMAR"),
                         confirmed ? C565(0x66,0x70,0x88) : C565(0x34,0x96,0x58));
  battleKey(163, 395, 140, 44, tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"), C565(0x66,0x70,0x88));
}

// ---- echange entre deux appareils ----
// Fiche d'un Pokemon propose : nom, types et niveau (0 : pas encore connu).
void drawTradeCard(int16_t dex, uint8_t level, bool shiny, int x, int y) {
  const DexEntry &e = DEX_TBL[dex >= 1 && dex <= DEX_COUNT ? dex : 0];
  const int w = 158;
  const uint16_t edge = battleTypeColor(e.type1);
  cardPanel(x, y, w, 56, edge);
  gfx->drawRoundRect(x + 1, y + 1, w - 2, 54, 12, edge);
  const char *name = dexName(dex);
  cardTextC(name, x + w / 2, y + 9, cardFit(name, w - 14, 2), shiny ? C565(0xe8,0xa2,0x2c) : uiInk());
  const uint8_t types[2] = { e.type1, e.type2 };
  const int n = e.type2 == TYPE_NONE ? 1 : 2, tw = level ? 48 : 58, total = n * tw + (n - 1) * 4 + (level ? 44 : 0);
  int px = x + (w - total) / 2;
  for (int i = 0; i < n; i++, px += tw + 4) {
    const uint16_t c = battleTypeColor(types[i]);
    gfx->fillRoundRect(px, y + 32, tw, 15, 7, c);
    cardTextC(battleTypeName(types[i]), px + tw / 2, y + 36, 1, uiContrastText(c));
  }
  if (level) { char v[12]; snprintf(v, sizeof(v), T(S_LVL_FMT), (unsigned)level); cardText(v, px + 2, y + 36, 1, cardSub()); }
}
void drawTradeStart() {
  battleKey(118, 337, 230, 52, tr6("EMPEZAR","START","COMMENCER","STARTEN","INIZIA","COMECAR"), C565(0x34,0x96,0x58));
  drawDuelWait(false, false);
}
void drawTradePick(bool available) {
  const uint16_t blue = C565(0x34,0x78,0xc4), off = darkMode ? C565(0x34,0x3e,0x56) : C565(0xa8,0xa8,0xae);
  battleKey(82, 337, 56, 52, "<", available ? blue : off);
  battleKey(328, 337, 56, 52, ">", available ? blue : off);
  battleKey(146, 337, 174, 52, tr6("ELEGIR","CHOOSE","CHOISIR","WAEHLEN","SCEGLI","ESCOLHER"), available ? C565(0x34,0x96,0x58) : off);
  drawDuelWait(false, false);
}
// Avancement de l'echange, de 0 a 100.
void drawTradeProgress(uint8_t percent) {
  cardGauge(CX - 110, 352, 220, 18, percent, 100, C565(0x2c,0x70,0xc8));
}
void drawTradeEnd(const char *received, bool canLeave) {
  battleSheet();
  battleRibbon(tr6("INTERCAMBIO HECHO","TRADE COMPLETE","ECHANGE REUSSI","TAUSCH FERTIG","SCAMBIO RIUSCITO","TROCA FEITA"),
               C565(0x2c,0x86,0x4e), C565(0xa8,0xec,0xb8), 296, 44);
  char line[48];
  snprintf(line, sizeof(line), tr6("%s es tuyo!","%s is yours!","%s est a toi !","%s gehoert dir!","%s e tuo!","%s e seu!"), received);
  cardTextC(line, CX, 353, cardFit(line, 330, 2), uiInk());
  battleKey(148, 382, 170, 50, T(S_OK), canLeave ? C565(0x34,0x96,0x58) : darkMode ? C565(0x34,0x3e,0x56) : C565(0xa8,0xa8,0xae));
}

// ---- choix du biome : une fenetre sur chaque paysage ----
static uint16_t biomeTone(uint8_t biome) {
  static const uint16_t tone[7] = { C565(0x3c,0x92,0x48), C565(0x24,0x80,0xb8), C565(0x22,0x66,0x3e), C565(0xb8,0x44,0x28),
                                    C565(0x7a,0x66,0x54), C565(0x58,0x88,0xb8), C565(0x46,0x74,0xcc) };
  return tone[biome < 7 ? biome : 0];
}
static bool sceneAlwaysDay = false;   // decors de jour imposes (Pokedex)
static bool isNightHour() { if (sceneAlwaysDay) return false; const int h = sceneHour(); return h < 6 || h >= 20; }
// Cartes 233x233 affichees x2, lues sur la microSD (scene_map_N.art) :
// 0-6 recherche de jour, 7-13 de nuit, 14 region de jour, 15 de nuit, 16-22
// combats de nuit. La derniere ouverte reste decompressee en PSRAM, car la
// recherche et les combats la redessinent plusieurs fois par seconde.
static constexpr uint8_t MAP_REGION = 14;
static uint8_t *mapView = nullptr;
static uint16_t mapPal[64];
static bool loadMap(uint8_t map) {
  static int16_t loaded = -1;
  uint8_t *&view = mapView; uint16_t *const pal = mapPal;
  if (loaded != map) {
    const SceneArt art = sceneArt(SceneMap, map);
    const bool onCard = art && art.colors == 64;
    if (!onCard && map != MAP_REGION) return false;
    if (!view) view = (uint8_t *)ps_malloc(233 * 233);
    if (!view) return false;
    loaded = -1;
    bool ok = onCard && MiniInflate::inflate(art.data, art.size, view, 233 * 233);
    if (ok) memcpy(pal, art.pal, sizeof(mapPal));
    else if (map == MAP_REGION) {
      ok = MiniInflate::inflate(REGION_DATA, sizeof(REGION_DATA), view, 233 * 233);
      memcpy(pal, REGION_PALETTE, sizeof(mapPal));
    }
    if (!ok) return false;
    loaded = map;
  }
  return true;
}
static bool drawMap2x(uint8_t map) {
  if (!loadMap(map)) return false;
  const uint8_t *view = mapView; const uint16_t *pal = mapPal;
  for (int y = 0; y < 233; y++) {
    const uint8_t *row = view + y * 233;
    for (int x = 0; x < 233;) {
      const uint8_t c = row[x]; const int from = x;
      while (x < 233 && row[x] == c) x++;
      gfx->fillRect(from * 2, y * 2, (x - from) * 2, 2, pal[c & 63]);
    }
  }
  return true;
}
// Decor du biome pendant la recherche, selon l'heure du jeu. Carte pas a jour :
// le decor de jour, puis l'ancien paysage.
void drawBiomeMap(uint8_t biome) {
  const uint8_t b = biome < 7 ? biome : 0;
  if (isNightHour() && drawMap2x(7 + b)) return;
  if (!drawMap2x(b)) drawBiomeCanvasBackground(b);
}
// Decor de combat de nuit. De jour, renvoie false : le decor habituel est utilise.
bool drawBattleNight(uint8_t biome) { return isNightHour() && drawMap2x(16 + (biome < 7 ? biome : 0)); }
// Choix du biome : la carte de la region, elle aussi selon l'heure du jeu.
void drawBiomePage(const char *title) {
  if (!(isNightHour() && drawMap2x(MAP_REGION + 1)) && !drawMap2x(MAP_REGION)) gfx->fillScreen(uiBg());
  cardTextC(title, CX + 1, 37, 2, C565(0x2c,0x18,0x18));
  cardTextC(title, CX - 1, 35, 2, C565(0xff,0xf4,0xd8));
}
// Etiquette en marches de 2 px, comme les pixels de la carte.
void drawBiomeLabel(uint8_t biome, const char *name, int cx, int cy) {
  const uint16_t tone = biomeTone(biome), ink = C565(0x20,0x1c,0x2c);
  const int w = ((int)strlen(name) * 12 + 14) & ~1, x = (cx - w / 2) & ~1, y = (cy - 12) & ~1;
  gfx->fillRect(x + 2, y, w - 4, 26, ink); gfx->fillRect(x, y + 2, w, 22, ink);
  gfx->fillRect(x + 4, y + 2, w - 8, 20, UI_WHITE); gfx->fillRect(x + 2, y + 4, w - 4, 16, UI_WHITE);
  gfx->fillRect(x + 4, y + 4, w - 8, 16, tone);
  cardText(name, x + 8, y + 5, 2, UI_WHITE);
}
void drawBiomeBack() { battleKey(165, 408, 136, 42, T(S_LAN_BACK), C565(0x66,0x70,0x88)); }
// Radar en forme de Ball : le bouton central hesite « ? » puis trouve « ! ».
void drawBiomeSearchLabels(const char *search, const char *name, uint8_t biome, bool found) {
  const uint16_t ink = C565(0x18,0x1c,0x2c);
  gfx->fillRect(CX - 116, CY - 6, 233, 12, ink);
  gfx->fillRect(CX - 116, CY - 2, 233, 4, UI_WHITE);
  for (int i = 0; i < 4; i++) gfx->drawCircle(CX, CY, 117 + i, i < 3 ? ink : UI_WHITE);
  gfx->fillCircle(CX, CY, 44, ink);
  gfx->fillCircle(CX, CY, 37, UI_WHITE);
  gfx->fillCircle(CX, CY, 33, found ? C565(0xd8,0x40,0x3c) : C565(0xe8,0xec,0xf2));
  cardTextC(found ? "!" : "?", CX + 3, CY - 17, 5, found ? UI_WHITE : ink);
  battleRibbon(found ? tr6("ENCONTRADO!","FOUND ONE!","TROUVE !","GEFUNDEN!","TROVATO!","ENCONTRADO!") : search, found ? C565(0xd8,0x40,0x3c) : C565(0x18,0x24,0x3e), biomeTone(biome), 40, 44);
  battleRibbon(name, biomeTone(biome), lerp565(biomeTone(biome), UI_WHITE, 6, 10), 364, 42);
}

// Paysage d'expedition : le fond du biome defile lentement, le chemin plus
// vite. Pixels doubles, coins arrondis. step = pas de l'explorateur.
void drawExpeditionScene(int x, int y, int w, int h, uint8_t biome, uint32_t step) {
  static const uint8_t TOP[7] = { 80, 96, 78, 104, 92, 88, 90 };   // premiere ligne utile de chaque decor
  const uint8_t b = biome < 7 ? biome : 0;
  const bool ok = (isNightHour() && loadMap(7 + b)) || loadMap(b);
  const int rows = h / 2, cols = w / 2, far = rows * 62 / 100, path = far + (rows - far) / 4, pathEnd = rows - (rows - far) / 5;
  static const uint16_t LAND[7] = { C565(0x74,0xcc,0x40), C565(0xf8,0xe2,0xa8), C565(0x50,0xb8,0x44), C565(0xa8,0x40,0x2c), C565(0xc8,0x98,0x58), C565(0xf4,0xf8,0xfc), C565(0xf0,0xf6,0xfc) };
  static const uint16_t WAY[7]  = { C565(0xf0,0xd0,0x98), C565(0xec,0xc8,0x84), C565(0xe8,0xc8,0x8c), C565(0x84,0x30,0x24), C565(0xf0,0xc8,0x88), C565(0xd4,0xe2,0xf2), C565(0xcc,0xe0,0xf4) };
  const uint16_t navy = C565(0x12,0x20,0x50);
  const bool night = isNightHour();
  const uint16_t land = night ? lerp565(LAND[b], navy, 11, 18) : LAND[b], way = night ? lerp565(WAY[b], navy, 10, 18) : WAY[b];
  const uint16_t dark = lerp565(land, C565(0x18,0x20,0x30), 3, 10), edge = lerp565(way, C565(0x18,0x18,0x28), 3, 10), sky = night ? navy : C565(0x78,0xc8,0xf0);
  uint16_t *fb = gfx->getFramebuffer();
  for (int r = 0; r < rows; r++) {
    // Arrondi des coins, en pixels doubles.
    const int k = r < 7 ? 6 - r : r >= rows - 7 ? r - (rows - 7) : -1;
    int cut = 0; if (k >= 0) while (cut < 7 && (7 - cut) * (7 - cut) + k * k > 50) cut++;
    for (int c = cut; c < cols - cut; c++) {
      uint16_t color;
      if (r < far) {
        int sx = (c + step / 4) % 466; if (sx >= 233) sx = 465 - sx;     // image en miroir : aucun raccord
        color = ok ? mapPal[mapView[(TOP[b] + r) * 233 + sx] & 63] : sky;
      } else {
        const uint32_t gx = c + step;
        const uint32_t cell = gx / 6, seed = (cell * 2654435761u + r / 3 * 40503u) >> 13;
        if (r >= path && r < pathEnd) color = r == path || r == pathEnd - 1 ? edge : (seed % 23 == 0 && gx % 6 < 3 && r % 3 == 1) ? edge : way;
        else color = r == far ? dark : (seed % 7 == 0 && ((gx % 6 == 1 && r % 3 < 2) || (gx % 6 == 3 && r % 3 > 0) || (gx % 6 == 2 && r % 3 == 2))) ? dark : land;
      }
      uint16_t *q = fb + (y + r * 2) * LCD_WIDTH + x + c * 2;
      q[0] = q[1] = q[LCD_WIDTH] = q[LCD_WIDTH + 1] = color;
    }
  }
}

// ---- accueil : les cinq boutons du bas et le choix de nourriture ----
static void homeTile(int cx, int cy, int size, uint8_t icon, uint16_t c, bool night) {
  const int x = cx - size / 2, y = cy - size / 2;
  const uint16_t base = night ? C565(0x22,0x2d,0x48) : UI_WHITE;
  gfx->fillRoundRect(x, y + 4, size, size, 15, night ? C565(0x08,0x0b,0x16) : lerp565(c, C565(0x30,0x2c,0x3c), 4, 10));
  gfx->fillRoundRect(x, y, size, size, 15, c);
  gfx->fillRoundRect(x + 3, y + 3, size - 6, size - 6, 12, lerp565(c, base, night ? 15 : 14, 18));
  if (icon == IC_BERRY) drawMapSized(SPR_ICON_FOOD, 16, cx, cy, 32, false);   // baies d'origine
  else if (icon == IC_BALL) drawBattleCaughtBall(cx, cy, 29, 31);             // Ball d'origine
  else cardArt(cx, cy, 40, icon, c);
}
// Onglet colle au bord : il part du cadre rond et en suit l'arrondi.
static void sideTab(int cx, int cy, uint16_t tone, uint16_t fill, uint16_t shade) {
  const float C = 232.5f, IN = 183, HALF = 27, RAD = 14;
  const float ux = cx - C, uy = cy - C, len = sqrtf(ux * ux + uy * uy), nx = ux / len, ny = uy / len;
  uint16_t *fb = gfx->getFramebuffer();
  for (int y = max(0, cy - 44); y <= min(465, cy + 44); y++) for (int x = max(0, cx - 44); x <= min(465, cx + 44); x++) {
    const float dx = x - C, dy = y - C, side = fabsf(dx * ny - dy * nx) - (HALF - RAD);
    if (side > RAD + 3) continue;
    const float r2 = dx * dx + dy * dy;
    if (r2 < (IN - 3) * (IN - 3)) continue;
    const float in = IN + RAD - sqrtf(r2);
    const float d = (side > 0 && in > 0 ? sqrtf(side * side + in * in) : max(side, in)) - RAD;   // < 0 : dans l'onglet
    if (d >= 2.5f) continue;
    uint16_t &p = fb[y * LCD_WIDTH + x];
    if (d > 0.5f) p = lerp565(p, shade, (int)(min(1.0f, 2.5f - d) * 16), 16);
    else if (d > -0.5f) p = lerp565(tone, shade, (int)((d + 0.5f) * 16), 16);
    else if (d > -2.5f) p = tone;
    else p = lerp565(fill, tone, (int)(max(0.0f, d + 3.5f) * 16), 16);
  }
}
// Quatre raccourcis au bord de l'ecran : arenes, local, Shinydex, Pokedex.
void drawSideButtons() {
  static const uint8_t ICON[4] = { SIDE_GYM, SIDE_LOCAL, SIDE_SHINYDEX, SIDE_POKEDEX };
  static const uint16_t TONE[4] = { C565(0xe0,0x70,0x40), C565(0x30,0x98,0xc8), C565(0x88,0x58,0xd0), C565(0xdc,0x44,0x50) };
  const bool night = darkMode || gNight;
  for (uint8_t i = 0; i < 4; i++) {
    if (!i && gymPlace != 1) continue;
    sideTab(SIDE_X[i], SIDE_Y[i], TONE[i], lerp565(TONE[i], night ? C565(0x22,0x2d,0x48) : UI_WHITE, 15, 18),
            night ? C565(0x08,0x0b,0x16) : lerp565(TONE[i], C565(0x30,0x2c,0x3c), 6, 10));
    drawSideIcon(ICON[i], SIDE_X[i], SIDE_Y[i]);
  }
}
void drawButtons() {
  static const uint8_t icons[5] = { IC_BERRY, IC_PAD, IC_MOON, IC_WATER, IC_BALL };
  const uint16_t cols[5] = { C565(0xe0,0x50,0x3c), C565(0x9a,0x5c,0xc8), C565(0x4c,0x62,0xb8), C565(0x3c,0x98,0xd0), C565(0x3c,0x9c,0x60) };
  const bool night = darkMode || gNight;
  for (int i = 0; i < 5; i++) {
    if (pet.sleeping && i != 2) {               // endormi : seule la lumiere repond
      gfx->drawRoundRect(buttons[i].cx - 24, buttons[i].cy - 24, 48, 48, 14, C565(0x44,0x50,0x70));
      continue;
    }
    homeTile(buttons[i].cx, buttons[i].cy - 1, 48, pet.sleeping ? (uint8_t)IC_ASLEEP : icons[i], cols[i], night);
  }
}
void drawFeedMenu() {
  gfx->fillRoundRect(101, 288, 264, 64, 14, uiPanel());
  gfx->drawRoundRect(101, 288, 264, 64, 14, inkColor());
  drawMap(SPR_ICON_FOOD, 16, 110, 296, 3, false);
  drawMap(SPR_ICON_BERRY_B, 16, 176, 296, 3, false);
  drawMap(SPR_ICON_BERRY_G, 16, 242, 296, 3, false);
  drawMap(SPR_ICON_CANDY, 16, 308, 296, 3, false);
}
