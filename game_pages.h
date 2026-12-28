#pragma once
// Les six mini-jeux : decor du jeu, vrai Pokemon, objets animes, bandeau et
// fenetre de resultat communs. Regles et scores restent dans TamaPoke.ino.

static const uint16_t GAME_GOLD = C565(0xff,0xcc,0x30), GAME_RED = C565(0xe4,0x48,0x40), GAME_DARK = C565(0x22,0x2c,0x44);

static void gameHeart(int x, int y, uint16_t c) {      // 15 x 13
  gfx->fillCircle(x - 4, y - 2, 4, c); gfx->fillCircle(x + 4, y - 2, 4, c);
  for (int d = 0; d < 9; d++) gfx->drawFastHLine(x - 8 + d, y + d - 1, 17 - 2 * d, c);
}
static void gameStar(int x, int y, int s, uint16_t c) {
  for (int d = 0; d <= s; d++) { const int k = (s - d) / 3; gfx->fillRect(x - k, y - d, 2 * k + 1, 1, c); gfx->fillRect(x - k, y + d, 2 * k + 1, 1, c); gfx->fillRect(x - d, y - k, 1, 2 * k + 1, c); gfx->fillRect(x + d, y - k, 1, 2 * k + 1, c); }
}
static void gameShadow(int cx, int y, int half) { starterShadow(cx, y, half, max(3, half / 5), C565(0x2c,0x50,0x38)); }

// Ton Pokemon, taille des fiches, avec un petit saut possible.
static void gamePet(uint8_t act, int cx, int feet, int hop = 0) {
  gameShadow(cx, feet - 1, 34 - hop / 3);
  if (pmd.loaded) { if (!pmd.has(act)) act = PMD_IDLE; drawPmdAct(act, cx, feet - hop, millis(), true, false, 3); return; }
  if (!mon.loaded) return;
  const int s = mon.h * 2 > 110 ? 1 : 2;
  const uint8_t *fr = mon.data + (uint32_t)((millis() / (mon.frameMs ? mon.frameMs : 100)) % mon.frames) * mon.w * mon.h;
  drawSpriteZoom(gfx->getFramebuffer(), LCD_WIDTH, LCD_HEIGHT, fr, mon.w, {0,0,(int16_t)mon.w,(int16_t)mon.h}, mon.pal, cx - mon.w * s / 2, feet - hop - mon.h * s, s * 256, false, INK_K);
}
// Miniature d'une autre espece, posee par les pieds, a la hauteur demandee.
static void gameThumb(int16_t dex, int cx, int feet, int tall, int wide) {
  const uint8_t *b = thumbs.get(dex);
  if (!b) return;
  const uint8_t w = b[0], h = b[1], n = b[2], *pal = b + 3, *data = pal + n * 2;
  int x0 = w, y0 = h, x1 = -1, y1 = -1;
  for (int i = 0; i < w * h; i++) if (data[i] != 0xFF) { x0 = min(x0, i % w); x1 = max(x1, i % w); y0 = min(y0, i / w); y1 = max(y1, i / w); }
  if (x1 < 0) return;
  const int vw = x1 - x0 + 1, vh = y1 - y0 + 1, zoom = max(256, min(tall * 256 / vh, wide * 256 / vw) / 64 * 64);
  uint16_t colors[256]; memcpy(colors, pal, n * 2);
  drawSpriteZoom(gfx->getFramebuffer(), LCD_WIDTH, LCD_HEIGHT, data, w, {x0,y0,vw,vh}, colors, cx - vw * zoom / 512, feet - vh * zoom / 256, zoom, false, INK_K);
}

// Bandeau : titre, score, coeurs restants (lives < 0 : aucun) et record.
static void gameHud(const char *title, uint16_t tone, int score, int lives, uint16_t best) {
  gfx->fillRoundRect(128, 32, 210, 44, 22, cardDeep(tone, 6));   // tient dans le rond
  gfx->fillRoundRect(128, 28, 210, 44, 22, UI_WHITE);
  gfx->fillRoundRect(131, 31, 204, 38, 19, tone);
  gfx->fillRoundRect(150, 34, 166, 3, 1, lerp565(tone, UI_WHITE, 5, 10));
  char v[8]; snprintf(v, sizeof(v), "%d", score);
  const int vw = max(34, (int)strlen(v) * 18 + 12);
  gfx->fillRoundRect(330 - vw, 36, vw, 28, 13, UI_WHITE);
  cardTextC(v, 331 - vw / 2, 39, 3, cardDeep(tone, 3));
  const uint8_t s = cardFit(title, 182 - vw, 2);
  cardTextC(title, 137 + (188 - vw) / 2, 51 - 4 * s, s, UI_WHITE);
  char r[18]; snprintf(r, sizeof(r), T(S_REC_FMT), best);
  const int rw = strlen(r) * 6 + 20, hw = lives < 0 ? 0 : 76, x = CX - (rw + hw + (hw ? 8 : 0)) / 2;
  if (hw) {
    gfx->fillRoundRect(x, 80, hw, 22, 11, GAME_DARK);
    for (int i = 0; i < 3; i++) gameHeart(x + 16 + i * 22, 90, i < lives ? GAME_RED : C565(0x4a,0x56,0x72));
  }
  gfx->fillRoundRect(x + hw + (hw ? 8 : 0), 80, rw, 22, 11, GAME_DARK);
  cardText(r, x + hw + (hw ? 18 : 10), 87, 1, GAME_GOLD);
}
static void gameTimer(uint32_t left, uint32_t total) {
  if (left > total) left = 0;
  const int w = 200, f = (int)(w * (uint64_t)left / total);
  const uint16_t c = left * 4 < total ? GAME_RED : left * 2 < total ? C565(0xf0,0xa0,0x28) : C565(0x44,0xb8,0x60);
  const int y = left * 4 < total && (millis() / 160 & 1) ? 405 : 406;
  gfx->fillRoundRect(CX - 122, y - 4, 244, 26, 13, GAME_DARK);
  gfx->fillCircle(CX - 108, y + 9, 8, UI_WHITE); gfx->drawFastVLine(CX - 108, y + 4, 6, GAME_DARK); gfx->drawFastHLine(CX - 108, y + 9, 5, GAME_DARK);
  gfx->fillRoundRect(CX - 92, y + 3, w + 4, 12, 6, C565(0x4a,0x56,0x72));
  if (f > 6) { gfx->fillRoundRect(CX - 90, y + 5, f, 8, 4, c); gfx->fillRect(CX - 86, y + 6, max(0, f - 8), 2, lerp565(c, UI_WHITE, 5, 10)); }
}
// Reussite : etoiles et +1. Echec : croix rouge.
static void gameHit() {
  const uint32_t t = millis() - hitTime;
  if (!hitTime || t > 520) return;
  const int x = (int)hitX, y = (int)hitY;
  if (hitGood) {
    for (int i = 0; i < 8; i++) { const float a = i * (float)PI / 4 + 0.3f; const int d = 24 + (int)(t / 7); gameStar(x + (int)(cosf(a) * d), y + (int)(sinf(a) * d), 8 - (int)(t / 70), i & 1 ? GAME_GOLD : UI_WHITE); }
    starterOutline("+1", x, y - 24 - (int)(t / 9), 3, GAME_GOLD);
  } else for (int d = -13; d <= 13; d++) { gfx->fillRect(x + d - 3, y + d - 2, 6, 4, UI_WHITE); gfx->fillRect(x - d - 3, y + d - 2, 6, 4, UI_WHITE); gfx->fillRect(x + d - 2, y + d - 1, 4, 3, GAME_RED); gfx->fillRect(x - d - 2, y + d - 1, 4, 3, GAME_RED); }
}

// ---- fenetre de resultat ----
static void resultPanel(const char *title, uint16_t tone, uint16_t score, bool best, uint16_t record, const char *gain) {
  const uint32_t now = millis();
  drawGameScene();
  gfx->fillRoundRect(70, 77, 326, 312, 28, cardDeep(tone, 7));
  gfx->fillRoundRect(70, 72, 326, 312, 28, uiPanel());
  gfx->fillRoundRect(70, 72, 326, 56, 28, tone); gfx->fillRect(70, 100, 326, 28, tone);
  cardTextC(title, CX + 2, 90, cardFit(title, 290, 3), cardDeep(tone, 6)); cardTextC(title, CX, 88, cardFit(title, 290, 3), UI_WHITE);
  gfx->fillRoundRect(90, 140, 126, 132, 18, lerp565(tone, uiPanel(), 13, 18));
  gfx->fillRoundRect(94, 220, 118, 48, 14, lerp565(tone, uiPanel(), 9, 18));
  gamePet(PMD_IDLE, 153, 254, score ? (int)(12 * fabsf(sinf(now / 190.0f))) : 0);
  if (best) for (int i = 0; i < 6; i++) { const int k = (now / 80 + i * 4) % 14; gameStar(100 + (i * 41) % 108, 152 + (i * 29) % 60, k < 7 ? k : 14 - k, GAME_GOLD); }
  char v[8]; snprintf(v, sizeof(v), "%u", score);
  cardTextC(tr6("PUNTOS","SCORE","SCORE","PUNKTE","PUNTI","PONTOS"), 306, 146, 2, cardSub());
  cardTextC(v, 306, 170, 6, tone);
  if (best) {
    gfx->fillRoundRect(228, 228, 156, 34, 14, GAME_GOLD);
    cardTextC(tr6("RECORD!","RECORD!","RECORD !","REKORD!","RECORD!","RECORDE!"), 306, 237, 2, C565(0x5a,0x34,0x08));
  } else {
    char r[20]; snprintf(r, sizeof(r), T(S_RECORD_FMT), record); cardTextC(r, 306, 238, cardFit(r, 150, 2), uiInk());
  }
  gfx->fillRoundRect(100, 286, 266, 40, 16, C565(0x3c,0xa8,0x5c));
  cardTextC(gain, CX, 299, cardFit(gain, 250, 2), UI_WHITE);
  cardTextC(tr6("TOCA PARA CERRAR","TOUCH TO CLOSE","TOUCHE POUR FERMER","TIPPE ZUM SCHLIESSEN","TOCCA PER CHIUDERE","TOCA PARA FECHAR"), CX, 348, 1, cardSub());
  gfx->flush();
}
static void gameResult(const char *title, uint16_t tone, uint16_t record, const char *gain) {
  if (millis() > gameOverUntil) { gameOpen = false; return; }
  resultPanel(title, tone, gameScore, gameNewHi && gameScore > 0, record, gain);
}

// ---- 1 : la Ball en l'air ----
void renderBallGame() {
  const uint16_t tone = C565(0xd8,0x48,0x40);
  if (gameOverUntil) { gameResult(T(S_GAME_BALL), tone, pet.gameHi, gameScore >= 10 ? T(S_GREAT_JOY) : T(S_PLUS_JOY)); return; }
  static float tx[5], ty[5];
  for (int i = 4; i; i--) { tx[i] = tx[i - 1]; ty[i] = ty[i - 1]; }
  tx[0] = ballX; ty[0] = ballY;
  stepGame();
  drawGameScene();
  gameHud(T(S_GAME_BALL), tone, gameScore, 3 - gameMisses, pet.gameHi);
  const bool happy = hitTime && millis() - hitTime < 420;
  gamePet(ballX > gamePetX + 6 ? PMD_WALKR : ballX < gamePetX - 6 ? PMD_WALKL : PMD_IDLE, (int)gamePetX, 398, happy ? 14 : 0);
  gameShadow((int)ballX, 402, 8 + (int)(ballY / 22));
  if (fabsf(ty[0] - ballY) < 60) for (int i = 4; i; i--) if (fabsf(ty[i] - ballY) < 160) gfx->fillCircle((int)tx[i], (int)ty[i], 12 - i * 2, i & 1 ? UI_WHITE : C565(0xff,0xc8,0xc0));
  drawPokeball((int)ballX, (int)ballY, 1, 0);
  gameHit();
  gfx->flush();
}

// ---- 2 : attraper les baies ----
void renderCatchGame() {
  const uint32_t now = millis();
  const uint16_t tone = C565(0xe8,0x90,0x20);
  if (gameOverUntil) { char g[18]; snprintf(g, sizeof(g), T(S_SPD_GAIN_FMT), gameGain); gameResult(T(S_CATCH_TITLE), tone, pet.catchHi, g); return; }
  if (now >= catchUntil || gameMisses >= 3) { finishCatchGame(); return; }
  if (now > catchTargetUntil) {
    if (++gameMisses >= 3) { finishCatchGame(); return; }
    hitX = catchX; hitY = catchY; hitTime = now; hitGood = false;
    spawnCatchTarget();
  }
  gamePetX += constrain((catchX - gamePetX) * 0.16f, -9.0f, 9.0f) * gameStep();
  drawGameScene();
  gamePet(catchX > gamePetX + 8 ? PMD_WALKR : catchX < gamePetX - 8 ? PMD_WALKL : PMD_IDLE, (int)gamePetX, 396, hitGood && hitTime && now - hitTime < 300 ? 16 : 0);
  gameHud(T(S_CATCH_TITLE), tone, gameScore, 3 - gameMisses, pet.catchHi);
  const uint32_t life = 980 - min(530U, (unsigned)gameScore * 35U), left = catchTargetUntil > now ? catchTargetUntil - now : 0, age = life > left ? life - left : 0;
  const int r = age < 120 ? 22 + (int)age / 8 : 37, bob = (int)(3 * sinf(now / 90.0f));
  // Anneau qui se vide : le temps avant que la baie disparaisse.
  gfx->fillCircle(catchX, catchY + bob + 4, r + 5, cardDeep(tone, 6));
  gfx->fillCircle(catchX, catchY + bob, r + 5, UI_WHITE);
  for (int i = 0; i < (int)(60 * left / life); i++) { const float a = i * (float)PI / 30 - (float)PI / 2; gfx->fillCircle(catchX + (int)(cosf(a) * (r + 1)), catchY + bob + (int)(sinf(a) * (r + 1)), 3, left * 3 < life ? GAME_RED : tone); }
  gfx->fillCircle(catchX, catchY + bob, r - 4, C565(0xff,0xf4,0xdc));
  const char *const *icon = catchIcon == 0 ? SPR_ICON_FOOD : catchIcon == 1 ? SPR_ICON_BERRY_B : SPR_ICON_BERRY_G;
  drawMap(icon, 16, catchX - 24, catchY + bob - 24, 3, false);
  gameHit();
  gameTimer(catchUntil - now, 20000);
  gfx->flush();
}

// ---- 3 : memo avec quatre Pokemon ----
void renderMemoGame() {
  const uint16_t tone = C565(0x40,0x82,0xcc);
  if (gameOverUntil) { char g[18]; snprintf(g, sizeof(g), T(S_DEF_GAIN_FMT), gameGain); gameResult(T(S_GAME_MEMO), tone, pet.memoHi, g); return; }
  stepMemoGame();
  if (gameOverUntil) return;
  static const int16_t PX[4] = { 142, 324, 142, 324 }, PY[4] = { 164, 164, 318, 318 }, WHO[4] = { 4, 25, 7, 1 };
  static const uint16_t COL[4] = { C565(0xe0,0x50,0x3c), C565(0xec,0xb4,0x28), C565(0x3c,0x8c,0xd8), C565(0x44,0xa8,0x54) };
  const uint32_t now = millis();
  drawGameScene();
  gameHud(T(S_GAME_MEMO), tone, memoRounds, -1, pet.memoHi);
  const int active = memoShowing ? memoActivePad : memoFailUntil ? memoHintPad : -1;
  for (int i = 0; i < 4; i++) {
    const bool flash = i == memoFlashPad && now < memoFlashUntil, lit = i == active || (flash && memoFlashGood);
    const int x = PX[i], y = PY[i] + (lit ? 3 : 0);
    if (lit) for (int k = 0; k < 8; k++) { const float a = k * (float)PI / 4 + now / 500.0f; gameStar(x + (int)(cosf(a) * 66), y + (int)(sinf(a) * 66), 7, k & 1 ? GAME_GOLD : UI_WHITE); }
    gfx->fillCircle(x, PY[i] + 7, 54, cardDeep(COL[i], 6));
    gfx->fillCircle(x, y, 54, flash && !memoFlashGood ? GAME_RED : UI_WHITE);
    gfx->fillCircle(x, y, 49, COL[i]);
    gfx->fillCircle(x, y, 41, lerp565(COL[i], UI_WHITE, lit ? 15 : 7, 18));
    if (!lit && memoShowing) gfx->fillCircle(x, y, 41, lerp565(COL[i], UI_WHITE, 4, 18));
    gameThumb(WHO[i], x, y + 29 - (lit ? 6 : 0), 58, 60);
    if (flash && !memoFlashGood) { hitX = x; hitY = y; hitTime = now; hitGood = false; }
  }
  char phase[28];
  if (memoFailUntil) snprintf(phase, sizeof(phase), "%s", T(S_MEMO_WRONG));
  else if (memoShowing) snprintf(phase, sizeof(phase), "%s", T(S_MEMO_WATCH));
  else snprintf(phase, sizeof(phase), T(S_MEMO_TURN_FMT), memoInput + 1, memoLen);
  const int w = strlen(phase) * 12 + 36;
  gfx->fillRoundRect(CX - w / 2, 227, w, 34, 17, UI_WHITE);
  gfx->fillRoundRect(CX - w / 2 + 3, 230, w - 6, 28, 14, memoFailUntil ? GAME_RED : memoShowing ? C565(0xe8,0x90,0x20) : C565(0x3c,0xa8,0x5c));
  cardTextC(phase, CX, 237, 2, UI_WHITE);
  if (memoFailUntil) gameHit();
  gfx->flush();
}

// ---- 4 : le bain ----
static void gameMud(int x, int y, uint8_t i, uint32_t now) {
  const uint16_t dark = C565(0x5a,0x3a,0x22), mud = C565(0x92,0x62,0x38), shine = C565(0xc8,0x98,0x60);
  static const int8_t B[5][3] = { {0,0,21}, {-19,5,10}, {17,-10,11}, {12,16,9}, {-9,-17,8} };
  const int drip = (now / 220 + i) % 3;
  for (auto &b : B) gfx->fillCircle(x + (i & 1 ? -b[0] : b[0]), y + b[1], b[2] + 3, dark);
  gfx->fillRoundRect(x - 6, y + 14, 9, 14 + drip * 2, 4, dark);
  for (auto &b : B) gfx->fillCircle(x + (i & 1 ? -b[0] : b[0]), y + b[1], b[2], mud);
  gfx->fillRoundRect(x - 4, y + 14, 5, 12 + drip * 2, 2, mud);
  gfx->fillCircle(x - 7, y - 7, 5, shine); gfx->fillCircle(x + 5, y + 6, 3, dark);
}
void renderCleanGame() {
  const uint32_t now = millis();
  const uint16_t tone = C565(0x2c,0x94,0xb8);
  if (gameOverUntil) { char g[18]; snprintf(g, sizeof(g), T(S_HYG_GAIN_FMT), gameGain); gameResult(T(S_CLEAN_TITLE), tone, pet.cleanHi, g); return; }
  if (now >= cleanUntil || gameMisses >= 3) { finishCleanGame(); return; }
  if (now >= cleanSpawnAt) {
    if (cleanActive < 4) spawnCleanSpot();
    cleanSpawnAt = now + 720 - (gameScore > 12 ? 260 : gameScore * 20);
  }
  drawGameScene();
  // Le Pokemon assis dans sa mousse.
  starterStand(CX, 350, 150, 26, C565(0x6c,0xc4,0xe4));
  if (pmd.loaded) starterBigFrom(pmd, 350, now, 168); else gamePet(PMD_IDLE, CX, 350);
  for (int i = 0; i < 15; i++) {
    const int x = CX - 132 + i * 19, r = 13 + (i * 7) % 9, y = 356 + (i * 5) % 9 + (int)(2 * sinf(now / 300.0f + i));
    gfx->fillCircle(x, y + 3, r, C565(0x9c,0xd4,0xec)); gfx->fillCircle(x, y, r, C565(0xf2,0xfb,0xff)); gfx->fillCircle(x - 4, y - 4, 3, UI_WHITE);
  }
  for (int i = 0; i < 9; i++) {
    const int y = 330 - (int)((now / 22 + i * 47) % 220), x = 84 + (i * 67) % 300 + (int)(8 * sinf(now / 400.0f + i)), r = 5 + i % 4 * 2;
    gfx->drawCircle(x, y, r, UI_WHITE); gfx->drawCircle(x, y, r - 1, C565(0xb8,0xe8,0xf8)); gfx->fillCircle(x - r / 3, y - r / 3, 1, UI_WHITE);
  }
  for (uint8_t i = 0; i < 4; i++) if (cleanAlive[i]) gameMud(cleanX[i], cleanY[i], i, now);
  gameHud(T(S_CLEAN_TITLE), tone, gameScore, 3 - gameMisses, pet.cleanHi);
  gameHit();
  gameTimer(cleanUntil - now, 18000);
  gfx->flush();
}

// ---- 5 : le bon type, face a un vrai Pokemon ----
void renderTypeGame() {
  const uint32_t now = millis();
  const uint16_t tone = C565(0xc0,0x50,0x98);
  if (gameOverUntil) { char g[18]; snprintf(g, sizeof(g), T(S_ATK_GAIN_FMT), gameGain); gameResult(T(S_TYPE_TITLE), tone, pet.typeHi, g); return; }
  if (now >= typeUntil) {
    if (++gameMisses >= 3) { finishTypeGame(); return; }
    sfxPlay(SFX_MINIGAME_BAD); hitX = 150; hitY = 150; hitTime = now; hitGood = false;
    nextTypeQuestion();
  }
  drawGameScene();
  const uint16_t c = battleTypeColor(typeEnemy);
  starterStand(150, 190, 66, 13, lerp565(c, UI_WHITE, 3, 10));
  gameThumb(typeDex, 150, 193 - (int)(3 * fabsf(sinf(now / 260.0f))), 84, 100);
  const char *enemy = battleTypeName(typeEnemy);
  gfx->fillRoundRect(222, 112, 178, 84, 20, UI_WHITE);
  gfx->fillTriangle(224, 142, 224, 166, 208, 160, UI_WHITE);
  const char *ask = tr6("QUE LE GANA?","WHAT WINS?","QUI LE BAT ?","WAS GEWINNT?","CHI LO BATTE?","QUEM O VENCE?");
  cardTextC(ask, 311, 124, cardFit(ask, 170, 2), C565(0x40,0x40,0x58));
  gfx->fillRoundRect(236, 148, 150, 36, 16, c);
  cardTextC(enemy, 311, 159, cardFit(enemy, 138, 2), uiContrastText(c));
  for (int i = 0; i < 3; i++) {
    const uint16_t t = battleTypeColor(typeChoice[i]);
    const char *label = battleTypeName(typeChoice[i]);
    const int y = 212 + i * 60;
    gfx->fillRoundRect(84, y + 5, 298, 48, 20, cardDeep(t, 6));
    gfx->fillRoundRect(84, y, 298, 48, 20, UI_WHITE);
    gfx->fillRoundRect(87, y + 3, 292, 42, 17, t);
    gfx->fillRoundRect(110, y + 7, 246, 3, 1, lerp565(t, UI_WHITE, 6, 10));
    cardTextC(label, CX, y + 13, cardFit(label, 270, 3), uiContrastText(t));
  }
  gameHud(T(S_TYPE_TITLE), tone, gameScore, 3 - gameMisses, pet.typeHi);
  gameHit();
  gameTimer(typeUntil - now, 4200);
  gfx->flush();
}

// ---- 6 : la course ----
void renderRunnerGame() {
  const int groundY = 344, runnerX = 108;
  const uint32_t now = millis();
  uint32_t elapsed = now - runnerLastFrameAt;
  if (elapsed > 120) elapsed = 120;
  runnerLastFrameAt = now;
  float step = elapsed / 16.0f;
  static const int16_t OBSTACLE[5] = { 43, 50, 100, 185, 104 };  // Mystherbe, Taupiqueur, Voltorbe, Simularbre, Osselait
  if (!gameOverUntil) {
    const float speed = 4.2f + (gameScore > 20 ? 3.0f : gameScore * 0.15f);
    // Petits pas : la hauteur du saut ne depend plus du nombre d'images.
    for (float left = step; left > 0; left -= 0.5f) {
      const float d = min(left, 0.5f);
      runnerVY += 0.72f * d;
      runnerY += runnerVY * d;
      if (runnerY >= 315) { runnerY = 315; runnerVY = 0; runnerGrounded = true; break; }
    }
    runnerObstacleX -= speed * step;
    runnerRoad += speed * step;
    if (runnerObstacleX < -44) {
      runnerObstacleX = 470 + random(70, 170);
      runnerFoe = random(5);
      if (gameScore < 250) gameScore++;
      hitX = 190; hitY = 210; hitTime = now; hitGood = true;
      sfxPlay(SFX_MINIGAME_OK);
    }
    const int ox = (int)runnerObstacleX;
    if (runnerX + 29 > ox + 3 && runnerX + 4 < ox + 23 && (int)runnerY + 29 > groundY - 35) finishRunnerGame();
  }
  const uint16_t tone = C565(0x34,0x90,0x58);
  const char *title = tr6("CARRERA","RUN","COURSE","LAUF","CORSA","CORRIDA");
  if (gameOverUntil) {
    char g[40]; snprintf(g, sizeof(g), "+%u %s", gameGain, tr6("AGILIDAD","AGILITY","AGILITE","BEWEGLICHKEIT","AGILITA","AGILIDADE"));
    gameResult(tr6("CARRERA TERMINADA","RUN COMPLETE","COURSE TERMINEE","LAUF BEENDET","CORSA FINITA","CORRIDA TERMINADA"), tone, pet.runnerHi, g);
    return;
  }
  drawGameScene();
  const int road = (int)runnerRoad;
  // Arbres du second plan, deux fois plus lents que la piste.
  for (int i = 0; i < 4; i++) {
    const int x = 540 - (road / 2 + i * 158) % 632;
    gfx->fillRect(x - 5, 296, 10, 50, C565(0x7a,0x50,0x30));
    gfx->fillCircle(x, 276, 30, C565(0x1c,0x60,0x38)); gfx->fillCircle(x - 16, 288, 20, C565(0x1c,0x60,0x38)); gfx->fillCircle(x + 17, 287, 20, C565(0x1c,0x60,0x38));
    gfx->fillCircle(x - 2, 272, 25, C565(0x34,0x90,0x48)); gfx->fillCircle(x - 15, 285, 15, C565(0x34,0x90,0x48)); gfx->fillCircle(x + 15, 284, 15, C565(0x34,0x90,0x48));
    gfx->fillCircle(x - 9, 264, 8, C565(0x6c,0xc4,0x5c));
  }
  // Piste qui defile : herbe, terre claire, cailloux.
  gfx->fillRect(0, groundY - 6, 466, 8, C565(0x3c,0x94,0x40));
  gfx->fillRect(0, groundY, 466, 12, C565(0x78,0xcc,0x58));
  gfx->fillRect(0, groundY + 12, 466, 46, C565(0xe4,0xb8,0x78));
  gfx->fillRect(0, groundY + 58, 466, 64, C565(0xb8,0x80,0x4c));
  gfx->fillRect(0, groundY + 56, 466, 4, C565(0x94,0x60,0x38));
  for (int i = 0; i < 32; i++) {
    const int x = 482 - (road + i * 16) % 512;
    gfx->fillTriangle(x, groundY - 5, x + 5, groundY - 13 - i % 3 * 2, x + 10, groundY - 5, C565(0x3c,0x94,0x40));
    gfx->fillRect(x, groundY + 10, 8, 5, C565(0x78,0xcc,0x58));
  }
  for (int i = 0; i < 12; i++) {
    const int x = 490 - (road + i * 44) % 528, y = groundY + 24 + (i * 13) % 26;
    gfx->fillRoundRect(x, y, 10 + i % 3 * 4, 5, 2, C565(0xc8,0x94,0x58));
    gfx->fillRoundRect(x + 14, y + 44, 16, 6, 3, C565(0x98,0x64,0x3c));
  }
  const int ox = (int)runnerObstacleX;
  gameShadow(ox + 13, groundY + 1, 20);
  gameThumb(OBSTACLE[runnerFoe], ox + 13, groundY + 3, 50, 58);
  const int air = 315 - (int)runnerY;
  if (!air) for (int i = 0; i < 3; i++) { const int k = (now / 60 + i * 3) % 9; gfx->fillCircle(runnerX - 8 - k * 4, groundY - 2 - k, 5 - k / 2, C565(0xf0,0xdc,0xb4)); }
  gamePet(PMD_WALKR, runnerX + 17, groundY + 3, air);
  gameHud(title, tone, gameScore, -1, pet.runnerHi);
  gameHit();
  if (!gameScore) {
    const char *hint = tr6("TOCA PARA SALTAR","TOUCH TO JUMP","TOUCHE POUR SAUTER","TIPPE ZUM SPRUNG","TOCCA PER SALTARE","TOCA PARA SALTAR");
    const int w = strlen(hint) * 12 + 32;
    gfx->fillRoundRect(CX - w / 2, 176, w, 36, 18, UI_WHITE); gfx->fillRoundRect(CX - w / 2 + 3, 179, w - 6, 30, 15, tone); cardTextC(hint, CX, 187, 2, UI_WHITE);
  }
  gfx->flush();
}

// ---- sac d'entrainement : ton Pokemon frappe a chaque toucher ----
void renderSack() {
  const uint32_t now = millis();
  const uint16_t tone = C565(0xb8,0x3c,0x44);
  const char *title = tr6("FUERZA","STRENGTH","FORCE","KRAFT","FORZA","FORCA");
  if (sackOverUntil) {
    if (now > sackOverUntil) { sackOpen = false; return; }
    char g[18]; snprintf(g, sizeof(g), T(S_STR_GAIN_FMT), sackGain);
    resultPanel(title, tone, sackHits, sackNewHi && sackHits > 0, pet.strHi, g);
    return;
  }
  if (now >= sackUntil) {                      // fin des 10 secondes
    sackNewHi = sackHits > pet.strHi;
    sackGain = pet.trainStrength(sackHits);
    sfxPlay(sackNewHi ? SFX_MEDAL : SFX_PLAY);
    sackOverUntil = now + 3500;
    return;
  }
  sackShake *= powf(0.84f, gameStep());
  drawGameScene();
  const int off = (int)(sackShake * 1.6f * sinf(now * 0.05f)), x = 288 + off;
  const bool punch = sackShake > 7;
  const uint16_t wood = C565(0x8c,0x58,0x30), woodDark = C565(0x5c,0x38,0x20);
  // Portique en bois, chaine et sac bombe.
  gameShadow(288, 382, 74);
  gfx->fillRect(372, 118, 16, 264, woodDark); gfx->fillRect(374, 118, 9, 264, wood);
  gfx->fillRoundRect(250, 110, 146, 18, 6, woodDark); gfx->fillRoundRect(252, 111, 142, 10, 5, wood);
  for (int i = 0; i < 4; i++) gfx->drawCircle(288 + off * i / 4, 134 + i * 9, 5, C565(0x50,0x58,0x68));
  gfx->fillRoundRect(x - 45, 165, 90, 166, 34, C565(0x5a,0x14,0x1c));
  gfx->fillRoundRect(x - 41, 169, 82, 158, 30, C565(0xc8,0x40,0x40));
  gfx->fillRoundRect(x - 32, 182, 13, 126, 6, C565(0xe8,0x78,0x70));
  gfx->fillRoundRect(x + 20, 182, 14, 126, 6, C565(0x98,0x28,0x30));
  gfx->fillRect(x - 41, 238, 82, 22, C565(0xf4,0xec,0xdc)); gfx->fillRect(x - 41, 256, 82, 4, C565(0xc4,0xb4,0xa0));
  drawPokeball(x, 249, 1, 0);
  gamePet(punch ? PMD_WALKR : PMD_IDLE, punch ? 196 : 164, 384, punch ? 10 : 0);
  if (punch) for (int i = 0; i < 7; i++) { const float a = i * 0.9f; const int d = 46 - (int)sackShake; gameStar(x - 40 + (int)(cosf(a) * d), 290 + (int)(sinf(a) * d), 9, i & 1 ? GAME_GOLD : UI_WHITE); }
  gameHud(title, tone, sackHits, -1, pet.strHi);
  const char *hint = T(S_HIT_FAST); const int w = strlen(hint) * 12 + 28;
  if (sackHits < 3) { const int x0 = 238 - w; gfx->fillRoundRect(x0, 196, w, 34, 17, UI_WHITE); gfx->fillRoundRect(x0 + 3, 199, w - 6, 28, 14, tone); cardTextC(hint, x0 + w / 2, 206, 2, UI_WHITE); }
  gameTimer(sackUntil - now, 10000);
  gfx->flush();
}

void renderGame() {
  switch (gameMode) {
    case 1: renderCatchGame(); break;
    case 2: renderMemoGame(); break;
    case 3: renderCleanGame(); break;
    case 4: renderTypeGame(); break;
    case 5: renderRunnerGame(); break;
    default: renderBallGame();
  }
}

// Rencontre : le Pokemon sauvage, son nom et son niveau, puis deux boutons.
void drawWildPrompt() {
  const uint16_t tone = C565(0xd8,0x48,0x40);
  gfx->fillRoundRect(76, 129, 314, 210, 24, cardDeep(tone, 6));
  gfx->fillRoundRect(76, 124, 314, 210, 24, uiPanel());
  gfx->fillRoundRect(76, 124, 314, 42, 22, tone); gfx->fillRect(76, 146, 314, 20, tone);
  const char *q = T(S_WILD_Q); const uint8_t s = cardFit(q, 290, 3);
  cardTextC(q, CX, 146 - 4 * s, s, UI_WHITE);
  gfx->fillRoundRect(94, 172, 62, 50, 12, lerp565(DEX_TBL[wildPromptDex].accent, uiPanel(), 12, 18));
  gameThumb(wildPromptDex, 125, 218, 44, 56);
  const char *name = dexName(wildPromptDex);
  cardText(name, 168, 179, cardFit(name, 214, 2), uiInk());
  char lv[16]; snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)wildPromptLevel);
  cardText(lv, 168, 202, 2, C565(0xc8,0x84,0x10));
  battleKey(93, 226, 280, 46, T(S_FIGHT), tone);
  battleKey(93, 278, 280, 46, T(S_LATER), C565(0x66,0x70,0x88));
}
