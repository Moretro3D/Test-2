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

static const char *bagWord() { return tr6("MOCHILA","BAG","SAC","BEUTEL","ZAINO","MOCHILA"); }
// ---- menu principal : une entree par famille de pages ----
void renderCardHub() {
  cardHeader(tr6("MENU","MENU","MENU","MENUE","MENU","MENU"), 74);
  menuTile(0, IC_BALL,   C565(0xe0,0x50,0x3c), "POKEMON", nullptr);
  menuTile(1, IC_SWORD,  C565(0x40,0x82,0xcc), T(S_BATTLE), nullptr);
  menuTile(2, IC_BOOK,   C565(0x9a,0x5c,0xc8), T(S_COLLECTION), nullptr);
  menuTile(3, IC_GLOBE,  C565(0x3c,0x9c,0x60), tr6("AVENTURA","ADVENTURE","AVENTURE","ABENTEUER","AVVENTURA","AVENTURA"), nullptr);
  menuTile(4, IC_BAG,    C565(0xe8,0x98,0x28), bagWord(), nullptr);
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
  if (item == IT_GYM) drawSideIcon(SIDE_GYM, CX - tw / 2 + 12, y + 25); else cardItem(CX - tw / 2 + 12, y + 25, item, 2, UI_WHITE); cardText(title, CX - tw / 2 + 36, y + 15, 3, UI_WHITE);
}

// ---- baies ----
static uint16_t berryColor(uint8_t b) {
  static const uint16_t C[BERRY_COUNT] = { C565(0xd8,0x3c,0x34), C565(0x8a,0x50,0xc4), C565(0x34,0x9c,0x48), C565(0xec,0xb0,0x28), C565(0xe0,0x58,0x94), C565(0x2c,0x74,0xc8) };
  return C[b < BERRY_COUNT ? b : 0];
}
static uint8_t berryItem(uint8_t b) { static const uint8_t I[BERRY_COUNT] = { IT_BERRY, IT_BERRY_LONG, IT_BERRY_DUO, IT_BERRY, IT_BERRY_LONG, IT_BERRY_DUO }; return I[b < BERRY_COUNT ? b : 0]; }
static const char *berryName(uint8_t b) {
  switch (b) {
    case BERRY_ATK:  return tr6("LICHI","LIECHI","LICHII","LYDZI","LICI","LIECHI");
    case BERRY_DEF:  return tr6("GONLAN","GANLON","LINGAN","LINGAN","LONGAN","GANLON");
    case BERRY_FRESH: return tr6("ASLAC","SALAC","SAILAK","SALKA","SALAK","SALAC");
    case BERRY_CALM: return tr6("ZIDRA","SITRUS","SITRUS","TSITRU","CEDRO","SITRUS");
    case BERRY_LUCK: return tr6("ZONLAN","LANSAT","LANSAT","LANSAT","LANGSA","LANSAT");
    default:         return "ENIGMA";
  }
}
static const char *berryEffect(uint8_t b) {
  switch (b) {
    case BERRY_ATK:  return tr6("Ataque +15%","Attack +15%","Attaque +15%","Angriff +15%","Attacco +15%","Ataque +15%");
    case BERRY_DEF:  return tr6("Defensa +15%","Defense +15%","Defense +15%","Abwehr +15%","Difesa +15%","Defesa +15%");
    case BERRY_FRESH: return tr6("Sin cansancio","No fatigue","Sans fatigue","Keine Ermuedung","Niente fatica","Sem cansaco");
    case BERRY_CALM: return tr6("Barras lentas","Slower gauges","Jauges lentes","Langsame Balken","Barre lente","Barras lentas");
    case BERRY_LUCK: return tr6("Captura +10%","Catch +10%","Capture +10%","Fang +10%","Cattura +10%","Captura +10%");
    default:         return tr6("Mas botin","More loot","Plus de butin","Mehr Beute","Piu bottino","Mais achados");
  }
}
static void berryTime(char *out, size_t size, uint16_t minutes) {
  if (minutes >= 60) snprintf(out, size, minutes % 60 ? "%uh%02u" : "%uh", minutes / 60, minutes % 60);
  else snprintf(out, size, "%umin", minutes);
}
// Bonus en cours, a droite du niveau sur l'accueil (place par drawHomeIdentity).
int berryChipWidth() {
  char v[10]; berryTime(v, sizeof(v), pet.berryMinutesLeft());
  return 36 + (int)strlen(v) * 6;
}
void drawBerryChip(int x) {
  const uint8_t b = pet.activeBerry; const uint16_t c = berryColor(b);
  char v[10]; berryTime(v, sizeof(v), pet.berryMinutesLeft());
  const int w = berryChipWidth();
  gfx->fillRoundRect(x, 66, w, 24, 12, cardDeep(c, 5)); gfx->fillRoundRect(x, 64, w, 24, 12, c);
  gfx->fillCircle(x + 12, 76, 10, UI_WHITE); cardItem(x + 12, 76, berryItem(b), 1, c);
  cardText(v, x + 26, 73, 1, UI_WHITE);
}

// ---- soins ---- (zones tactiles : CARE_* dans TamaPoke.ino)
static const uint8_t REMEDY_ITEMS[REMEDY_COUNT] = { IT_MEDICINE, IT_ANTIDOTE, IT_POTION };
static uint16_t ailmentColor(uint8_t a) {
  return a == AIL_SICK ? C565(0x3c,0x9c,0x60) : a == AIL_POISON ? C565(0x8a,0x4c,0xc0) : C565(0xd8,0x8a,0x20);
}
const char *ailmentName(uint8_t a) {
  return a == AIL_SICK ? tr6("ENFERMO","SICK","MALADE","KRANK","MALATO","DOENTE")
       : a == AIL_POISON ? tr6("ENVENENADO","POISONED","EMPOISONNE","VERGIFTET","AVVELENATO","ENVENENADO")
       : tr6("AGOTADO","WORN OUT","EPUISE","ERSCHOEPFT","ESAUSTO","EXAUSTO");
}
static const char *remedyName(uint8_t i) {
  return i == 0 ? tr6("MEDICINA","MEDICINE","MEDICAMENT","MEDIZIN","MEDICINA","REMEDIO")
       : i == 1 ? tr6("ANTIDOTO","ANTIDOTE","ANTIDOTE","GEGENGIFT","ANTIDOTO","ANTIDOTO")
       : tr6("POCION","POTION","POTION","TRANK","POZIONE","POCAO");
}
static const char *remedyUse(uint8_t i) {
  return i == 0 ? tr6("Cura la enfermedad","Cures sickness","Soigne la maladie","Heilt Krankheit","Cura la malattia","Cura a doenca")
       : i == 1 ? tr6("Cura el veneno","Cures poison","Soigne le poison","Heilt Vergiftung","Cura il veleno","Cura o veneno")
       : tr6("Quita el agotamiento","Restores strength","Soigne l'epuisement","Gibt Kraft zurueck","Ridona le forze","Devolve as forcas");
}
// Pastille de l'accueil, sous le nom : un toucher ouvre la page concernee.
static void homePill(const char *label, uint8_t item, uint16_t c) {
  const int w = strlen(label) * 12 + 58, x = CX - w / 2;
  gfx->fillRoundRect(x, CARE_PILL_Y + 3, w, 32, 16, cardDeep(c, 5));
  gfx->fillRoundRect(x, CARE_PILL_Y, w, 32, 16, c);
  gfx->fillCircle(x + 18, CARE_PILL_Y + 16, 13, UI_WHITE);
  cardItem(x + 18, CARE_PILL_Y + 16, item, 1, c);
  cardText(label, x + 40, CARE_PILL_Y + 9, 2, UI_WHITE);
}
void drawLootPill() { homePill(tr6("BOTIN LISTO","LOOT READY","BUTIN PRET","BEUTE DA","BOTTINO QUI","ACHADOS AQUI"), IT_GIFT, C565(0xd8,0x8a,0x20)); }
void drawAwayHome(int ground, bool night) {
  const uint16_t wood = night ? C565(0x7a,0x54,0x3a) : C565(0xb8,0x80,0x4c), dark = night ? C565(0x3c,0x28,0x24) : C565(0x5c,0x3c,0x28), light = lerp565(wood, UI_WHITE, 4, 10);
  gfx->fillRect(CX - 8, ground - 44, 16, 46, dark); gfx->fillRect(CX - 4, ground - 44, 8, 42, wood);
  gfx->fillRoundRect(CX - 48, ground - 100, 96, 62, 8, dark); gfx->fillRoundRect(CX - 44, ground - 96, 88, 54, 6, wood);
  gfx->fillRect(CX - 40, ground - 94, 80, 4, light); gfx->fillRect(CX - 44, ground - 70, 88, 3, lerp565(wood, dark, 4, 10));
  cardItem(CX - 16, ground - 69, IT_BACKPACK, 2, C565(0xe0,0x50,0x3c));
  for (int i = 0; i < 3; i++) gfx->fillRect(CX + 8 + i * 6, ground - 76 + i * 4, 6, 6, UI_WHITE), gfx->fillRect(CX + 8 + i * 6, ground - 60 - i * 4, 6, 6, UI_WHITE);
  const uint16_t step = night ? C565(0x10,0x18,0x28) : C565(0x3a,0x4a,0x30);
  for (int i = 0; i < 4; i++) {
    const int x = CX + 66 + i * 30, y = ground - 14 + (i & 1) * 8;
    gfx->fillRect(x, y, 8, 6, step); gfx->fillRect(x + 8, y - 4, 4, 4, step); gfx->fillRect(x + 10, y + 1, 4, 4, step); gfx->fillRect(x + 8, y + 6, 4, 4, step);
  }
}
void renderCare() {
  menuPopup(76, 316, tr6("CUIDADOS","CARE","SOINS","PFLEGE","CURE","CUIDADOS"), IT_HEART);
  char v[52];
  const uint8_t a = pet.ailment;
  if (a) {
    cardTextC(ailmentName(a), CX, 134, 2, ailmentColor(a));
    snprintf(v, sizeof(v), tr6("Se cura durmiendo %u min","Heals with %u min of sleep","Guerit en dormant %u min","%u Min Schlaf heilen","Guarisce dormendo %u min","Cura dormindo %u min"), (unsigned)pet.restMinutesLeft());
  } else {
    cardTextC(tr6("EN PLENA FORMA","IN GREAT SHAPE","EN PLEINE FORME","TOPFIT","IN PIENA FORMA","EM PLENA FORMA"), CX, 134, 2, C565(0x3c,0x9c,0x60));
    snprintf(v, sizeof(v), "%s", pet.fatigue * 3 >= FATIGUE_LIMIT * 2 ? tr6("Empieza a cansarse","Getting tired","Il commence a fatiguer","Wird langsam muede","Inizia a stancarsi","Comeca a cansar")
                                                  : tr6("Nada que curar","Nothing to heal","Rien a soigner","Nichts zu heilen","Niente da curare","Nada para curar"));
  }
  cardTextC(v, CX, 153, 1, cardSub());
  for (uint8_t i = 0; i < REMEDY_COUNT; i++) {
    const int y = CARE_ROW_Y + i * CARE_ROW_STEP;
    const bool match = a == i + 1, use = match && pet.remedies[i];
    const uint16_t c = ailmentColor(i + 1);
    cardPanel(72, y, 322, 46, match ? c : cardTrack());
    if (match) gfx->drawRoundRect(73, y + 1, 320, 44, 13, c);
    gfx->fillRoundRect(80, y + 4, 38, 38, 10, darkMode ? lerp565(c, C565(0x22,0x2d,0x48), 13, 18) : lerp565(c, UI_WHITE, 13, 18));
    cardItem(99, y + 23, REMEDY_ITEMS[i], 2, c);
    cardText(remedyName(i), 130, y + 8, 2, pet.remedies[i] ? uiInk() : cardSub());
    cardText(remedyUse(i), 130, y + 30, 1, cardSub());
    snprintf(v, sizeof(v), "x%u", pet.remedies[i]);
    if (use) {
      gfx->fillRoundRect(300, y + 5, 84, 36, 12, c);
      cardTextC(tr6("CURAR","HEAL","SOIGNER","HEILEN","CURA","CURAR"), 342, y + 9, 1, UI_WHITE); cardTextC(v, 342, y + 21, 2, UI_WHITE);
    } else cardTextR(v, 380, y + 16, 2, cardSub());
  }
  battleKey(CARE_SLEEP_X, CARE_KEYS_Y, CARE_KEY_W, 46, pet.sleeping ? tr6("DESPERTAR","WAKE UP","REVEILLER","WECKEN","SVEGLIA","ACORDAR") : tr6("DORMIR","SLEEP","DORMIR","SCHLAFEN","DORMI","DORMIR"), C565(0x4c,0x62,0xb8));
  battleKey(CARE_CLOSE_X, CARE_KEYS_Y, CARE_KEY_W, 46, tr6("CERRAR","CLOSE","FERMER","ENDE","CHIUDI","FECHAR"), C565(0x66,0x70,0x88));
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
void expeditionBackText(char *out, size_t size, uint32_t now) {
  snprintf(out, size, tr6("Vuelve en %u min","Back in %u min","Retour dans %u min","Zurueck in %u Min","Torna tra %u min","Volta em %u min"),
           (unsigned)((pet.expeditionEndEpoch - now + 59UL) / 60UL));
}
// Fenetre du butin, apres une expedition.
static void renderExpeditionLoot() {
  uint8_t kinds = 0;
  menuPopup(76, 316, tr6("BOTIN","LOOT","BUTIN","BEUTE","BOTTINO","ACHADOS"), IT_GIFT);
  auto row = [&](const char *label, uint8_t n) {
    const int y = 136 + kinds++ * 46; char v[6]; snprintf(v, sizeof(v), "+%u", n);
    cardPanel(84, y, 298, 40, cardTrack()); cardText(label, 140, y + 13, cardFit(label, 190, 2), uiInk()); cardTextR(v, 370, y + 13, 2, C565(0x3c,0x9c,0x60));
    return y + 20;
  };
  if (expeditionLootItem < EXP_ITEM_COUNT) cardArt(111, row(T(expeditionItemText((ExpeditionItem)expeditionLootItem)), 1), 34, expeditionItemIcon((ExpeditionItem)expeditionLootItem), UI_WHITE);
  if (pet.lastClaimBall >= 1 && pet.lastClaimBall <= 3) drawBonusBall(111, row(captureBallName(pet.lastClaimBall), 1), pet.lastClaimBall, 29, 30);
  if (pet.lastClaimRemedy < REMEDY_COUNT) cardItem(111, row(remedyName(pet.lastClaimRemedy), 1), REMEDY_ITEMS[pet.lastClaimRemedy], 2, UI_WHITE);
  if (pet.lastClaimBerry < BERRY_COUNT) {
    char v[24]; snprintf(v, sizeof(v), tr6("BAYA %s","%s BERRY","BAIE %s","%sBEERE","BACCA %s","BAGA %s"), berryName(pet.lastClaimBerry));
    cardItem(111, row(v, pet.lastClaimBerries), berryItem(pet.lastClaimBerry), 2, berryColor(pet.lastClaimBerry));
  }
  battleKey(163, 328, 140, 46, "OK", C565(0x3c,0x9c,0x60));
}
void renderCardExpedition() {
  const uint32_t now = expeditionNowEpoch();
  const uint16_t green = C565(0x3c,0x9c,0x60), grey = C565(0x66,0x70,0x88);
  const bool ready = pet.expeditionReady(now), active = pet.expeditionActive(now), full = pet.expeditionInventoryFull();
  char v[44];
  cardHeader(T(S_EXPEDITION), 74);
  // Le paysage change a chaque depart ; le Pokemon marche tant qu'il explore.
  const uint8_t biome = pet.expeditionEndEpoch ? (pet.expeditionEndEpoch / 60) % 7 : 0;
  drawExpeditionScene(EXP_SCENE_X, EXP_SCENE_Y, EXP_SCENE_W, EXP_SCENE_H, biome, active ? millis() / 45 : 0);
  // Nom du lieu dans le coin, derriere le Pokemon : il ne cache aucune tete.
  // La queue de Rayquaza monte a gauche : pour lui, l'etiquette passe a droite.
  if (active || ready) {
    const int half = 16 + (int)strlen(battleBiomeName(biome)) * 6;
    drawBiomeLabel(biome, battleBiomeName(biome), pet.explorerDex == 384 && active ? EXP_SCENE_X + EXP_SCENE_W - half : EXP_SCENE_X + half, EXP_SCENE_Y + 22);
  }
  drawExplorer(active);
  if (ready) {
    battleKey(58, EXP_ROW_Y, 350, 52, T(S_EXP_CLAIM), green);
  } else if (active) {
    if (expeditionRecallAsk) snprintf(v, sizeof(v), "%s", tr6("Volvera sin botin","He will bring no loot","Il rentrera sans butin","Er kommt ohne Beute","Tornera senza bottino","Volta sem achados"));
    else expeditionBackText(v, sizeof(v), now);
    cardTextC(v, CX, EXP_ROW_Y + 4, 2, uiInk());
    const uint32_t total = (pet.expeditionMinutes ? pet.expeditionMinutes : 60) * 60UL, left = pet.expeditionEndEpoch - now;
    cardGauge(78, EXP_ROW_Y + 28, 310, 14, left < total ? (total - left) / 36 : 0, total / 36, green);
  } else {
    static const uint8_t minutes[3] = { 15, 30, 60 };
    const StrId labels[3] = { S_EXP_15, S_EXP_30, S_EXP_60 };
    const uint16_t cols[3] = { green, C565(0x40,0x82,0xcc), C565(0xc8,0x58,0x3c) };
    for (uint8_t i = 0; i < 3; i++) {
      const int x = 58 + i * 120; const bool ok = pet.canStartExpedition(minutes[i], now);
      gfx->fillRoundRect(x, EXP_ROW_Y + 4, 110, 48, 14, ok ? cardDeep(cols[i], 5) : cardShadow());
      gfx->fillRoundRect(x, EXP_ROW_Y, 110, 48, 14, ok ? cols[i] : cardTrack());
      const uint16_t ink = ok ? UI_WHITE : cardSub();
      cardTextC(T(labels[i]), x + 55, EXP_ROW_Y + 7, 2, ink);
      snprintf(v, sizeof(v), "-%u", Pet::expeditionEnergyCost(minutes[i]));
      cardIcon(x + 28, EXP_ROW_Y + 28, IC_BOLT, 1, ink); cardText(v, x + 44, EXP_ROW_Y + 27, 2, ink);
    }
  }
  // Rappeler demande une confirmation : le butin est perdu.
  if (active) battleKey(EXP_LEFT_X, EXP_KEYS_Y, EXP_KEY_W, 44, expeditionRecallAsk ? tr6("SEGURO ?","SURE ?","VRAIMENT ?","SICHER ?","SICURO ?","CERTEZA ?") : tr6("LLAMAR","RECALL","RAPPELER","RUFEN","RICHIAMA","CHAMAR"), expeditionRecallAsk ? C565(0xd8,0x48,0x40) : grey);
  const char *why = active || ready ? nullptr : full ? T(S_INV_FULL) : pet.tooSick() ? ailmentName(AIL_SICK) : pet.energy < 12 ? T(S_EXHAUSTED) : nullptr;
  if (why) cardTextC(why, EXP_LEFT_X + EXP_KEY_W / 2, EXP_KEYS_Y + 15, cardFit(why, EXP_KEY_W, 2), C565(0xd8,0x48,0x40));
  battleKey(active || why ? EXP_BAG_X : CX - EXP_KEY_W / 2, EXP_KEYS_Y, EXP_KEY_W, 44, bagWord(), C565(0xe8,0x98,0x28));
  if (expeditionLootItem != EXP_ITEM_NONE) renderExpeditionLoot();
}

// ---- sac : quatre poches, dont l'onglet porte l'objet ---- (zones tactiles : BAG_*)
static void bagRow(uint8_t i, uint16_t c, const char *name, const char *sub, const char *count, bool on) {
  const int y = BAG_ROW_Y + i * BAG_ROW_STEP;
  cardPanel(62, y, 342, 46, on ? c : cardTrack());
  gfx->fillRoundRect(70, y + 4, 38, 38, 10, darkMode ? lerp565(c, C565(0x22,0x2d,0x48), 13, 18) : lerp565(c, UI_WHITE, 13, 18));
  cardText(name, 120, y + 8, cardFit(name, 220, 2), on ? uiInk() : cardSub());
  cardText(sub, 120, y + 30, 1, cardSub());
  cardTextR(count, 392, y + 15, 2, on ? uiInk() : cardSub());
}
static void renderBerryPopup() {
  const uint8_t b = bagBerry; const uint16_t c = berryColor(b);
  char v[44], n[10];
  snprintf(v, sizeof(v), tr6("BAYA %s","%s BERRY","BAIE %s","%sBEERE","BACCA %s","BAGA %s"), berryName(b));
  menuPopup(104, 246, "", IT_BERRY);
  gfx->fillRect(CX - 40, 112, 80, 34, darkMode ? uiPanel2() : cardDeep(cardAccent(), 1));
  cardTextC(v, CX, 121, cardFit(v, 320, 3), UI_WHITE);
  gfx->fillRoundRect(80, 170, 64, 64, 16, darkMode ? lerp565(c, C565(0x22,0x2d,0x48), 13, 18) : lerp565(c, UI_WHITE, 13, 18));
  cardItem(112, 202, berryItem(b), 3, c);
  cardText(berryEffect(b), 158, 176, 2, uiInk());
  berryTime(n, sizeof(n), Pet::berryMinutes(b));
  snprintf(v, sizeof(v), tr6("Durante %s","For %s","Pendant %s","Fuer %s","Per %s","Durante %s"), n); cardText(v, 158, 200, 2, cardSub());
  if (pet.berryMinutesLeft()) { snprintf(v, sizeof(v), tr6("Sustituye a %s","Replaces %s","Remplace %s","Ersetzt %s","Sostituisce %s","Substitui %s"), berryName(pet.activeBerry)); cardText(v, 158, 224, 1, C565(0xd8,0x48,0x40)); }
  else if (pet.away() || pet.sleeping) cardText(pet.away() ? tr6("Esta de expedicion","Out exploring","Il est en expedition","Ist unterwegs","E in spedizione","Esta em expedicao") : tr6("Esta durmiendo","Fast asleep","Il dort","Schlaeft gerade","Sta dormendo","Esta dormindo"), 158, 224, 1, C565(0xd8,0x48,0x40));
  battleKey(CARE_SLEEP_X, BERRY_KEYS_Y, CARE_KEY_W, 46, tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"), C565(0x66,0x70,0x88));
  battleKey(CARE_CLOSE_X, BERRY_KEYS_Y, CARE_KEY_W, 46, tr6("COMER","EAT","MANGER","ESSEN","MANGIA","COMER"), pet.berries[b] && !pet.away() && !pet.sleeping ? C565(0x34,0x96,0x58) : darkMode ? C565(0x34,0x3e,0x56) : C565(0xa8,0xa8,0xae));
}
void renderCardBag() {
  char v[12];
  const char *titles[4] = { "BALLS", tr6("CUIDADOS","CARE","SOINS","PFLEGE","CURE","CUIDADOS"), tr6("OBJETOS","ITEMS","SNACKS","SNACKS","OGGETTI","ITENS"), tr6("BAYAS","BERRIES","BAIES","BEEREN","BACCHE","BAGAS") };
  static const uint8_t art[4] = { IC_BALL, IC_CARE, IC_SNACK, IC_BERRY };
  const uint16_t tones[4] = { C565(0xd8,0x40,0x3c), C565(0xe0,0x50,0x78), C565(0xe8,0x98,0x28), C565(0x3c,0x9c,0x60) };
  cardHeader(titles[bagPocket], 74);
  for (uint8_t i = 0; i < 4; i++) {
    const int x = BAG_TAB_X + i * BAG_TAB_STEP; const bool on = i == bagPocket;
    if (on) { gfx->fillRoundRect(x, BAG_TAB_Y + 3, 80, 42, 14, cardDeep(tones[i], 5)); gfx->fillRoundRect(x, BAG_TAB_Y, 80, 42, 14, tones[i]); gfx->fillRoundRect(x + 20, BAG_TAB_Y + 2, 40, 38, 12, lerp565(tones[i], UI_WHITE, 12, 18)); }
    else cardPanel(x, BAG_TAB_Y, 80, 42, cardTrack());
    if (i == 3) cardItem(x + 40, BAG_TAB_Y + 21, IT_BERRY, 2, tones[0]); else cardArt(x + 40, BAG_TAB_Y + 21, 34, art[i], tones[i]);
  }
  const int cy = BAG_ROW_Y + 23;
  if (bagPocket == 0) for (uint8_t i = 0; i < 4; i++) {
    static const char *const RATE[4] = { "x1", "x2", "x3", "100%" };
    const uint8_t n = i ? pet.captureBalls[i - 1] : 1;
    char sub[36]; snprintf(sub, sizeof(sub), tr6("Captura %s","Catch rate %s","Capture %s","Fangrate %s","Cattura %s","Captura %s"), RATE[i]);
    if (i) snprintf(v, sizeof(v), "x%u", n);
    bagRow(i, ballTone(i), captureBallName(i), sub, i ? v : tr6("GRATIS","FREE","GRATUIT","GRATIS","GRATIS","GRATIS"), n);
    drawBonusBall(89, cy + i * BAG_ROW_STEP, i, 29, 30);
  } else if (bagPocket == 1) for (uint8_t i = 0; i < REMEDY_COUNT; i++) {
    snprintf(v, sizeof(v), "x%u", pet.remedies[i]);
    bagRow(i, ailmentColor(i + 1), remedyName(i), remedyUse(i), v, pet.remedies[i]); cardItem(89, cy + i * BAG_ROW_STEP, REMEDY_ITEMS[i], 2, UI_WHITE);
  } else if (bagPocket == 2) for (uint8_t i = 0; i < EXP_ITEM_COUNT; i++) {
    const ExpeditionItem item = (ExpeditionItem)i;
    const char *sub = i == EXP_ITEM_SNACK ? tr6("Comida +25, alegria +5","Food +25, joy +5","Nourriture +25, joie +5","Futter +25, Freude +5","Cibo +25, gioia +5","Comida +25, alegria +5")
                    : i == EXP_ITEM_ENERGY ? tr6("Energia +30","Energy +30","Energie +30","Energie +30","Energia +30","Energia +30")
                    : i == EXP_ITEM_CARE ? tr6("Higiene +30","Hygiene +30","Hygiene +30","Hygiene +30","Igiene +30","Higiene +30")
                    : tr6("Un atributo +2","One stat +2","Une statistique +2","Ein Wert +2","Una statistica +2","Um atributo +2");
    snprintf(v, sizeof(v), "x%u", pet.itemCounts[i]);
    bagRow(i, expeditionItemColor(item), T(expeditionItemText(item)), sub, v, pet.itemCounts[i]); cardArt(89, cy + i * BAG_ROW_STEP, 34, expeditionItemIcon(item), expeditionItemColor(item));
  } else for (uint8_t i = 0; i < BERRY_COUNT; i++) {
    const int x = i & 1 ? 238 : 50, y = BAG_ROW_Y + i / 2 * BAG_BERRY_STEP; const uint16_t c = berryColor(i); const uint8_t n = pet.berries[i];
    const bool on = pet.activeBerry == i && pet.berryMinutesLeft();
    cardPanel(x, y, 178, 62, n || on ? c : cardTrack());
    if (on) gfx->drawRoundRect(x + 1, y + 1, 176, 60, 13, c);
    if (n || on) cardItem(x + 26, y + 28, berryItem(i), 2, c); else cardItem(x + 26, y + 28, berryItem(i), 2, cardTrack());
    cardText(berryName(i), x + 50, y + 10, 2, n ? uiInk() : cardSub());
    snprintf(v, sizeof(v), "x%u", n); cardTextR(v, x + 170, y + 10, 2, n ? uiInk() : cardSub());
    if (on) { char left[10]; berryTime(left, sizeof(left), pet.berryMinutesLeft()); gfx->fillRoundRect(x + 48, y + 34, 122, 18, 9, c); cardTextC(left, x + 109, y + 39, 1, UI_WHITE); }
    else cardText(berryEffect(i), x + 50, y + 38, 1, cardSub());
  }
  if (expeditionTrainChoiceOpen) renderExpeditionTrainChoice();
  if (bagBerry < BERRY_COUNT) renderBerryPopup();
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
    else if (open && arenaPartnerDex(region, i)) {
      char duo[32]; snprintf(duo, sizeof(duo), "%s + %s", dexName(arenaPartnerDex(region, i)), dexName(LEADER_DEX[region][i]));
      cardText(duo, x + 50, y + 30, 1, cardSub());
    } else if (open) cardText(dexName(LEADER_DEX[region][i]), x + 50, y + 30, 1, cardSub());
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
  menuRow(3, IC_GYM, SET_RED, displayArenaLabel(), nullptr, nullptr, gymPlace == 1 ? ROW_ON : ROW_OFF);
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
// Trois pages illustrees : jauges, boutons de l'accueil, mini-jeux.
static void renderHelpGauges() {
  cardHeader(tr6("INDICADORES","GAUGES","LES JAUGES","ANZEIGEN","INDICATORI","MEDIDORES"), 74);
  const char *name[4] = { tr6("HAMBRE","HUNGER","FAIM","HUNGER","FAME","FOME"), tr6("ALEGRIA","JOY","JOIE","FREUDE","GIOIA","ALEGRIA"),
                          tr6("ENERGIA","ENERGY","ENERGIE","ENERGIE","ENERGIA","ENERGIA"), tr6("HIGIENE","HYGIENE","HYGIENE","HYGIENE","IGIENE","HIGIENE") };
  const char *tip[4] = { tr6("Dale de comer","Feed it","Donne-lui a manger","Gib ihm Futter","Dagli da mangiare","Da-lhe comida"),
                         tr6("Juega y acaricialo","Play and pet it","Joue et caresse-le","Spiele, streichle es","Gioca e accarezzalo","Brinca e faz festas"),
                         tr6("Hazlo dormir","Let it sleep","Fais-le dormir","Lass es schlafen","Fallo dormire","Poe-no a dormir"),
                         tr6("Dale un bano","Give it a bath","Donne-lui un bain","Bade es","Fagli il bagno","Da-lhe banho") };
  static const uint16_t TONE[4] = { C565(0xd8,0x38,0x38), C565(0xe0,0x40,0x70), C565(0xc8,0x84,0x10), C565(0x2c,0x84,0xcc) };
  for (uint8_t i = 0; i < 4; i++) {
    const int y = 100 + i * 63;
    cardPanel(50, y, 366, 56, cardTrack());
    gfx->fillRoundRect(58, y + 4, 52, 48, 12, lerp565(TONE[i], uiPanel(), darkMode ? 12 : 14, 18));
    drawGaugeIcon(i, 62, y + 6, 2);
    cardText(name[i], 126, y + 9, 2, darkMode ? lerp565(TONE[i], UI_WHITE, 4, 10) : TONE[i]);
    cardText(tip[i], 126, y + 32, cardFit(tip[i], 280, 2), uiInk());
  }
}
static void moodRows(uint8_t first, const char *const *lines) {
  cardPanel(44, 96, 378, 252, cardTrack());
  for (uint8_t i = 0; i < 7; i++) {
    const int y = 99 + i * 35;
    if (i) gfx->drawFastHLine(58, y - 1, 350, cardTrack());
    drawMood(first + i, 60, y + 2);
    cardText(lines[i], 102, y + 10, cardFit(lines[i], 312, 2), uiInk());
  }
}
static void renderHelpMoods() {
  cardHeader(tr6("EL HUMOR","ITS MOOD","SON HUMEUR","DIE LAUNE","L'UMORE","O HUMOR"), 74);
  const char *l[7] = { tr6("Esta contento","It is happy","Il est content","Es ist froh","E contento","Esta contente"),
                       tr6("Le gustan las caricias","It loves being petted","Il adore les caresses","Es mag Streicheln","Adora le carezze","Adora festinhas"),
                       tr6("Esta comiendo","It is eating","Il mange","Es frisst","Sta mangiando","Esta a comer"),
                       tr6("Duerme","It is sleeping","Il dort","Es schlaeft","Dorme","Esta a dormir"),
                       tr6("Se esta banando","It is taking a bath","Il prend son bain","Es badet","Fa il bagno","Esta a tomar banho"),
                       tr6("Evolucion o Shiny","Evolution or Shiny","Evolution ou Shiny","Entwicklung oder Shiny","Evoluzione o Shiny","Evolucao ou Shiny"),
                       tr6("Esta de expedicion","It is exploring","Il est en expedition","Es ist unterwegs","E in spedizione","Esta em expedicao") };
  moodRows(FACE_HAPPY, l);
}
static void renderHelpNeeds() {
  cardHeader(tr6("TE NECESITA","NEEDS YOU","BESOIN DE TOI","BRAUCHT DICH","HA BISOGNO","PRECISA DE TI"), 74);
  const char *l[7] = { tr6("Hambre: dale de comer","Hungry: feed it","Faim : donne a manger","Hunger: fuettere es","Fame: dagli cibo","Fome: da-lhe comida"),
                       tr6("Sucio: dale un bano","Dirty: give it a bath","Sale : donne un bain","Schmutzig: bade es","Sporco: fagli il bagno","Sujo: da-lhe banho"),
                       tr6("Sueno: hazlo dormir","Sleepy: let it sleep","Sommeil : fais-le dormir","Muede: lass es schlafen","Sonno: fallo dormire","Sono: poe-no a dormir"),
                       tr6("Triste: juega con el","Sad: play with it","Triste : joue avec lui","Traurig: spiel mit ihm","Triste: gioca con lui","Triste: brinca com ele"),
                       tr6("Enfermo: toca la cara","Sick: tap the face","Malade : touche le smiley","Krank: Smiley antippen","Malato: tocca la faccina","Doente: toca na carinha"),
                       tr6("Veneno: toca la cara","Poison: tap the face","Poison : touche le smiley","Gift: Smiley antippen","Veleno: tocca la faccina","Veneno: toca na carinha"),
                       tr6("Agotado: toca la cara","Worn out: tap the face","Epuise : touche le smiley","Erschoepft: antippen","Esausto: tocca la faccina","Exausto: toca na carinha") };
  moodRows(FACE_HUNGRY, l);
}
static void helpRows(const uint8_t *icons, const uint16_t *tones, const char *const *lines) {
  for (uint8_t i = 0; i < 6; i++) {
    const int y = 96 + i * 43;
    cardPanel(50, y, 366, 38, cardTrack());
    cardBadge(56, y + 3, 32, icons[i], tones[i]);
    cardText(lines[i], 100, y + 12, cardFit(lines[i], 306, 2), uiInk());
  }
}
static void renderHelpButtons() {
  cardHeader(tr6("LOS BOTONES","BUTTONS","LES BOUTONS","DIE TASTEN","I PULSANTI","OS BOTOES"), 74);
  static const uint8_t I[6] = { IC_BERRY, IC_PAD, IC_MOON, IC_WATER, IC_BALL, IC_BOOK };
  static const uint16_t C[6] = { C565(0xe0,0x50,0x3c), C565(0x9a,0x5c,0xc8), C565(0x4c,0x62,0xb8), C565(0x3c,0x98,0xd0), C565(0x3c,0x9c,0x60), C565(0xc8,0x90,0x20) };
  const char *l[6] = { tr6("Comida y bayas","Food and berries","Manger et baies","Futter und Beeren","Cibo e bacche","Comida e bagas"),
                       tr6("Minijuegos","Mini-games","Mini-jeux","Minispiele","Minigiochi","Minijogos"),
                       tr6("Dormir o despertar","Sleep or wake up","Dormir ou reveiller","Schlafen oder wecken","Dormire o svegliare","Dormir ou acordar"),
                       tr6("Dar un bano","Give a bath","Donner un bain","Baden","Fare il bagno","Dar banho"),
                       tr6("Combate salvaje","Wild battle","Combat sauvage","Wilder Kampf","Lotta selvatica","Batalha selvagem"),
                       tr6("Desliza arriba: menu","Swipe up: menu","Glisse vers le haut: menu","Hochwischen: Menue","Scorri su: menu","Desliza p/ cima: menu") };
  helpRows(I, C, l);
}
static void renderHelpGames() {
  cardHeader(tr6("MINIJUEGOS","MINI-GAMES","MINI-JEUX","MINISPIELE","MINIGIOCHI","MINIJOGOS"), 74);
  static const uint8_t I[6] = { IC_BALL, IC_CATCH, IC_MEMO, IC_BRUSH, IC_TYPE, IC_RUN };
  static const uint16_t C[6] = { C565(0xe0,0x50,0x3c), C565(0xe8,0x98,0x28), C565(0x40,0x82,0xcc), C565(0x3c,0x9c,0x60), C565(0xc8,0x58,0xa0), C565(0x6c,0x76,0x8c) };
  const char *l[6] = { tr6("Manten la Ball arriba","Keep the Ball up","Garde la Ball en l'air","Halte den Ball oben","Tieni su la Ball","Mantem a Ball no ar"),
                       tr6("Toca las bayas","Tap the berries","Attrape les baies","Tippe die Beeren an","Tocca le bacche","Apanha as bagas"),
                       tr6("Repite la secuencia","Repeat the sequence","Refais la suite","Wiederhole die Folge","Ripeti la sequenza","Repete a sequencia"),
                       tr6("Limpia las manchas","Wipe off the mud","Enleve les taches","Wische die Flecken weg","Togli le macchie","Limpa as manchas"),
                       tr6("Elige el tipo fuerte","Pick the strong type","Trouve le bon type","Finde den starken Typ","Scegli il tipo forte","Escolhe o tipo forte"),
                       tr6("Salta los obstaculos","Jump the obstacles","Saute les obstacles","Spring drueber","Salta gli ostacoli","Salta os obstaculos") };
  helpRows(I, C, l);
}
void renderHelp() {
  helpDirty = false;
  if (helpPage >= HELP_VISIBLE_COUNT) helpPage = 0;
  gfx->fillScreen(uiBg());
  const uint8_t lang = gLang < LANG_COUNT ? (uint8_t)gLang : (uint8_t)LANG_EN;
  const bool testPage = helpPage >= HELP_PAGE_COUNT + HELP_VISUAL;
  if (helpPage == 0) renderHelpGauges();
  else if (helpPage == 1) renderHelpMoods();
  else if (helpPage == 2) renderHelpNeeds();
  else if (helpPage == 3) renderHelpButtons();
  else if (helpPage == HELP_VISUAL + 2) renderHelpGames();
  else cardHeader(testPage ? "TEST" : HELP_TITLES[lang][helpPage - HELP_VISUAL], 74);
  if (helpPage < HELP_VISUAL || helpPage == HELP_VISUAL + 2) {}
  else if (!testPage) {
    static const uint8_t icons[HELP_PAGE_COUNT] = { IC_CARE, IC_MOON, IC_PAD, IC_SWORD, IC_BOOK, IC_BAG };
    cardPanel(36, 108, 394, 236, cardTrack());
    for (uint8_t i = 0; i < HELP_LINE_COUNT; i++) {
      const char *line = HELP_LINES[lang][helpPage - HELP_VISUAL][i];
      const int y = 121 + i * 37;
      if (i) gfx->drawFastHLine(62, y - 9, 342, cardTrack());
      cardTextC(line, CX, y + 2, 2, uiInk());
    }
    cardBadge(CX - 17, 70, 34, icons[helpPage - HELP_VISUAL], cardAccent());
  }
#ifdef POKETAMA_TEST_MENU
  else {
    const char *labels[] = {"OUVRIR LE CLAVIER","ENERGIE 100%","+3 SUPER BALL","+3 HYPER BALL","+1 MASTER BALL","FINIR EXPEDITION","TOUS LES POKEMON","TOUTES LES ARENES","QUITTER LE TEST"};
    for (int i = 0; i < (pet.testSession ? 8 : 1); i++) {
      const int y = 101 + i * 29;
      gfx->fillRoundRect(89, y, 288, 26, 8, uiPanel()); cardTextC(labels[pet.testSession ? i + 1 : 0], CX, y + 5, 2, uiInk());
    }
    cardTextC(pet.testSession ? "OK POUR JOUER SANS SAUVER" : testPasswordRejected ? "MOT DE PASSE INCORRECT" : "TEST-2 UNIQUEMENT", CX, 336, 1, cardSub());
    char perf[48]; snprintf(perf, sizeof(perf), "IMAGE %u MS - ENVOI %u MS - %u%% ECRAN", (unsigned)perfShownMs, (unsigned)perfShownFlush, (unsigned)perfShownPart);
    cardTextC(perf, CX, 347, 1, cardSub());
  }
#endif
  if (helpIntro) cardNav(false, tr6("A JUGAR!","LET'S PLAY!","C'EST PARTI !","LOS GEHT'S!","SI GIOCA!","VAMOS JOGAR!"));
  else { cardNav(true); cardDots(helpPage, HELP_VISIBLE_COUNT); }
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
  gfx->fillRect(0, 346, 466, 120, uiBg()); gfx->fillRect(0, 344, 466, 3, line);
  cardHeader(nullptr, 62);
  const char *title = favorites ? boxTeamName(boxFavoriteView - 1) : boxFavoriteView == 3 ? tr6("CAJA SHINY","SHINY BOX","BOITE SHINY","SHINY-BOX","BOX SHINY","CAIXA SHINY") : T(S_BOX);
  if (duoPick) title = tr6("COMPANERO","PARTNER","PARTENAIRE","PARTNER","ALLEATO","PARCEIRO");
  cardTextC(title, CX + 2, 24, 3, darkMode ? cardShadow() : cardDeep(cardAccent(), 6)); cardTextC(title, CX, 22, 3, UI_WHITE);
  char v[24];
  if (duoPick) snprintf(v, sizeof(v), "%s", tr6("Elige uno","Pick one","Choisis-en un","Waehle eins","Scegline uno","Escolhe um"));
  else if (favorites) snprintf(v, sizeof(v), "%u/8", pet.boxFavoriteCount(boxFavoriteView - 1));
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
    if (duoPick && !duoCanJoin(dex, entry.id)) {  // deja au combat ou en expedition
      gfx->fillRoundRect(x + 14, y + 24, 48, 28, 12, C565(0x20,0x24,0x34)); cardIcon(x + 32, y + 32, IC_LOCK, 1, UI_WHITE);
    }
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
