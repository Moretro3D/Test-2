#pragma once
// Menu principal, collection, expeditions, jeux, reglages et aide, avec
// l'habillage de card_pages.h. Les zones tactiles correspondantes sont dans
// TamaPoke.ino et reutilisent les constantes ci-dessous.

// Grille 2 x 3 du menu principal et du menu des jeux.
static int menuTileX(uint8_t i) { return (i & 1) ? 238 : 54; }
static int menuTileY(uint8_t i) { return 98 + (i / 2) * 84; }
int8_t menuTileAt(int16_t x, int16_t y) {
  for (uint8_t i = 0; i < 6; i++)
    if (x >= menuTileX(i) && x < menuTileX(i) + MENU_TILE_W && y >= menuTileY(i) && y < menuTileY(i) + MENU_TILE_H) return i;
  return -1;
}
// Quatre lignes de reglages, puis trois grandes lignes de collection.
static int menuRowY(uint8_t i) { return 98 + i * 62; }
int8_t menuRowAt(int16_t x, int16_t y) {
  if (x < 50 || x > 416 || y < 96 || y >= 96 + 4 * 62) return -1;
  return (y - 96) / 62;
}

static void menuTile(uint8_t i, uint8_t icon, uint16_t c, const char *label, const char *sub) {
  const int x = menuTileX(i), y = menuTileY(i);
  cardPanel(x, y, MENU_TILE_W, MENU_TILE_H, cardTrack());
  if (sub) {
    cardBadge(x + 10, y + 16, 42, icon, c);
    cardText(label, x + 62, y + 18, cardFit(label, MENU_TILE_W - 68, 2), uiInk());
    cardText(sub, x + 62, y + 42, cardFit(sub, MENU_TILE_W - 68, 2), cardSub());
  } else {
    cardBadge(x + MENU_TILE_W / 2 - 20, y + 8, 40, icon, c);
    cardTextC(label, x + MENU_TILE_W / 2, y + 54, cardFit(label, MENU_TILE_W - 12, 2), uiInk());
  }
}
static void menuAlert(uint8_t i) {
  const int x = menuTileX(i) + MENU_TILE_W - 18, y = menuTileY(i) + 18;
  gfx->fillCircle(x, y, 11, C565(0xe0,0x3c,0x3c)); cardTextC("!", x + 1, y - 7, 2, UI_WHITE);
}

// ---- menu principal : une entree par famille de pages ----
void renderCardHub() {
  cardHeader(tr6("MENU","MENU","MENU","MENUE","MENU","MENU"), 74);
  menuTile(0, IC_BALL,   C565(0xe0,0x50,0x3c), "POKEMON", nullptr);
  menuTile(1, IC_SWORD,  C565(0x40,0x82,0xcc), T(S_BATTLE), nullptr);
  menuTile(2, IC_BOOK,   C565(0x9a,0x5c,0xc8), T(S_COLLECTION), nullptr);
  menuTile(3, IC_BAG,    C565(0x3c,0x9c,0x60), tr6("AVENTURA","ADVENTURE","AVENTURE","ABENTEUER","AVVENTURA","AVENTURA"), nullptr);
  menuTile(4, IC_PAD,    C565(0xe8,0x98,0x28), tr6("JUEGOS","GAMES","JEUX","SPIELE","GIOCHI","JOGOS"), nullptr);
  menuTile(5, IC_GEAR,   C565(0x6c,0x76,0x8c), T(S_SETTINGS), nullptr);
  if (pet.expeditionReady(expeditionNowEpoch())) menuAlert(3);
}

static void collectionRow(uint8_t i, uint8_t icon, uint16_t c, const char *label, uint16_t n) {
  const int y = 100 + i * 82;
  cardPanel(50, y, 366, 70, cardTrack());
  cardBadge(60, y + 13, 44, icon, c);
  cardText(label, 118, y + 14, 2, uiInk());
  char v[14]; snprintf(v, sizeof(v), "%u/%u", n, (unsigned)DEX_COUNT); cardTextR(v, 402, y + 14, 2, cardSub());
  cardGauge(118, y + 42, 284, 12, n, DEX_COUNT, c);
}
void renderCardCollection() {
  cardHeader(T(S_COLLECTION), 74);
  uint16_t shiny = 0;
  for (int16_t d = 1; d <= DEX_COUNT; d++) if (pet.hasSeenShiny(d)) shiny++;
  collectionRow(0, IC_BOX, C565(0x40,0x82,0xcc), T(S_BOX), pet.caughtCount());
  collectionRow(1, IC_BOOK, C565(0xdc,0x3c,0x4c), "POKEDEX", pet.knownDexCount());
  collectionRow(2, IC_SHINY, C565(0xe8,0xa2,0x2c), "SHINYDEX", shiny);
}

// ---- jeux : le record est affiche sous chaque jeu ----
void drawGameMenu() {
  gameMenuDirty = false;
  gfx->fillScreen(uiBg());
  cardHeader(tr6("JUEGOS","GAMES","JEUX","SPIELE","GIOCHI","JOGOS"), 74);
  static const uint8_t icons[6] = { IC_BALL, IC_CATCH, IC_MEMO, IC_BRUSH, IC_TYPE, IC_RUN };
  const char *labels[6] = { T(S_GAME_BALL), T(S_GAME_CATCH), T(S_GAME_MEMO), T(S_GAME_CLEAN), T(S_GAME_TYPE),
                            tr6("CORRER","RUN","COURSE","LAUF","CORSA","CORRIDA") };
  const uint16_t cols[6] = { C565(0xe0,0x50,0x3c), C565(0xe8,0x98,0x28), C565(0x40,0x82,0xcc),
                             C565(0x3c,0x9c,0x60), C565(0xc8,0x58,0xa0), C565(0x6c,0x76,0x8c) };
  const uint16_t best[6] = { pet.gameHi, pet.catchHi, pet.memoHi, pet.cleanHi, pet.typeHi, pet.runnerHi };
  for (uint8_t i = 0; i < 6; i++) {
    char v[14];
    if (best[i]) snprintf(v, sizeof(v), T(S_BBEST_FMT), best[i]);
    else snprintf(v, sizeof(v), "%s", tr6("NUEVO","NEW","NOUVEAU","NEU","NUOVO","NOVO"));
    menuTile(i, icons[i], cols[i], labels[i], v);
  }
  cardNav(false);
}

// ---- expeditions ----
static uint8_t expeditionItemIcon(ExpeditionItem item) {
  return item == EXP_ITEM_SNACK ? IC_SNACK : item == EXP_ITEM_ENERGY ? IC_TONIC : item == EXP_ITEM_CARE ? IC_KIT : IC_TOKEN;
}
// Libelle sur deux lignes, coupe au dernier espace qui tient.
static void cardTwoLines(const char *text, int x, int y, int h, int w, uint16_t ink) {
  char line[32]; snprintf(line, sizeof(line), "%s", text);
  char *cut = nullptr;
  if ((int)strlen(line) * 12 > w) for (char *q = line; *q; q++) if ((*q == ' ' || *q == '-') && (q - line) * 12 <= w) cut = q;
  if (cut && (int)strlen(cut + 1) * 12 <= w && (*cut != '-' || (cut - line + 1) * 12 <= w)) {
    *cut = 0; cardText(line, x, y + h / 2 - 18, 2, ink); cardText(cut + 1, x, y + h / 2 + 1, 2, ink);
  } else { const uint8_t s = cardFit(line, w, 2); cardText(line, x, y + h / 2 - 4 * s, s, ink); }
}
void drawExpeditionItem(int x, int y, ExpeditionItem item) {
  const uint8_t n = pet.itemCounts[item];
  cardPanel(x, y, 178, 52, n ? expeditionItemColor(item) : cardTrack());
  cardBadge(x + 8, y + 9, 34, expeditionItemIcon(item), n ? expeditionItemColor(item) : cardTrack());
  cardTwoLines(T(expeditionItemText(item)), x + 48, y, 52, 92, n ? uiInk() : cardSub());
  char v[6]; snprintf(v, sizeof(v), "x%u", n); cardTextR(v, x + 172, y + 18, 2, n ? uiInk() : cardSub());
}
void renderExpeditionTrainChoice() {
  cardPanel(58, 118, 350, 178, expeditionItemColor(EXP_ITEM_TRAIN));
  cardTextC(T(S_ITEM_TRAIN), CX, 138, 2, uiInk());
  const StrId labels[3] = { S_TRAIN_ATK, S_TRAIN_DEF, S_TRAIN_SPE };
  const uint8_t values[3] = { pet.trAtk, pet.trDef, pet.trSpe }, icons[3] = { IC_FIST, IC_SHIELD, IC_BOLT };
  const uint16_t cols[3] = { C565(0xe0,0x50,0x3c), C565(0x40,0x82,0xcc), C565(0xe0,0x9c,0x24) };
  for (uint8_t i = 0; i < 3; i++) {
    const int x = 74 + i * 108; const bool ok = values[i] < 100;
    gfx->fillRoundRect(x, 176, 102, 66, 12, ok ? cardDeep(cols[i], 5) : cardShadow());
    gfx->fillRoundRect(x, 172, 102, 66, 12, ok ? cols[i] : cardTrack());
    const uint16_t ink = ok ? UI_WHITE : cardSub();
    if (!cardArt(x + 20, 190, 34, icons[i], cols[i])) cardIcon(x + 12, 184, icons[i], 1, ink);
    cardText(T(labels[i]), x + 42, 182, 2, ink);
    cardTextC(ok ? "+2" : T(S_ITEM_MAXED), x + 51, 210, 2, ink);
  }
  cardTextC(T(S_BACK), CX, 262, cardFit(T(S_BACK), 320, 2), cardSub());
}
void renderCardExpedition() {
  const uint32_t now = expeditionNowEpoch();
  const uint16_t green = C565(0x3c,0x9c,0x60);
  char v[44];
  if (pet.expeditionReady(now)) {
    cardHeader(T(S_EXPEDITION), 78);
    cardTextC(T(expeditionItemText((ExpeditionItem)pet.expeditionRewardItem)), CX, 67, 2, UI_WHITE);
    gfx->fillRoundRect(64, 104, 338, 56, 16, cardDeep(green, 5)); gfx->fillRoundRect(64, 100, 338, 56, 16, green);
    if (!cardArt(98, 128, 40, IC_COURIER, green)) cardIcon(84, 116, IC_GIFT, 2, UI_WHITE); cardTextC(T(S_EXP_CLAIM), CX, 117, 3, UI_WHITE);
    if (pet.expeditionBonusBall >= 1 && pet.expeditionBonusBall <= 3) { cardText("+", 344, 121, 2, UI_WHITE); drawBonusBall(374, 128, pet.expeditionBonusBall, 27, 28); }
  } else if (pet.expeditionActive(now)) {
    cardHeader(T(S_EXPEDITION), 74);
    cardPanel(64, 100, 338, 58, green); cardBadge(74, 109, 40, IC_BAG, green);
    snprintf(v, sizeof(v), T(S_EXP_IN_FMT), (unsigned)((pet.expeditionEndEpoch - now + 59UL) / 60UL));
    cardText(v, 128, 118, cardFit(v, 262, 3), uiInk());
  } else {
    const bool full = pet.expeditionInventoryFull(), tired = pet.energy < 12;
    cardHeader(T(S_EXPEDITION), full || tired ? 78 : 74);
    if (full) cardTextC(T(S_INV_FULL), CX, 67, 2, UI_WHITE);
    else if (tired) { snprintf(v, sizeof(v), T(S_NEED_ENE_FMT), 12); cardTextC(v, CX, 67, 2, UI_WHITE); }
    static const uint8_t minutes[3] = { 15, 30, 60 };
    const StrId labels[3] = { S_EXP_15, S_EXP_30, S_EXP_60 };
    const uint16_t cols[3] = { green, C565(0x40,0x82,0xcc), C565(0xc8,0x58,0x3c) };
    for (uint8_t i = 0; i < 3; i++) {
      const int x = 50 + i * 126; const bool ok = pet.canStartExpedition(minutes[i], now);
      gfx->fillRoundRect(x, 104, 114, 56, 14, ok ? cardDeep(cols[i], 5) : cardShadow());
      gfx->fillRoundRect(x, 100, 114, 56, 14, ok ? cols[i] : cardTrack());
      const uint16_t ink = ok ? UI_WHITE : cardSub();
      cardTextC(T(labels[i]), x + 57, 109, 2, ink);
      snprintf(v, sizeof(v), "-%u", Pet::expeditionEnergyCost(minutes[i]));
      cardIcon(x + 32, 133, IC_BOLT, 1, ink); cardText(v, x + 48, 132, 2, ink);
    }
  }
  cardTextC(T(S_INVENTORY), CX, 169, 2, cardSub());
  drawExpeditionItem(50, 188, EXP_ITEM_SNACK); drawExpeditionItem(238, 188, EXP_ITEM_ENERGY);
  drawExpeditionItem(50, 247, EXP_ITEM_CARE);  drawExpeditionItem(238, 247, EXP_ITEM_TRAIN);
  for (uint8_t i = 0; i < 3; i++) {
    const int x = 118 + i * 92; drawBonusBall(x, 328, i + 1, 27, 28);
    snprintf(v, sizeof(v), "x%u", pet.captureBalls[i]); cardText(v, x + 20, 321, 2, uiInk());
  }
  if (expeditionTrainChoiceOpen) renderExpeditionTrainChoice();
}

// ---- arenes ----
static void renderArenaList(uint8_t region, uint8_t unlocked) {
  cardHeader(nullptr, 74);
  const char *title = arenaTitle(region);
  const uint8_t s = cardFit(title, 250, 3);
  cardTextC(title, CX + 2, 34, s, darkMode ? cardShadow() : cardDeep(cardAccent(), 6)); cardTextC(title, CX, 32, s, UI_WHITE);
  char v[24]; snprintf(v, sizeof(v), tr6("MEDALLAS %u/8","BADGES %u/8","BADGES %u/8","ORDEN %u/8","MEDAGLIE %u/8","INSIGNIAS %u/8"), unlocked);
  cardTextC(v, CX, 62, 2, UI_WHITE);
  const uint16_t ok = C565(0x40,0xa4,0x5c);
  for (uint8_t i = 0; i < 8; i++) {
    const int x = (i & 1) ? 238 : 50, y = 96 + (i / 2) * 52;
    const bool earned = hasArenaBadge(region, i);
    const uint8_t level = REQUIRED_LEVEL[region][i], caught = REQUIRED_CAUGHT[region][i];
    const bool met = regionOpen(region) && pet.level() >= level && arenaCaughtCount(region) >= caught;
    const bool open = earned || (i == unlocked && met) || testArenasAvailable(), next = !earned && i == unlocked && !met;
    cardPanel(x, y, 178, 45, earned ? ok : open ? C565(0xe8,0xa2,0x2c) : cardTrack());
    if (earned) gfx->fillRoundRect(x + 1, y + 1, 176, 43, 13, cardTint(ok));
    drawArenaBadge(region, x + 26, y + 22, i, earned, false);
    const char *name = open || next ? arenaLeaderName(region, i) : "???";
    cardText(name, x + 50, y + 7, cardFit(name, 122, 2), open ? uiInk() : cardSub());
    if (earned) { cardIcon(x + 50, y + 27, IC_CHECK, 1, ok); cardText(T(S_WIN), x + 66, y + 30, 1, cardSub()); }
    else if (open) cardText(dexName(LEADER_DEX[region][i]), x + 50, y + 30, 1, cardSub());
    else {
      cardIcon(x + 50, y + 27, IC_LOCK, 1, cardSub());
      if (next) { snprintf(v, sizeof(v), tr6("Nv.%u  %u capt.","Lv.%u  %u caught","Niv.%u  %u capt.","Lv.%u  %u Fang","Lv.%u  %u catt.","Nv.%u  %u capt."), level, caught); cardText(v, x + 66, y + 30, 1, cardSub()); }
    }
  }
  for (uint8_t r = 0; r < ARENA_REGIONS; r++) {
    const int x = 80 + r * 104; const bool on = region == r;
    if (on) gfx->fillRoundRect(x, 306, 98, 40, 13, darkMode ? cardTile() : cardDeep(cardAccent(), 1)); else cardPanel(x, 306, 98, 38, cardTrack());
    if (on && darkMode) gfx->drawRoundRect(x, 306, 98, 40, 13, cardGlow());
    cardTextC(REGION_NAMES[r], x + 49, 318, 2, on ? UI_WHITE : regionOpen(r) ? uiInk() : cardSub());
  }
}
static void arenaGoal(int y, bool done, const char *text) {
  const uint16_t c = done ? C565(0x40,0xa4,0x5c) : cardSub();
  cardPanel(62, y, 342, 42, done ? c : cardTrack());
  gfx->fillCircle(84, y + 21, 13, done ? c : cardTrack()); cardIcon(78, y + 15, done ? IC_CHECK : IC_LOCK, 1, done ? UI_WHITE : c);
  cardText(text, 108, y + 13, cardFit(text, 288, 2), uiInk());
}
static void renderArenaGoals(uint8_t region, uint8_t i) {
  const uint8_t level = REQUIRED_LEVEL[region][i], need = REQUIRED_CAUGHT[region][i], have = arenaCaughtCount(region);
  cardHeader(arenaLeaderName(region, i), 74);
  drawArenaBadge(region, CX, 116, i, false, false);
  cardTextC(tr6("COMPLETA LOS OBJETIVOS","COMPLETE THE GOALS","REMPLIS LES OBJECTIFS","ZIELE ABSCHLIESSEN","COMPLETA GLI OBIETTIVI","CUMPRE OS OBJETIVOS"), CX, 144, 2, uiInk());
  char v[40];
  snprintf(v, sizeof(v), "%s %u/%u", tr6("NIVEL","LEVEL","NIVEAU","LEVEL","LIVELLO","NIVEL"), pet.level(), level); arenaGoal(172, pet.level() >= level, v);
  snprintf(v, sizeof(v), "%s %s %u/%u", tr6("CAPTURAS","CAUGHT","CAPTURES","FANG","CATTURE","CAPTURAS"), REGION_NAMES[region], have, need); arenaGoal(222, have >= need, v);
  if (region && i == 0) {
    snprintf(v, sizeof(v), "%s %s %u/8", tr6("INSIGNIAS","BADGES","BADGES","ORDEN","MEDAGLIE","INSIGNIAS"), REGION_NAMES[region - 1], arenaBadgeCount(region - 1));
    arenaGoal(272, regionOpen(region), v);
  } else arenaGoal(272, i == 0 || hasArenaBadge(region, i - 1),
                   tr6("INSIGNIA ANTERIOR","PREVIOUS BADGE","BADGE PRECEDENT","VORHERIGER ORDEN","MEDAGLIA PRIMA","INSIGNIA ANTERIOR"));
}

// ---- reglages ----
enum : uint8_t { ROW_OPEN, ROW_ON, ROW_OFF };
static void menuRow(uint8_t i, uint8_t icon, uint16_t c, const char *label, const char *sub, const char *value, uint8_t kind = ROW_OPEN) {
  const int y = menuRowY(i);
  cardPanel(50, y, 366, 52, cardTrack());
  cardBadge(58, y + 7, 38, icon, c);
  int right = 402;
  if (kind != ROW_OPEN) {                      // interrupteur
    const bool on = kind == ROW_ON; const uint16_t t = on ? C565(0x40,0xa4,0x5c) : cardTrack();
    gfx->fillRoundRect(350, y + 13, 52, 26, 13, t);
    gfx->fillCircle(on ? 389 : 363, y + 26, 10, on ? UI_WHITE : cardSub());
    right = 340;
  } else { cardTextR(">", 404, y + 19, 2, cardSub()); right = 384; }
  if (value) { cardTextR(value, right, y + 19, cardFit(value, 150, 2), cardSub()); right -= (int)strlen(value) * 12 + 8; }
  const uint8_t s = cardFit(label, right - 108, 2);
  if (sub) { cardText(label, 108, y + 11, s, uiInk()); cardText(sub, 108, y + 34, 1, cardSub()); }
  else cardText(label, 108, y + 26 - 4 * s, s, uiInk());
}
static void menuArrows() {                     // fleches de choix, hauteur 218..270
  cardPanel(76, 206, 52, 52, cardTrack()); cardTextC("<", 103, 222, 3, uiInk());
  cardPanel(338, 206, 52, 52, cardTrack()); cardTextC(">", 365, 222, 3, uiInk());
}
static void menuPage(const char *title) { clockDirty = false; gfx->fillScreen(uiBg()); cardHeader(title, 74); }
static const char *generalLabel() { return tr6("GENERAL","GENERAL","GENERAL","ALLGEMEIN","GENERALE","GERAL"); }
static const uint16_t SET_BLUE = C565(0x40,0x82,0xcc), SET_GREEN = C565(0x3c,0x9c,0x60), SET_GOLD = C565(0xe8,0x98,0x28),
                      SET_VIOLET = C565(0x9a,0x5c,0xc8), SET_RED = C565(0xdc,0x40,0x40);

void renderSettingsMain() {
  menuPage(T(S_SETTINGS));
  menuRow(0, IC_EYE, SET_BLUE, T(S_DISPLAY_LABEL), tr6("Tema, marco, caja, arenas","Theme, frame, box, gyms","Theme, cadre, boite, arenes","Design, Rahmen, Box, Arenen","Tema, cornice, box, palestre","Tema, moldura, caixa, arenas"), nullptr);
  menuRow(1, IC_NOTE, SET_VIOLET, T(S_SOUND_LABEL), tr6("Musica y volumen","Music and volume","Musique et volume","Musik und Lautstaerke","Musica e volume","Musica e volume"), nullptr);
  menuRow(2, IC_GEAR, SET_GREEN, generalLabel(), tr6("Hora, idioma, ahorro","Time, language, power","Heure, langue, economie","Zeit, Sprache, Energie","Ora, lingua, risparmio","Hora, idioma, economia"), nullptr);
  menuRow(3, IC_HELP, SET_GOLD, HELP_WORD[gLang < LANG_COUNT ? gLang : LANG_EN], tr6("Como jugar","How to play","Comment jouer","So wird gespielt","Come si gioca","Como jogar"), nullptr);
  cardNav(false); gfx->flush();
}
void renderDisplaySettings() {
  menuPage(T(S_DISPLAY_LABEL));
  menuRow(0, IC_MOON, SET_VIOLET, tr6("MODO OSCURO","DARK MODE","MODE SOMBRE","DUNKELMODUS","TEMA SCURO","MODO ESCURO"), nullptr, nullptr, darkMode ? ROW_ON : ROW_OFF);
  menuRow(1, IC_FRAME, SET_GOLD, displayFrameLabel(), nullptr, frameTemplateName(pet.collectionFrame));
  char v[12]; snprintf(v, sizeof(v), "%u/%u", (unsigned)(pet.boxBackground + 1), (unsigned)BOX_BG_COUNT);
  menuRow(2, IC_BOX, SET_BLUE, displayBoxLabel(), nullptr, v);
  menuRow(3, IC_GYM, SET_RED, displayArenaLabel(), nullptr,
          gymPlace == 0 ? tr6("CENTRO","CENTER","AU CENTRE","MITTE","CENTRO","CENTRO") : gymPlace == 1 ? tr6("LATERAL","SIDE","SUR LE COTE","SEITE","LATERALE","LATERAL")
                                                                                          : tr6("OCULTA","HIDDEN","MASQUEES","VERSTECKT","NASCOSTA","OCULTA"));
  cardNav(false); gfx->flush();
}
void renderGeneralSettings() {
  menuPage(generalLabel());
  char v[8]; snprintf(v, sizeof(v), "%02d:%02d", clockH, clockM);
  menuRow(0, IC_CLOCK, SET_BLUE, T(S_HOUR), nullptr, v);
  menuRow(1, IC_GLOBE, SET_GREEN, tr6("IDIOMA","LANGUAGE","LANGUE","SPRACHE","LINGUA","IDIOMA"), nullptr, tr6("ESPANOL","ENGLISH","FRANCAIS","DEUTSCH","ITALIANO","PORTUGUES"));
  menuRow(2, IC_LEAF, SET_GOLD, T(S_POWER_SAVE_LABEL), nullptr, nullptr, powerSave ? ROW_ON : ROW_OFF);
  menuRow(3, IC_TRASH, SET_RED, T(S_RESET), nullptr, nullptr);
  cardNav(false); gfx->flush();
}
void renderSoundSettings() {
  menuPage(T(S_SOUND_LABEL));
  const bool music = audioMusicEnabled(); const uint8_t vol = audioVolume();
  menuRow(0, IC_NOTE, SET_VIOLET, tr6("MUSICA","MUSIC","MUSIQUE","MUSIK","MUSICA","MUSICA"), nullptr, nullptr, music ? ROW_ON : ROW_OFF);
  cardPanel(50, 164, 366, 104, cardTrack());
  cardText(tr6("VOLUMEN","VOLUME","VOLUME","LAUTSTAERKE","VOLUME","VOLUME"), 68, 178, 2, uiInk());
  char v[8]; snprintf(v, sizeof(v), "%u%%", vol); cardTextR(v, 398, 178, 2, cardSub());
  cardGauge(76, 218, 314, 16, vol, 100, SET_GREEN);
  const int k = 76 + (int)(314UL * vol / 100UL);
  gfx->fillCircle(k, 228, 16, cardShadow()); gfx->fillCircle(k, 226, 16, UI_WHITE); gfx->fillCircle(k, 226, 8, SET_GREEN);
  cardNav(false); gfx->flush();
}
void renderTimeSettings() {
  menuPage(T(S_SET_TIME));
  for (uint8_t i = 0; i < 2; i++) {
    const int x = i ? 240 : 80; char v[4]; snprintf(v, sizeof(v), "%02d", i ? clockM : clockH);
    cardPanel(x, 102, 146, 184, cardTrack());
    cardTextC(T(i ? S_MIN : S_HOUR), x + 73, 114, 2, cardSub());
    cardTextC(v, x + 76, 142, 6, uiInk());
    for (uint8_t k = 0; k < 2; k++) {
      const int bx = x + 10 + k * 66;
      gfx->fillRoundRect(bx, 218, 60, 54, 13, cardDeep(SET_BLUE, 5)); gfx->fillRoundRect(bx, 214, 60, 54, 13, SET_BLUE);
      cardTextC(k ? "+" : "-", bx + 32, 226, 4, UI_WHITE);
    }
  }
  cardButton(304, T(S_VALIDATE), IC_CHECK, SET_GREEN);
  cardNav(false); gfx->flush();
}
void renderResetSettings() {
  menuPage(T(S_RESET));
  cardPanel(56, 106, 354, 160, SET_RED);
  gfx->fillRoundRect(57, 107, 352, 158, 13, darkMode ? C565(0x33,0x14,0x20) : C565(0xfd,0xe9,0xe8));
  cardBadge(CX - 26, 122, 52, IC_WARN, SET_RED);
  const char *w = T(S_RESET_WARNING); cardTextC(w, CX, 192, cardFit(w, 336, 2), uiInk());
  cardTextC(tr6("Todo se perdera","Everything will be lost","Tout sera perdu","Alles geht verloren","Perderai tutto","Tudo sera perdido"), CX, 224, 2, darkMode ? C565(0xff,0x9a,0x94) : C565(0xa8,0x24,0x24));
  gfx->fillRoundRect(64, 294, 338, 46, 14, cardDeep(SET_RED, 5)); gfx->fillRoundRect(64, 290, 338, 46, 14, SET_RED);
  const char *c = T(S_RESET_CONFIRM); cardTextC(c, CX, 305, cardFit(c, 320, 2), UI_WHITE);
  cardNav(false, T(S_LAN_CANCEL)); gfx->flush();
}
void renderFrameSettings() {
  menuPage(displayFrameLabel());
  cardStage(140, 106, 186, 180);
  drawCollectionFrame(CX, 194, 72, pet.collectionFrame);
  if (!pet.isEgg() && pmd.loaded) { cardGroundShadow(CX, 236, 42); drawPmdAct(PMD_IDLE, CX, 238, millis(), true, false, 3); }
  else drawCleanPokeball(CX, 194, 30);
  menuArrows();
  cardTextC(frameTemplateName(pet.collectionFrame), CX, 300, 2, uiInk());
  char v[14]; snprintf(v, sizeof(v), "%u/%u", (unsigned)(pet.collectionFrame + 1), (unsigned)pet.unlockedCollectionFrameCount());
  cardTextC(v, CX, 326, 2, cardSub());
  cardNav(false); gfx->flush();
}
void renderBoxBackgroundSettings() {
  menuPage(displayBoxLabel());
  gfx->fillRoundRect(75, 101, 316, 232, 12, cardShadow());
  drawBoxBackgroundAsset(boxBgPreview, 83, 105, 2);
  gfx->drawRect(82, 104, 302, 218, cardTrack());
  menuArrows();
  char v[12]; snprintf(v, sizeof(v), "%u/%u", (unsigned)(boxBgPreview + 1), (unsigned)BOX_BG_COUNT);
  cardPanel(CX - 44, 286, 88, 28, cardTrack()); cardTextC(v, CX, 293, 2, uiInk());
  cardNav(false, T(S_VALIDATE)); gfx->flush();
}

// ---- aide ----
void renderHelp() {
  helpDirty = false;
  if (helpPage >= HELP_VISIBLE_COUNT) helpPage = 0;
  gfx->fillScreen(uiBg());
  const uint8_t lang = gLang < LANG_COUNT ? (uint8_t)gLang : (uint8_t)LANG_EN;
  const bool testPage = helpPage >= HELP_PAGE_COUNT;
  cardHeader(testPage ? "TEST" : HELP_TITLES[lang][helpPage], 74);
  if (!testPage) {
    static const uint8_t icons[HELP_PAGE_COUNT] = { IC_CARE, IC_MOON, IC_PAD, IC_SWORD, IC_BOOK, IC_BAG };
    cardPanel(36, 108, 394, 236, cardTrack());
    for (uint8_t i = 0; i < HELP_LINE_COUNT; i++) {
      const char *line = HELP_LINES[lang][helpPage][i];
      const int y = 121 + i * 37;
      if (i) gfx->drawFastHLine(62, y - 9, 342, cardTrack());
      cardTextC(line, CX, y + 2, 2, uiInk());
    }
    cardBadge(CX - 17, 70, 34, icons[helpPage], cardAccent());
  }
#ifdef POKETAMA_TEST_MENU
  else {
    const char *labels[] = {"OUVRIR LE CLAVIER","ENERGIE 100%","+3 SUPER BALL","+3 HYPER BALL","+1 MASTER BALL","FINIR EXPEDITION","TOUS LES POKEMON","TOUTES LES ARENES","QUITTER LE TEST"};
    for (int i = 0; i < (pet.testSession ? 8 : 1); i++) {
      const int y = 101 + i * 29;
      gfx->fillRoundRect(89, y, 288, 26, 8, uiPanel()); cardTextC(labels[pet.testSession ? i + 1 : 0], CX, y + 5, 2, uiInk());
    }
    cardTextC(pet.testSession ? "OK POUR JOUER SANS SAUVER" : testPasswordRejected ? "MOT DE PASSE INCORRECT" : "TEST-2 UNIQUEMENT", CX, 340, 1, cardSub());
  }
#endif
  cardNav(true); cardDots(helpPage, HELP_VISIBLE_COUNT);
  gfx->flush();
}

// ---- popup des arenes, par-dessus l'accueil assombri ----
static int arenaRowY(uint8_t i) { return 134 + i * 68; }
int8_t arenaPopupHit(int16_t x, int16_t y) {   // 0 Kanto, 1 Johto, 2 Hoenn, 3 fermer
  if (y >= 340 && y <= 392 && x >= 140 && x <= 326) return 3;
  if (x < 72 || x > 394) return -1;
  for (uint8_t i = 0; i < 3; i++) if (y >= arenaRowY(i) && y < arenaRowY(i) + 60) return i;
  return -1;
}
// Cadre commun des fenetres : fond assombri, bandeau colore avec son objet.
static void menuPopup(int y, int h, const char *title, uint8_t item) {
  uint16_t *fb = gfx->getFramebuffer();
  for (uint32_t i = 0; i < (uint32_t)LCD_WIDTH * LCD_HEIGHT; i++) fb[i] = ((fb[i] >> 1) & 0x7BEF);
  const uint16_t edge = darkMode ? cardGlow() : cardAccent(), head = darkMode ? uiPanel2() : cardDeep(cardAccent(), 1);
  gfx->fillRoundRect(56, y + 4, 354, h, 26, cardShadow());
  gfx->fillRoundRect(56, y, 354, h, 26, uiBg());
  gfx->fillRoundRect(56, y, 354, 50, 26, head);
  gfx->fillRect(56, y + 26, 354, 24, head);
  if (darkMode) gfx->fillRect(56, y + 48, 354, 3, edge);
  gfx->drawRoundRect(56, y, 354, h, 26, edge); gfx->drawRoundRect(57, y + 1, 352, h - 2, 25, edge);
  const int tw = strlen(title) * 18 + 34;
  cardItem(CX - tw / 2 + 12, y + 25, item, 2, UI_WHITE); cardText(title, CX - tw / 2 + 36, y + 15, 3, UI_WHITE);
}
static void menuPopupClose(int y) {
  const char *label = tr6("CERRAR","CLOSE","FERMER","ENDE","CHIUDI","FECHAR");
  if (darkMode) { const uint16_t edge = cardGlow(); cardPanel(148, y + 2, 170, 38, edge); cardTextC(label, CX, y + 14, 2, edge); return; }
  gfx->fillRoundRect(148, y + 4, 170, 38, 13, cardDeep(cardAccent(), 5)); gfx->fillRoundRect(148, y, 170, 38, 13, cardDeep(cardAccent(), 1));
  cardTextC(label, CX, y + 12, 2, UI_WHITE);
}
void renderArenaPopup() {
  menuPopup(76, 316, displayArenaLabel(), IT_GYM);
  const uint16_t cols[3] = { C565(0xe0,0x50,0x3c), C565(0xe0,0x9c,0x24), C565(0x3c,0x9c,0x60) };
  for (uint8_t i = 0; i < 3; i++) {
    const int y = arenaRowY(i);
    const uint8_t n = arenaBadgeCount(i);
    const bool open = regionOpen(i) || testArenasAvailable();
    cardPanel(72, y, 322, 58, open ? cols[i] : cardTrack());
    cardBadge(80, y + 9, 40, open ? IC_GYM : IC_LOCK, open ? cols[i] : cardTrack());
    cardText(REGION_NAMES[i], 132, y + 10, 2, open ? uiInk() : cardSub());
    char v[12]; snprintf(v, sizeof(v), "%u/8", n);
    cardTextR(v, 380, y + 10, 2, cardSub());
    if (open) cardGauge(132, y + 36, 248, 10, n, 8, cols[i]);
    else {
      char need[40];
      snprintf(need, sizeof(need), tr6("Termina %s primero","Finish %s first","Termine %s d'abord","Erst %s abschliessen","Prima completa %s","Termina %s primeiro"), i == 1 ? "Kanto" : "Johto");
      cardText(need, 132, y + 36, 1, cardSub());
    }
  }
  menuPopupClose(342);
}

#ifdef POKETAMA_LOCAL_PLAY
// ---- mode local ---- (zones tactiles : LOCAL_* dans TamaPoke.ino)
static void localRow(int y, uint8_t icon, uint16_t c, const char *label, const char *sub) {
  cardPanel(72, y, 322, LOCAL_ROW_H, c);
  cardBadge(82, y + 8, 46, icon, c);
  cardText(label, 142, y + 13, 2, uiInk());
  cardText(sub, 142, y + 38, 1, cardSub());
  for (int i = 0; i < 3; i++) gfx->drawLine(366 + i, y + 22, 375 + i, y + 31, c), gfx->drawLine(375 + i, y + 31, 366 + i, y + 40, c);
}
void renderLocalMenu() {
  menuPopup(88, 278, tr6("MODO LOCAL","LOCAL MODE","MODE LOCAL","LOKALMODUS","MODO LOCALE","MODO LOCAL"), IT_GLOBE);
  localRow(LOCAL_TRADE_Y, IC_BALL, C565(0x34,0x78,0xc4), tr6("INTERCAMBIO","TRADE","ECHANGE","TAUSCH","SCAMBIO","TROCA"),
           tr6("Cambia un Pokemon","Swap a Pokemon","Echange un Pokemon","Tausche ein Pokemon","Scambia un Pokemon","Troque um Pokemon"));
  localRow(LOCAL_DUEL_Y, IC_FIST, C565(0xe0,0x50,0x3c), tr6("COMBATE","BATTLE","COMBAT","KAMPF","LOTTA","BATALHA"),
           tr6("Desafia a un amigo","Challenge a friend","Defie un ami","Fordere Freunde heraus","Sfida un amico","Desafie um amigo"));
  menuPopupClose(LOCAL_CLOSE_Y);
}
// Salon : les PokeTama trouvees autour, celle choisie est cochee.
static void localPeer(int y, const char *name, bool chosen) {
  const uint16_t c = chosen ? C565(0x34,0x96,0x58) : *name ? C565(0x34,0x78,0xc4) : cardTrack();
  cardPanel(72, y, 322, LOCAL_PEER_H, c);
  if (!*name) return;
  if (chosen) gfx->drawRoundRect(73, y + 1, 320, LOCAL_PEER_H - 2, 13, c);
  cardBadge(80, y + 7, 36, chosen ? IC_CHECK : IC_BALL, c);
  const uint8_t s = cardFit(name, 252, 2);
  cardText(name, 128, y + LOCAL_PEER_H / 2 - 4 * s, s, uiInk());
}
void renderLocalLobby(bool trade, const char *first, const char *second, const char *selection) {
  menuPopup(88, 278, trade ? tr6("INTERCAMBIO","TRADE","ECHANGE","TAUSCH","SCAMBIO","TROCA") : tr6("COMBATE","BATTLE","COMBAT","KAMPF","LOTTA","BATALHA"),
            trade ? IT_GLOBE : IT_GLOVE);
  cardTextC(*first ? tr6("Elige a tu amigo","Choose your friend","Choisis ton ami","Waehle deinen Freund","Scegli il tuo amico","Escolha seu amigo")
                   : tr6("Buscando...","Searching...","Recherche...","Suche...","Ricerca...","Procurando..."), CX, 150, 2, uiInk());
  const bool one = *first && !strcmp(selection, first), two = *second && !strcmp(selection, second);
  localPeer(LOCAL_PEER_Y1, first, one);
  localPeer(LOCAL_PEER_Y2, second, two);
  battleKey(LOCAL_BACK_X, LOCAL_KEYS_Y, LOCAL_KEY_W, 46, tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"), C565(0x66,0x70,0x88));
  battleKey(LOCAL_OK_X, LOCAL_KEYS_Y, LOCAL_KEY_W, 46, tr6("CONFIRMAR","CONFIRM","CONFIRMER","OKAY","CONFERMA","CONFIRMAR"),
            one || two ? C565(0x34,0x96,0x58) : darkMode ? C565(0x34,0x3e,0x56) : C565(0xa8,0xa8,0xae));
}
#endif

// ---- Boite ----
// Onglets TOUS / FAVORI 1 / FAVORI 2 / SHINY ; l'ordre suit boxFavoriteView.
static int boxTabX(uint8_t i) { return 59 + i * 88; }
static int boxCellX(uint8_t i) { return 75 + (i % 4) * 80; }
static int boxCellY(uint8_t i) { return 128 + (i / 4) * 82; }
int8_t boxTabAt(int16_t x, int16_t y) {
  if (y < 84 || y > 122 || x < 59 || x >= 59 + 4 * 88) return -1;
  return (x - 59) / 88;
}
int8_t boxCellAt(int16_t x, int16_t y) {
  for (uint8_t i = 0; i < BOX_ROWS; i++)
    if (x >= boxCellX(i) && x < boxCellX(i) + 76 && y >= boxCellY(i) && y < boxCellY(i) + 76) return i;
  return -1;
}
static const char *boxTeamName(uint8_t team) {
  return team ? tr6("EQUIPO 2","TEAM 2","FAVORI 2","TEAM 2","TEAM 2","EQUIPE 2") : tr6("EQUIPO 1","TEAM 1","FAVORI 1","TEAM 1","TEAM 1","EQUIPE 1");
}
static void boxPopupButton(int x, int y, int w, const char *label, uint16_t c, bool filled) {
  if (filled) {
    gfx->fillRoundRect(x, y + 4, w, 40, 13, cardDeep(c, 5)); gfx->fillRoundRect(x, y, w, 40, 13, c);
    cardTextC(label, x + w / 2, y + 13, cardFit(label, w - 12, 2), UI_WHITE);
  } else { cardPanel(x, y, w, 40, cardTrack()); cardTextC(label, x + w / 2, y + 13, cardFit(label, w - 12, 2), uiInk()); }
}
static void renderBoxPopup() {
  const int16_t dex = boxSelectionDex;
  const DexEntry &d = DEX_TBL[dex];
  uint16_t *fb = gfx->getFramebuffer();
  for (uint32_t i = 0; i < (uint32_t)LCD_WIDTH * LCD_HEIGHT; i++) fb[i] = (fb[i] >> 1) & 0x7BEF;
  const uint16_t edge = d.accent, head = darkMode ? uiPanel2() : cardDeep(d.accent, 1);
  gfx->fillRoundRect(56, 68, 354, 292, 24, cardShadow());
  gfx->fillRoundRect(56, 64, 354, 292, 24, uiBg());
  gfx->fillRoundRect(56, 64, 354, 44, 24, head); gfx->fillRect(56, 88, 354, 20, head);
  if (darkMode) gfx->fillRect(56, 106, 354, 3, edge);
  gfx->drawRoundRect(56, 64, 354, 292, 24, edge); gfx->drawRoundRect(57, 65, 352, 290, 23, edge);
  char v[32]; snprintf(v, sizeof(v), "%s%s", boxSelectionShiny ? "*" : "", dexName(dex));
  cardTextC(v, CX, 76, 3, UI_WHITE);

  // Scene : le Pokemon entier, ses types et son numero.
  gfx->fillRoundRect(68, 116, 330, 132, 16, darkMode ? C565(0x22,0x2d,0x48) : lerp565(d.accent, UI_WHITE, 14, 18));
  gfx->fillRoundRect(68, 196, 330, 52, 16, darkMode ? C565(0x2e,0x3c,0x5e) : lerp565(d.accent, UI_WHITE, 11, 18));
  const uint16_t shade = darkMode ? C565(0x0a,0x0e,0x1a) : cardDeep(lerp565(d.accent, UI_WHITE, 9, 18), 4);
  for (int r = -6; r <= 6; r++) { const int k = (int)(48 * sqrtf(1.0f - r * r / 49.0f)); gfx->drawFastHLine(CX - k, 238 + r, k * 2, shade); }
  if (galleryPmd.loaded) drawPmdActM(galleryPmd, PMD_IDLE, CX, 240, 0, true, false, 3, dex);
  else {
    const uint8_t *thumb = (boxSelectionShiny ? shinyThumbs : thumbs).get(dex);
    if (!thumb) thumb = thumbs.get(dex);
    if (thumb) drawBoxSelectionThumbCentered(thumb, dex, CX, 240);
  }
  cardTypeChip(78, 124, d.type1); if (d.type2) cardTypeChip(78, 146, d.type2);
  snprintf(v, sizeof(v), "N.%03u", displayedDexNumber(dex)); cardTextR(v, 388, 126, 1, cardSub());

  if (boxSelectionId) {                        // exemplaire en double : surnom et niveau
    StoredPetProfile profile{};
    pet.readCaptureProfile(boxSelectionId, dex, profile);
    profile.nick[sizeof(profile.nick) - 1] = 0;
    const unsigned level = min(uint32_t(MAX_LEVEL), 1u + profile.ageMinutes / MINUTES_PER_LEVEL);
    char lv[14]; snprintf(lv, sizeof(lv), T(S_LVL_FMT), level);
    snprintf(v, sizeof(v), "%s%s%s", profile.nick, profile.nick[0] ? "  " : "", lv);
    cardTextC(v, CX, 268, cardFit(v, 320, 2), uiInk());
  } else for (uint8_t i = 0; i < 2; i++) {     // equipes favorites
    const bool on = pet.isBoxFavorite(i, dex); const int x = i ? 240 : 82;
    const uint16_t gold = C565(0xe8,0xa2,0x2c);
    cardPanel(x, 254, 144, 38, on ? gold : cardTrack());
    if (on) gfx->fillRoundRect(x + 1, 255, 142, 36, 13, cardTint(gold));
    cardIcon(x + 11, 267, IC_STAR, 1, on ? gold : cardSub());
    cardText(boxTeamName(i), x + 30, 265, cardFit(boxTeamName(i), 108, 2), on ? uiInk() : cardSub());
  }
  boxPopupButton(82, 302, 144, T(S_LAN_BACK), cardSub(), false);
  boxPopupButton(240, 302, 144, T(S_CARE_ACTION), C565(0x3c,0x9c,0x60), true);
}
void renderCardBox() {
  const bool favorites = boxFavoriteView == 1 || boxFavoriteView == 2;
  const uint16_t pages = favorites ? 1 : boxPageCount();
  if (boxPage >= pages) boxPage = pages - 1;
  // Le fond choisi reste visible derriere la grille ; bas de page uni pour la navigation.
  const uint16_t line = darkMode ? cardGlow() : cardAccent();
  if (darkMode) {                              // fond tamise en mode sombre
    uint16_t *fb = gfx->getFramebuffer();
    for (uint32_t i = 0; i < (uint32_t)LCD_WIDTH * 344; i++) fb[i] = ((fb[i] >> 2) & 0x39E7) + ((fb[i] >> 3) & 0x18E3);
  }
  gfx->fillRect(0, 346, 466, 120, uiBg()); gfx->fillRect(0, 344, 466, 3, line);
  cardHeader(nullptr, 62);
  const char *title = favorites ? boxTeamName(boxFavoriteView - 1) : boxFavoriteView == 3 ? tr6("CAJA SHINY","SHINY BOX","BOITE SHINY","SHINY-BOX","BOX SHINY","CAIXA SHINY") : T(S_BOX);
  cardTextC(title, CX + 2, 24, 3, darkMode ? cardShadow() : cardDeep(cardAccent(), 6)); cardTextC(title, CX, 22, 3, UI_WHITE);
  char v[24];
  if (favorites) snprintf(v, sizeof(v), "%u/8", pet.boxFavoriteCount(boxFavoriteView - 1));
  else snprintf(v, sizeof(v), T(S_CAUGHT_COUNT_FMT), (unsigned)boxEntryCount());
  cardTextC(v, CX, 51, 2, UI_WHITE);

  for (uint8_t i = 0; i < 4; i++) {
    const int x = boxTabX(i); const bool on = boxFavoriteView == i;
    const char *t = i == 0 ? tr6("TODOS","ALL","TOUS","ALLE","TUTTI","TODOS") : i == 3 ? "SHINY" : i == 1 ? "FAV 1" : "FAV 2";
    gfx->fillRoundRect(x, 90, 84, 30, 12, cardShadow());
    gfx->fillRoundRect(x, 87, 84, 30, 12, on ? (darkMode ? cardTile() : cardDeep(cardAccent(), 1)) : uiPanel());
    gfx->drawRoundRect(x, 87, 84, 30, 12, on ? line : cardTrack());
    cardTextC(t, x + 42, 95, cardFit(t, 78, 2), on ? UI_WHITE : uiInk());
  }

  bool empty = true;
  for (uint8_t i = 0; i < BOX_ROWS; i++) {
    const int x = boxCellX(i), y = boxCellY(i);
    const BoxEntry entry = boxDisplayedEntryAt(boxPage * BOX_ROWS + i);
    const int16_t dex = entry.dex;
    if (dex <= 0) {                            // emplacement libre
      gfx->drawRoundRect(x, y, 76, 76, 13, uiPanel()); gfx->drawRoundRect(x + 1, y + 1, 74, 74, 12, uiPanel());
      continue;
    }
    empty = false;
    const uint16_t accent = DEX_TBL[dex].accent;
    gfx->fillRoundRect(x, y + 4, 76, 74, 13, cardShadow());
    gfx->fillRoundRect(x, y, 76, 76, 13, uiPanel());
    gfx->fillRoundRect(x + 4, y + 4, 68, 68, 10, darkMode ? C565(0x22,0x2d,0x48) : lerp565(accent, UI_WHITE, 14, 18));
    gfx->drawRoundRect(x, y, 76, 76, 13, accent); gfx->drawRoundRect(x + 1, y + 1, 74, 74, 12, accent);
    const uint8_t *thumb = (entry.shiny ? shinyThumbs : thumbs).get(dex);
    if (!thumb) thumb = thumbs.get(dex);
    if (thumb) drawMiniature(thumb, x + 38, y + 38, 68, 2, false);
    if (entry.shiny) cardItem(x + 63, y + 13, IT_STAR, 1, accent);
  }
  if (empty) {
    const char *t = favorites ? tr6("Toca un Pokemon para anadirlo","Tap a Pokemon to add it","Touche un Pokemon et ajoute-le","Pokemon antippen, zufuegen","Tocca un Pokemon e aggiungilo","Toca num Pokemon e adiciona") : T(S_NO_CATCHES);
    cardPanel(48, 190, 370, 40, cardTrack()); cardTextC(t, CX, 203, cardFit(t, 356, 2), uiInk());
  }
  if (pages > 1) {
    snprintf(v, sizeof(v), T(S_PAGE_FMT), boxPage + 1, pages);
    const int w = strlen(v) * 12 + 28;
    gfx->fillRoundRect(CX - w / 2, 306, w, 28, 14, uiPanel()); gfx->drawRoundRect(CX - w / 2, 306, w, 28, 14, line);
    cardTextC(v, CX, 313, 2, uiInk());
  }
  if (boxSelectionDex > 0) renderBoxPopup();
}
