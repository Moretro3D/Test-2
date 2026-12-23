// TamaPoke - tamagotchi pixel art inspirado en la gen 1
// para Waveshare ESP32-S3-Touch-AMOLED-1.75
//
// Librerias (Library Manager o repo de Waveshare):
//   - "GFX Library for Arduino" (moononournation), con soporte CO5300 QSPI
//   - "SensorLib" (Lewis He), driver tactil CST9217
//
// Placa: ESP32S3 Dev Module | Flash 16MB | PSRAM: OPI PSRAM | USB CDC On Boot: Enabled
//
// Los sprites y la tabla de especies se generan con tools/sprites.py (emit).

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_sleep.h>
#include "Arduino_GFX_Library.h"
#include "TouchDrvCSTXXX.hpp"
#include "pin_config.h"
#include "species.h"
#include "dex.h"
#define SPRITE_AUDIT_BUILD 0
#include "pet.h"
#include "sdmon.h"
#include "battle_stage.h"
#include "scene_art.h"
#include "rtcbat.h"
#include "i18n.h"
#include "audio.h"
#include "battle.h"
#include "brand_logo.h"
#include "build_id.h"
#include "battle_ball_icon.h"
#include "local_link.h"
#ifdef POKETAMA_LOCAL_PLAY
static uint8_t localPage=0;
static uint8_t localDestination=0;
static char lobbySelection[16]{};
static PmdMon localOpponent;
static PmdMon localOffer;
static uint8_t exchangeStage=0;
static uint16_t exchangeDex=0;
static uint64_t exchangeOfferId=0;
static bool exchangeSaveFailed=false;
static bool exchangeRetired=false;
static int exchangeIndex=-1;
static bool exchangeShinyTab=false;
static bool exchangeShiny=false;
static void renderLocalExchange();
static void stepExchangeDex(int direction);
static void renderLocalDuel();
struct HomeTabPixel { uint8_t x,y; uint16_t color; };
#include "home_tab_pixels.h"
static bool homeTabHit(int x,int y,int left,int top) {
  int dx=x-233, dy=y-233;
  return dx*dx+dy*dy<=233*233 && x>=left && x<left+52 && y>=top && y<top+54;
}
#endif
#include "capture_bonus_ball_sprites.h"
#include "boot_anim.h"
#include "battle_ground_map.h"
#include "battle_sprite_layout.h"
#include <SD_MMC.h>
#include "capture_identity.h"
static bool drawArenaArt(Arduino_GFX *display, const char *region, uint8_t index) {
  if (!sdReady) return false;
  char path[48];
  snprintf(path,sizeof(path),"/backgrounds/arena_%s_%u.art",region,unsigned(index));
  File f=SD_MMC.open(path,FILE_READ);
  constexpr int side=233;
  char magic[4];
  if (!f || f.read(reinterpret_cast<uint8_t*>(magic),4)!=4) return false;
  if (!memcmp(magic,"PTF1",4) && f.size()==4+2*466*466) {
    uint16_t rgb[466];
    for (int y=0;y<466;y++) {
      if (f.read(reinterpret_cast<uint8_t*>(rgb),sizeof(rgb))!=sizeof(rgb)) return false;
      display->draw16bitRGBBitmap(0,y,rgb,466,1);
    }
    return true;
  }
  if (f.size()!=4+512+side*side || memcmp(magic,"PTA1",4)) return false;
  uint16_t palette[256];
  uint8_t row[side];
  if (f.read(reinterpret_cast<uint8_t*>(palette),sizeof(palette))!=sizeof(palette)) return false;
  // Fiches d'arene : la scene remonte pour poser les deux socles a la meme
  // hauteur, bien visibles sur l'ecran rond. Le sol situe dessous est etire.
  const bool kanto=!strcmp(region,"kanto");
  const int shift=kanto?38:21, floorRow=kanto?202:185;
  int loaded=-1;
  for (int y=0;y<side;y++) {
    const int from=y<floorRow-shift ? y+shift :
      floorRow+(y-floorRow+shift)*(side-floorRow)/(side-floorRow+shift);
    for (;loaded<from;loaded++) if (f.read(row,sizeof(row))!=sizeof(row)) return false;
    for (int x=0;x<side;x++) display->fillRect(x*2,y*2,2,2,palette[row[x]]);
  }
  return true;
}
constexpr int ARENA_FEET_Y=299;  // pieds du champion et de son Pokemon
#ifdef POKETAMA_LOCAL_PLAY
// Popup Mode local : visuel PTT2 (RGB565, 1 pixel = 1 pixel ecran) garde en
// PSRAM tant qu'il est ouvert. Taille identique dans tools/pack_arena_art.py.
constexpr int LOCAL_POPUP_W=244, LOCAL_POPUP_H=241, LOCAL_POPUP_X=111, LOCAL_POPUP_Y=112;
constexpr uint16_t LOCAL_POPUP_KEY=0xF81F;
static uint16_t *localPopupPixels=nullptr;
static void releaseLocalPopup() {
  if(localPopupPixels) { free(localPopupPixels); localPopupPixels=nullptr; }
}
static bool drawLocalPopup(Arduino_GFX *display) {
  constexpr size_t bytes=size_t(LOCAL_POPUP_W)*LOCAL_POPUP_H*2;
  if(!localPopupPixels) {
    if(!sdReady) return false;
    File f=SD_MMC.open("/backgrounds/arena_local_3.art",FILE_READ);
    uint8_t header[8];
    if(!f || f.size()!=sizeof(header)+bytes || f.read(header,sizeof(header))!=sizeof(header) ||
       memcmp(header,"PTT2",4) || (header[4]|(header[5]<<8))!=LOCAL_POPUP_W ||
       (header[6]|(header[7]<<8))!=LOCAL_POPUP_H) return false;
    localPopupPixels=static_cast<uint16_t*>(ps_malloc(bytes));
    if(!localPopupPixels) return false;
    if(f.read(reinterpret_cast<uint8_t*>(localPopupPixels),bytes)!=bytes) { releaseLocalPopup(); return false; }
  }
  const uint16_t *pixel=localPopupPixels;
  for(int y=0;y<LOCAL_POPUP_H;y++) for(int x=0;x<LOCAL_POPUP_W;x++,pixel++)
    if(*pixel!=LOCAL_POPUP_KEY) display->drawPixel(LOCAL_POPUP_X+x,LOCAL_POPUP_Y+y,*pixel);
  return true;
}
#endif
#include "radar_forest.h"

// Version del firmware. Subir este numero en cada release (y manifest.json para
// el instalador web). Se muestra en la pantalla de ajustes y por serie al arrancar.
constexpr uint8_t BOX_BG_COUNT=16;
#define FW_VERSION "1.51.5-moretro3d-v13"
#define HELP_PAGE_COUNT 6
#ifdef POKETAMA_TEST_MENU
constexpr uint8_t HELP_VISIBLE_COUNT = HELP_PAGE_COUNT + 1;
bool testPasswordInput=false;
bool testPasswordRejected=false;
bool testArenaUnlock=false;
#else
constexpr uint8_t HELP_VISIBLE_COUNT = HELP_PAGE_COUNT;
#endif
#define HELP_LINE_COUNT 6

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(
  bus, LCD_RESET, 0 /*rotation*/, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
// Framebuffer completo en PSRAM: dibujamos todo y hacemos flush() (sin parpadeo)
Arduino_Canvas *gfx = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, panel);

TouchDrvCST92xx touch;
Pet pet;
bool testArenasAvailable() {
#ifdef POKETAMA_TEST_MENU
  return pet.testSession && testArenaUnlock;
#else
  return false;
#endif
}

// sprite animado de la SD para la especie actual (si existe el archivo)
SdMon mon;          // sprite B/N (respaldo y minijuego si no hay PMD)
PmdMon pmd;         // sprite PMD multi-accion (pantalla principal)
PmdMon evoPmd;      // forma anterior, solo durante el parpadeo de evolucion
PmdMon wildPmd;     // rival salvaje en la pantalla de combate
int16_t monFor = -2;
bool monShinyFor = false;

// comportamiento del bicho en pantalla
struct {
  uint8_t mode = 0;     // 0 idle, 1 paseo, 2 gesto one-shot
  uint8_t act = PMD_IDLE;
  uint32_t t0 = 0;      // inicio de la animacion en curso
  uint32_t until = 0;   // fin del estado actual
  float x = 233, targetX = 233;
} beh;
#define PET_GROUND 304  // linea de suelo de la mascota
PmdMon galleryPmd;  // sprite grande de la vista detalle de la galeria (PMD/TPK2, legal)

// galeria pokedex
bool galleryOpen = false;
bool galleryDirty = false;
int galleryPage = 0;        // pages de 12 Pokemon, grille 4 x 3
int16_t galleryDetail = 0;  // dex en vista detalle, 0 = rejilla
bool shinyDexMode = false;  // Pokédex normal à gauche, Shinydex à droite
bool galleryInfoOpen = false;

bool screenOff = false;       // pulsacion corta del boton PWR
bool screenAutoOff = false;   // eteint par inactivite : un simple appui rallume
constexpr uint32_t SCREEN_AUTO_OFF_MS = 10UL * 60UL * 1000UL;
bool cardOpen = false;        // ficha del bicho (deslizar vertical)
bool kbOpen = false;          // teclado para renombrar al bicho
char nameBuf[12] = "";
uint8_t nameLen = 0;
#define CARD_COUNT 9
uint8_t cardPage = 0;         // 0 profil, 1 boite, 2 combat, 3 arenes Kanto, 4 caractere, 5 quotidien, 6 medailles, 7 progres, 8 expedition
uint16_t boxPage = 0;
uint8_t boxSort = 0;          // 0 dex, 1 tipo, 2 criados primero
int16_t boxSelectionDex = 0;  // popup de choix, sans quitter la Boite
static bool boxSelectionShiny=false;
static uint64_t boxSelectionId=0;
struct BoxEntry {
  int16_t dex=0;
  bool shiny=false;
  uint64_t id=0;
  bool hasProfile=false;
  bool sent=false;
};
static BoxEntry boxDisplayedEntryAt(uint16_t index);
static bool boxExtra(const BoxEntry &entry,uint16_t index);
static uint16_t boxEntryCount();
uint8_t boxFavoriteView = 0;  // 0=tous, 1=Favori 1, 2=Favori 2, 3=Shiny
bool expeditionTrainChoiceOpen = false;
bool clockOpen = false;       // pantalla de ajuste de hora (deslizar abajo)
int clockH = 12, clockM = 0;  // hora en edicion
bool powerSave = false;       // ahorro opcional: off por defecto
bool darkMode = false;        // thème sombre manuel, persistant
bool showHomeGym = true;      // affiche l'arene et son raccourci sur l'accueil
uint8_t settingsPage = 0;     // 0 = réglages principaux, 1 = affichage/cadres
uint8_t boxBgPreview = 0;
bool helpOpen = false;
uint8_t helpPage = 0;
bool uiDirty = true;
bool cardDirty = true;
bool clockDirty = true;
bool helpDirty = true;
bool keyboardDirty = true;
bool gameMenuDirty = true;
bool battleDirty = true;
bool starterDirty = true;

// escena de bano: espuma sobre el bicho y limpieza al reventar
uint32_t bathUntil = 0;
bool bathPending = false;
struct { int16_t x, y; uint8_t r, ph; } bubbles[14];
uint32_t feedMenuUntil = 0;   // selector de comida abierto hasta este millis
uint32_t nextAmbientSoundAt = 0;

// minijuego "toques": mantener la pokeball en el aire
bool gameOpen = false;
bool gameMenuOpen = false;
uint8_t gameMode = 0;  // 0 ball, 1 catch, 2 memo, 3 clean, 4 type, 5 runner
uint32_t gameOverUntil = 0;
float ballX, ballY, ballVX, ballVY, gamePetX;
uint8_t gameScore, gameMisses;
float hitX, hitY;             // ultimo golpe (anillo de impacto)
uint32_t hitTime = 0;
uint32_t ballLastHitAt = 0;
bool gameNewHi = false;
uint8_t gameGain = 0;
uint32_t catchUntil = 0, catchTargetUntil = 0;
int16_t catchX = 0, catchY = 0;
uint8_t catchIcon = 0;
uint8_t memoSeq[14] = { 0 };
uint8_t memoLen = 0, memoShow = 0, memoInput = 0, memoRounds = 0;
uint32_t memoNextAt = 0;
bool memoShowing = false;
int8_t memoActivePad = -1, memoFlashPad = -1, memoHintPad = -1;
bool memoFlashGood = false;
uint32_t memoFlashUntil = 0, memoFailUntil = 0, memoTurnUntil = 0;
int16_t cleanX[4] = { 0 }, cleanY[4] = { 0 };
bool cleanAlive[4] = { false };
uint32_t cleanUntil = 0, cleanSpawnAt = 0;
uint8_t cleanActive = 0;
uint8_t typeEnemy = TYPE_GRASS;
float runnerY = 0, runnerVY = 0, runnerObstacleX = 0;
uint32_t runnerLastFrameAt = 0;
bool runnerGrounded = true;
uint8_t typeChoice[3] = { TYPE_FIRE, TYPE_WATER, TYPE_GRASS };
uint8_t typeCorrect = 0;
uint32_t typeUntil = 0;

// saco de entrenamiento (entrena la fuerza)
bool sackOpen = false;
uint32_t sackUntil = 0, sackOverUntil = 0;
uint16_t sackHits = 0;
float sackShake = 0;
uint8_t sackGain = 0;
bool sackNewHi = false;

bool battleOpen = false;
bool battleResolved = false;
int16_t battleDex = 0;
uint8_t battleLevel = 1;
BattleStats battlePlayer = {};
BattleStats battleEnemy = {};
BattleResult battleResult = {};
BattleRuntime battleRun = {};
BattleTurnResult battleTurn = {};
BattleAction battleLastAction = BATTLE_ATTACK;
BattleReward battleReward = {};
char battleMsg[28] = "";
uint32_t battleAttackMenuUntil = 0;
bool battleCatchOffered = false;
bool battleCatchTried = false;
bool battleBallPicker = false;
bool battleMasterConfirm = false;
uint8_t battleBallUsed = 0;
uint8_t battleBallRoll = 0;
const char *const CAPTURE_BALL_NAMES[]={"POKE BALL","SUPER BALL","HYPER BALL","MASTER BALL"};
bool battleCatchDone = false;
bool battleCatchSuccess = false;
bool battleRespectCatch = false;
uint8_t battleCatchChance = 0;
uint8_t battleCatchAnimPhase = 0; // 0 rien, 1 lancer, 2 attente, 3 capture, 4 echec
uint32_t battleCatchAnimStart = 0;
bool battleLowHpWarned = false;
bool battleEnemyShiny = false;
uint32_t battleShinyFxUntil = 0;
uint8_t battlePlayerSex = 2, battleEnemySex = 2; // 0 mâle, 1 femelle, 2 sans sexe
bool battleArena = false;
uint8_t battleArenaIndex = 0;
uint8_t battleArenaRegion = 0; // 0 Kanto, 1 Johto
bool battleArenaBadgeWon = false;
bool biomeSelectOpen = false;
bool biomeDirty = true;
uint8_t biomeSelected = 0;
uint32_t biomeSearchUntil = 0;
int16_t biomeSearchDex = 0;
uint8_t biomeSearchLevel = 1;
int8_t battleEnvironmentBiome = -1;
bool biomeBattlePending = false;
int8_t kantoArenaDetail = -1;
int8_t arenaRequirementInfo = -1; // fiche expliquant pourquoi une arene est grisee
uint8_t arenaRegion = 0; // onglet actuellement affiche
constexpr int ARENA_FIGHT_X=166, ARENA_FIGHT_Y=302;
constexpr int ARENA_FIGHT_W=134, ARENA_FIGHT_H=46;
static const int16_t KANTO_LEADER_DEX[8] = { 95, 121, 26, 45, 110, 65, 59, 112 };
static const uint8_t KANTO_LEADER_LEVEL[8] = { 12, 20, 28, 36, 45, 54, 64, 76 };
static const uint8_t KANTO_REQUIRED_LEVEL[8] = { 10, 18, 26, 34, 43, 52, 62, 75 };
static const uint8_t KANTO_REQUIRED_CAUGHT[8] = { 3, 8, 15, 25, 40, 58, 82, 110 };
// Albert, Hector, Blanche, Mortimer, Chuck, Jasmine, Fredo et Sandra.
static const int16_t JOHTO_LEADER_DEX[8] = { 17, 123, 241, 94, 62, 208, 221, 230 };
static const uint8_t JOHTO_LEADER_LEVEL[8] = { 58, 64, 70, 76, 82, 88, 94, 100 };
static const uint8_t JOHTO_REQUIRED_LEVEL[8] = { 55, 61, 67, 73, 79, 85, 92, 100 };
static const uint8_t JOHTO_REQUIRED_CAUGHT[8] = { 5, 12, 20, 30, 42, 56, 72, 90 };

#define WILD_COOLDOWN_MS (20UL * 60UL * 1000UL)
#define WILD_PROMPT_MS 20000UL
#define WILD_CHECK_MS 60000UL
uint32_t wildPromptUntil = 0;
uint32_t nextWildEligible = 0;
uint32_t lastWildCheck = 0;
int16_t wildPromptDex = 0;
uint8_t wildPromptLevel = 1;

#define PET_EVENT_COOLDOWN_MS (15UL * 60UL * 1000UL)
#define PET_EVENT_PROMPT_MS 18000UL
#define PET_EVENT_CHECK_MS 60000UL
uint32_t petEventUntil = 0;
uint32_t nextPetEventEligible = 0;
uint32_t lastPetEventCheck = 0;
uint8_t petEventType = PET_EVENT_BERRY;
uint32_t petEventFeedbackUntil = 0;
char petEventMsg[18] = "";
bool spriteAuditShiny = false;

// las 9 especies con sprite propio en flash (respaldo sin SD): dex -> indice
int flashIdxForDex(int16_t dex) {
  static const int8_t IDX[10] = { -1, 3, 4, 5, 0, 1, 2, 6, 7, 8 };
  return (dex >= 1 && dex <= 9) ? IDX[dex] : -1;
}

// L'edition normale affiche les numeros nationaux 001 a 386 tels quels.
uint16_t displayedDexNumber(int16_t dex) { return dex; }

bool hasPreEvolution(int16_t dex) {
  if (dex < 1 || dex > DEX_COUNT) return false;
  for (int16_t i = 1; i <= DEX_COUNT; i++)
    if (DEX_TBL[i].evolvesTo == dex) return true;
  return false;
}

#define CX 233  // centro de la pantalla redonda
#define CY 233
#define PET_CY 202  // centro vertical del sprite

static const uint16_t INK_K = 0x18C4;  // spriteColor('k')

void loadPowerSave() {
  Preferences p;
  p.begin("tamapoke", true);
  powerSave = p.getBool("psave", false);
  p.end();
}

void setPowerSave(bool on) {
  powerSave = on;
  Preferences p;
  p.begin("tamapoke", false);
  p.putBool("psave", powerSave);
  p.end();
}

#define C565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
// Texte dans la langue choisie, dans l'ordre de l'enum Lang.
static inline const char *tr6(const char *es,const char *en,const char *fr,const char *de,const char *it,const char *pt) {
  const char *const words[LANG_COUNT]={es,en,fr,de,it,pt};
  return words[gLang<LANG_COUNT?gLang:LANG_EN];
}
static void printCentered(const char *text,int cx,int y,uint8_t size) {
  gfx->setTextSize(size);
  gfx->setCursor(cx-int(strlen(text))*3*size,y);
  gfx->print(text);
}
void loadDarkMode() {
  Preferences p;
  p.begin("tamapoke", true);
  darkMode = p.getBool("darkui", false);
  showHomeGym = p.getBool("homegym", true);
  p.end();
}

void setDarkMode(bool on) {
  darkMode = on;
  Preferences p;
  p.begin("tamapoke", false);
  p.putBool("darkui", darkMode);
  p.end();
  uiDirty = cardDirty = galleryDirty = clockDirty = helpDirty = true;
}

void setHomeGymVisible(bool on) {
  showHomeGym = on;
  Preferences p;
  p.begin("tamapoke", false);
  p.putBool("homegym", showHomeGym);
  p.end();
  uiDirty = clockDirty = true;
}

// Palette dynamique de l'interface. Les sprites conservent leurs vraies couleurs.
uint16_t uiBg()    { return darkMode ? C565(0x0b,0x0e,0x18) : UI_BG_DAY; }
uint16_t uiPanel() { return darkMode ? C565(0x19,0x20,0x31) : UI_WHITE; }
uint16_t uiPanel2(){ return darkMode ? C565(0x22,0x2b,0x40) : C565(0xf7,0xf5,0xed); }
uint16_t uiInk()   { return darkMode ? C565(0xee,0xf1,0xff) : UI_INK; }
uint16_t uiSub()   { return darkMode ? C565(0x9f,0xaa,0xc6) : UI_TRACK; }
uint16_t uiLine()  { return darkMode ? C565(0x44,0x50,0x70) : UI_TRACK; }

// Choisit automatiquement un texte noir ou blanc selon la luminosité du fond.
// Évite les textes blancs illisibles sur les cartes claires en mode sombre.
uint16_t uiContrastText(uint16_t bg) {
  uint8_t r = ((bg >> 11) & 0x1F) << 3;
  uint8_t g = ((bg >> 5)  & 0x3F) << 2;
  uint8_t b = ( bg        & 0x1F) << 3;
  // Luminance perceptuelle entière ~ 0.299R + 0.587G + 0.114B
  uint16_t lum = (uint16_t)(r * 3 + g * 6 + b) / 10;
  return lum >= 145 ? C565(0x08,0x0a,0x0f) : C565(0xf4,0xf6,0xfb);
}



// botones de icono siguiendo el arco inferior de la pantalla redonda
// (los exteriores van mas altos para no salirse del circulo)
struct Btn {
  int16_t cx, cy;
  const char *const *icon;
  uint8_t frameSize;
  uint8_t iconSize;
  uint8_t hitRadius;
  int8_t iconDx;
  int8_t iconDy;
};
Btn buttons[5] = {
  // cx, cy, sprite, cadre, icone, tactile, dx, dy
  { 108, 388, SPR_ICON_FOOD,  52, 32, 30, 0, 0 },
  { 170, 408, SPR_ICON_PLAY,  52, 28, 30, 0, 0 },
  { 233, 416, SPR_ICON_LIGHT, 52, 32, 30, 0, 0 },
  { 296, 408, SPR_ICON_CLEAN, 52, 32, 30, 0, 0 },
  { 358, 388, SPR_ICON_PLAY,  52, 28, 30, 0, 0 }, // combat direct
};

// grietas del huevo (pixeles 'k' sobre el sprite)
static const uint8_t CRACK1[][2] = { {15,8},{16,9},{15,10} };
static const uint8_t CRACK2[][2] = { {11,13},{12,14},{11,15},{20,12},{19,13},{20,14} };
// estrellas del modo noche
static const uint16_t STARS[][2] = { {120,140},{330,120},{370,210},{95,230},{280,90},{160,95} };

bool wasPressed = false;
// Premier demarrage : choix de generation, puis starter via trois Pokeballs.
static const int16_t STARTER_DEX[3][3] = {
  { 1, 4, 7 },       // Kanto : Bulbizarre, Salameche, Carapuce
  { 152, 155, 158 }, // Johto : Germignon, Hericendre, Kaiminus
  { 252, 255, 258 }  // Hoenn : Arcko, Poussifeu, Gobou
};
uint8_t starterGeneration = 0; // 0 = choix 1G/2G/3G, sinon 1..3
int16_t starterPreviewDex = 0; // popup de confirmation
bool starterLanguageChosen = false; // langue obligatoire avant la generation
#define STARTER_GEN_Y 128
#define STARTER_GEN_H 64
#define STARTER_BALL_Y 226
#define STARTER_BALL_R 42
// boton-CTA de evolucion (centrado, mitad de pantalla)
#define EVO_BTN_W 256
#define EVO_BTN_H 64
#define EVO_BTN_X (CX - EVO_BTN_W / 2)
#define EVO_BTN_Y 172
// boton-CTA de despedida (mas ancho: lleva el nombre + frase)
#define FAR_BTN_W 408
#define FAR_BTN_H 58
#define FAR_BTN_X (CX - FAR_BTN_W / 2)
#define FAR_BTN_Y 176
// el CST9217 avisa por el pin INT cuando hay datos tactiles; lo usamos para no
// leer el bus I2C mientras el chip esta dormido (esa lectura se colgaba ~1s)
volatile bool gTouchIrq = false;
void IRAM_ATTR touchIsr() { gTouchIrq = true; }
uint32_t lastRender = 0;
uint32_t lastLoopStart = 0;
uint32_t perfRenderLastMs = 0, perfRenderMaxMs = 0;
uint32_t perfLoopLastMs = 0, perfLoopMaxMs = 0;
uint32_t perfRenderCount = 0, perfRenderSkipCount = 0;
// proteccion del AMOLED: atenuado por inactividad
uint32_t lastInteract = 0;
uint8_t dimStage = 0;        // 0 despierto, 1 atenuado (90s), 2 casi apagado (5min)
bool swallowGesture = false; // el toque que despierta no acciona nada
uint32_t ignoreTouchUntil = 0;
uint32_t holdStart = 0;     // pulsacion larga sobre el bicho
uint8_t choiceKind = 0;     // dialogue de decision : 0 aucun, 1 evolution, 2 forme d'Evoli
uint8_t eeveePick = 0;      // forme selectionnee dans EEVEE_FORMS
uint32_t choiceUntil = 0;   // se cierra solo a este millis
int16_t tX0, tY0, tXl, tYl; // gesto en curso (inicio y ultima posicion)
uint32_t tStart = 0;
bool holdFired = false;
bool volumeDrag = false;

void markUiDirty() {
  uiDirty = true;
  starterDirty = true;
  cardDirty = true;
  clockDirty = true;
  helpDirty = true;
  keyboardDirty = true;
  gameMenuDirty = true;
  battleDirty = true;
  biomeDirty = true;
  galleryDirty = true;
}

void lockTouchBrief(uint16_t ms = 160) {
  uint32_t until = millis() + ms;
  if (until > ignoreTouchUntil) ignoreTouchUntil = until;
  wasPressed = false;
  swallowGesture = true;
}

const char *screenName() {
  if (pet.awaitingStarter()) return "starter";
  if (biomeSelectOpen) return biomeSearchUntil ? "biome-search" : "biome-select";
  if (galleryOpen) return galleryDetail ? "gallery-detail" : "gallery-grid";
  if (gameOpen) return "game";
  if (sackOpen) return "sack";
  if (battleOpen) return battleResolved ? "battle-result" : "battle";
  if (kbOpen) return "keyboard";
  if (helpOpen) return "help";
  if (clockOpen) return "settings";
  if (cardOpen) return "card";
  if (gameMenuOpen) return "game-menu";
  return screenOff ? "screen-off" : "main";
}

bool staticScreenClean() {
  if (pet.awaitingStarter()) return !starterDirty;
  if (biomeSelectOpen) return !biomeDirty;
  if (galleryOpen && !galleryDetail) return !galleryDirty;
  if (battleOpen) return !battleDirty;
  if (kbOpen) return !keyboardDirty;
  if (helpOpen) return !helpDirty;
  if (clockOpen) return !clockDirty;
  if (cardOpen) return !cardDirty;
  if (gameMenuOpen) return !gameMenuDirty;
  return false;
}

void drawBiomeCanvasBackground(uint8_t biome);
// Logo et textes poses sur le decor deja present dans le framebuffer.
static void drawBrandPage(uint16_t *screen) {
  // Le contenu reel du logo est decale d'un demi-pixel a gauche : +1 px donne
  // le centre optique exact dans le disque 466x466.
  if(screen) BootAnim::overlay(screen,BRAND_LOGO_PIXELS,BRAND_LOGO_ALPHA,
                               BRAND_LOGO_W,BRAND_LOGO_H,CX-BRAND_LOGO_W/2+1,96);
  auto label=[](const char *text,int x,int y,uint8_t size,uint16_t color) {
    gfx->setTextSize(size);
    gfx->setTextColor(C565(0x08,0x10,0x1c));  // contour sombre, lisible sur l'herbe
    for(int dy=-size;dy<=size;dy+=size) for(int dx=-size;dx<=size;dx+=size)
      if(dx || dy) { gfx->setCursor(x+dx,y+dy); gfx->print(text); }
    gfx->setTextColor(color);
    gfx->setCursor(x,y); gfx->print(text);
  };
  label("PokeTama",CX-70,284,3,UI_WHITE);
  label("Moretro3D",CX-79,326,3,C565(0xff,0x3b,0x45));
  label("V14",CX-18,366,2,C565(0x61,0xda,0xf2));
#ifdef POKETAMA_LOCAL_PLAY
  // Version de test : numero affiche aussi sur la page d'installation.
  label(POKETAMA_BUILD,CX-int(strlen(POKETAMA_BUILD))*6,392,2,UI_WHITE);
#endif
}

// Joue l'ouverture dans la foret et laisse la page de marque a l'ecran. Sans
// PSRAM libre, la page s'affiche directement.
static void playBootAnimation() {
  uint16_t *screen=gfx->getFramebuffer();
  constexpr size_t bytes=size_t(BootAnim::SIDE)*BootAnim::SIDE*2;
  uint16_t *page=screen?static_cast<uint16_t*>(ps_malloc(bytes)):nullptr;
  uint16_t *scene=page?static_cast<uint16_t*>(ps_malloc(bytes)):nullptr;
  drawBiomeCanvasBackground(2);  // foret du radar : clairiere d'herbe boisee
  if(scene) memcpy(scene,screen,bytes);
  drawBrandPage(screen);
  if(!scene) { free(page); gfx->flush(); panel->setBrightness(120); return; }
  memcpy(page,screen,bytes);
  uint32_t started=millis();
  bool lit=false;
  while(true) {
    uint32_t frameAt=millis(), elapsed=frameAt-started;
    BootAnim::frame(screen,page,scene,BATTLE_BALL_PIXELS,BATTLE_BALL_W,BATTLE_BALL_H,elapsed);
    gfx->flush();
    if(!lit) { panel->setBrightness(120); lit=true; }
    if(elapsed>=BootAnim::TOTAL_MS) break;
    uint32_t spent=millis()-frameAt;
    delay(spent<58?58-spent:1);  // meme marge DMA que la course : pas d'image noire
  }
  free(scene);
  free(page);
}

void setup() {
  Serial.setRxBufferSize(8192);  // la transferencia a SD llega en bloques de 2 KB
  Serial.begin(115200);
  // CRITICO: sin esto, Serial.print BLOQUEA el juego cuando no hay un
  // monitor serie abierto en el host (el bufer TX del USB CDC se llena
  // y nadie lo vacia) -> con timeout 0 los mensajes se descartan
  Serial.setTxTimeoutMs(0);
  Serial.printf("TamaPoke fw v%s build %s\n", FW_VERSION, POKETAMA_BUILD);
  loadLang();  // idioma guardado (ES por defecto)
  Wire.begin(IIC_SDA, IIC_SCL);
  // CST9217 (tactil), AXP2101 (PMU) y PCF85063 (RTC) comparten este bus I2C.
  // Red de seguridad para PMU/RTC (SensorLib NO respeta este timeout en el
  // tactil; el cuelgue del tactil dormido se resuelve gateando por INT, ver
  // handleTouch).
  Wire.setTimeOut(50);

  // CRITICO: encender la alimentacion del panel (BLDO1=OLED VDD 3.3V) ANTES de
  // inicializar el display. Si el PMU se reseteo (drenaje total), este rail
  // queda OFF y la pantalla se ve negra aunque el resto de la placa funcione.
  pmuEnablePanel();

  // QSPI a 80MHz (por defecto 40): el flush del framebuffer es el cuello de
  // botella del fps (~56ms a 40MHz). Si el panel mostrara basura, bajar a 40M.
  if (!gfx->begin(80000000)) Serial.println("gfx->begin() fallo");
  // Ecran eteint jusqu'a la premiere image complete : aucun flash noir.
  panel->setBrightness(0);
  playBootAnimation();

  touch.setPins(TP_RESET, TP_INT);
  bool touchOk = false;
  for (int i = 0; i < 3 && !touchOk; i++) {  // a veces falla al primer intento
    touchOk = touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL);
    if (!touchOk) delay(150);
  }
  if (!touchOk) Serial.println("CST9217 no detectado");
  // begin() deja el chip en modo comando (lee la identidad y no sale);
  // hace falta un reset por hardware para que vuelva a reportar toques
  touch.reset();
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);  // el panel esta montado girado 180 grados
  // INT activo-bajo: salta cuando hay datos. Gatea las lecturas I2C (ver loop)
  pinMode(TP_INT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TP_INT), touchIsr, FALLING);

  pet.begin();
#ifdef POKETAMA_LOCAL_PLAY
  LocalLink::loadDeviceName();
#endif
  sdBegin();
  pet.syncSdSave();
  Serial.printf("SAVE %s spec=%d lv=%u wins=%u losses=%u streak=%u\n",
                pet.saveLoadedFromNvs ? "loaded" : "created",
                pet.speciesId, pet.level(), pet.battleWins, pet.battleLosses, pet.battleStreak);

  // reloj real: aplica el tiempo que estuvo apagado
  rtcBegin();
  batBegin();
  pwrSetup();
  uint32_t e = rtcEpoch();
  if (e == 0) {
    rtcSetEpoch(1767225600UL);  // RTC virgen: semilla (la hora absoluta da igual,
    e = rtcEpoch();             // solo importan las diferencias)
    Serial.println("RTC sin hora: sembrado, sin progresion offline esta vez");
  }
  pet.syncClock(e);
  loadPowerSave();
  loadDarkMode();

  audioBegin();  // ES8311 + I2S + amplificador (suena un jingle de arranque)
  uint8_t audioHour=sceneHour();
  uint8_t audioTheme=(audioHour>=7 && audioHour<13) ? 0 : ((audioHour>=13 && audioHour<20) ? 1 : 2);
  audioPreloadMusic(audioTheme);  // réserve la PSRAM avant sprites/miniatures
  thumbs.load();
  shinyThumbs.load("/mons/thumbs_shiny.bin");

  // Laisse profiter de l'ecran de marque 0,9 seconde supplementaire une fois
  // l'initialisation terminee. Le framebuffer reste stable : aucun flash noir.
  delay(900);

  lastInteract = millis();
  ensureMon();
  render();
  lastRender = millis();
  updateBrightness(lastRender);
}

// carga/descarga el sprite de SD cuando cambia la especie
void ensureMon() {
  if (pet.speciesId == monFor && monShinyFor == pet.shiny && !sdDirty) return;
  sdDirty = false;
  monFor = pet.speciesId;
  monShinyFor = pet.shiny;
  mon.unload();
  pmd.unload();
  beh.x = beh.targetX = 233;
  beh.mode = 0;
  beh.until = 0;
  if (pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT) {
    pmd.load(pet.speciesId, pet.shiny);          // principal: PMD
    if (!pmd.loaded) mon.load(pet.speciesId, pet.shiny);  // respaldo: B/N
  }
}

bool mainScreenReadyForAmbientSound() {
  if (!audioMusicEnabled() || audioMode() < SOUND_LOW || screenOff || dimStage > 0) return false;
  // La musique reste continue dans toutes les pages et tous les menus. Elle ne
  // doit pas etre rechargee ni redemarree lors du retour a l'accueil.
  if (pet.sleeping || pet.ceremony) return false;
  if (battleOpen) return false;
  if (pet.evolving() || pet.wantEvolveButton()) return false;
  return true;
}

void maybePlayAmbientSound(uint32_t now) {
  if (!mainScreenReadyForAmbientSound()) {
    // Repart presque immediatement quand l'interruption legitime se termine.
    nextAmbientSoundAt = 0;
    return;
  }
  if (nextAmbientSoundAt == 0) nextAmbientSoundAt = now + 120;
  if (now < nextAmbientSoundAt) return;
  uint8_t hour=sceneHour();
  uint8_t theme=(hour>=7 && hour<13) ? 0 : ((hour>=13 && hour<20) ? 1 : 2);
  audioAmbientPlay(theme);
  nextAmbientSoundAt = now + 10;
}

void maybePlayCareReminder(uint32_t now) {
  // Le Pokemon peut appeler le joueur lorsque l'ecran est eteint ou assombri.
  // Une alerte au maximum toutes les 15 minutes evite les sons repetitifs.
  static uint32_t nextReminderAt = 0;
  if (nextReminderAt == 0) { nextReminderAt = now + 15UL * 60UL * 1000UL; return; }
  if (now < nextReminderAt || audioMode() == SOUND_OFF) return;
  if ((!screenOff && dimStage == 0) || pet.isEgg() || pet.sleeping || pet.ceremony) return;
  if (pet.lowestStat() >= 25) { nextReminderAt = now + 15UL * 60UL * 1000UL; return; }
  if (pet.energy < 25 && pet.energy <= pet.fullness && pet.energy <= pet.hygiene) sfxPlay(SFX_NEED_SLEEP);
  else if (pet.fullness < 25 && pet.fullness <= pet.hygiene) sfxPlay(SFX_NEED_HUNGER);
  else if (pet.hygiene < 25) sfxPlay(SFX_NEED_HYGIENE);
  else sfxPlay(SFX_HEART);
  speciesChirpPlay(pet.speciesId);
  nextReminderAt = now + 15UL * 60UL * 1000UL;
}

uint16_t renderIntervalMs() {
  if (screenOff) return 5000;

  if (battleOpen) return battleResolved ? 210 : 125;
  // La course garde une physique calculee avec le temps reel, mais limite les
  // transferts plein ecran. A 30 i/s, certaines revisions AMOLED recevaient le
  // frame suivant avant la fin du DMA precedent et affichaient un bref ecran
  // noir. 58 ms reste fluide visuellement et laisse une marge sure au panneau.
  if (gameOpen && gameMode == 5) return 58;
  if (gameOpen || sackOpen) return 78;

  // Pages statiques pilotées par Dirty : faible latence sans redraw permanent.
  if (galleryOpen || cardOpen || kbOpen || clockOpen || helpOpen || gameMenuOpen)
    return powerSave ? 400 : 135;

  // Le framebuffer 466x466 est envoye en entier au panneau. A 68 ms, un
  // nouveau flush pouvait commencer juste avant la fin du precedent pendant
  // manger, laver ou une interaction tactile : certaines revisions AMOLED
  // montraient alors une image noire tres breve. On conserve des animations
  // fluides, mais avec une marge DMA sure entre deux images completes.
  if (!powerSave) return 110;
  if (dimStage >= 2) return 650;
  if (dimStage >= 1) return 250;
  return 120;
}

bool lightSleepAllowed(uint32_t now) {
  if (!powerSave || usbPresent() || audioBusy() || Serial.available()) return false;
  // Sur certaines revisions AMOLED, le light-sleep coupe le bus/panel pendant
  // quelques millisecondes. Cela ressemblait a un refresh noir. On ne dort
  // donc plus tant qu'un seul pixel est visible, meme en mode attenue.
  if (!screenOff) return false;
#ifdef POKETAMA_LOCAL_PLAY
  if (LocalLink::open) return false;
#endif
  if (wasPressed || gTouchIrq || now < ignoreTouchUntil) return false;
  if (gameOpen || sackOpen || battleOpen || bathUntil) return false;
  if (pet.awaitingStarter() || feedMenuUntil || choiceKind || wildPromptUntil || petEventUntil) return false;
  if (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart()) return false;
  if (galleryOpen || cardOpen || kbOpen || clockOpen || helpOpen || gameMenuOpen) return false;
  return true;
}

uint16_t lightSleepMs(uint32_t now) {
  if (!lightSleepAllowed(now)) return 0;
  uint16_t maxMs = 750;
  uint16_t ri = renderIntervalMs();
  uint32_t sinceRender = now - lastRender;
  if (sinceRender < ri) {
    uint32_t untilRender = ri - sinceRender;
    if (untilRender < maxMs) maxMs = untilRender;
  }
  if (maxMs < 40) return 0;
  return maxMs;
}

void maybeLightSleep(uint32_t now) {
  uint16_t ms = lightSleepMs(now);
  if (!ms) return;

  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)TP_INT, 0);
  esp_light_sleep_start();

  if (digitalRead(TP_INT) == LOW || esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    gTouchIrq = true;
  }
}

void loop() {
  uint32_t now = millis();
#ifdef POKETAMA_LOCAL_PLAY
  if(LocalLink::open) {
    if(localPage<2 || (screenOff && LocalLink::canLeave(now))) { LocalLink::stop(); localOpponent.unload(); localOffer.unload(); localPage=0; }
    else if(LocalLink::tick(now)) {
      if(LocalLink::own.target && !localOpponent.loaded)
        localOpponent.load(LocalLink::peerDuel.dex,LocalLink::peerDuel.shiny);
      markUiDirty();
    }
    if(localPage==2 && !exchangeSaveFailed) {
      const auto &offer=LocalLink::peerDuel;
      auto step=LocalLink::stepExchange(now,
        [&] { return pet.canImportCapture(offer.captureId,offer.dex,offer.shiny,offer.profile); },
        [&] { return pet.importTestCapture(offer.captureId,offer.dex,offer.shiny,offer.profile); },
        [&] { return pet.retireSentCapture(LocalLink::own.captureId,exchangeDex,exchangeShiny); });
      if(step==LocalLink::ExchangeStep::Completed) exchangeRetired=true;
      if(step==LocalLink::ExchangeStep::Failed) exchangeSaveFailed=true;
      if(step!=LocalLink::ExchangeStep::None) markUiDirty();
    }
  }
#endif
  uint32_t loopStart = now;
  pet.update(now);

  // Au niveau requis, le bouton d'évolution laisse à nouveau le choix au
  // joueur. Les anciennes conditions « spéciales » restent supprimées.
  handleTouch();
  handleSerial();
  ensureMon();
  setPowerCacheInterval(powerSave ? 10000UL : 2000UL);
  pet.ensureDailyGoals();
  maybeOfferWildEncounter(now);
  maybeOfferPetEvent(now);
  maybePlayCareReminder(now);
  maybePlayAmbientSound(now);

  // Le combat est statique entre deux actions. Seules l'entree Shiny et la
  // capture demandent quelques images espacees, afin d'eviter les flashs noirs
  // provoques par des transferts plein ecran continus.
  // La respiration des sprites ne redessine que lorsqu'une image change, au plus
  // cinq fois par seconde.
  static uint32_t lastBattleBreath = 0;
  if(battleOpen) {
    if(!battleResolved && now-lastBattleBreath>=200UL && battleViewsMoved(now)) {
      lastBattleBreath=now; battleDirty=true;
    }
  }
#ifdef POKETAMA_LOCAL_PLAY
  else if(localPage!=3) releaseBattleViews();
#else
  else releaseBattleViews();
#endif
  static uint32_t lastBattleVisualFrame = 0;
  bool battleVisualAnim = battleOpen &&
    ((battleShinyFxUntil && now < battleShinyFxUntil) ||
     battleCatchAnimPhase == 1 || battleCatchAnimPhase == 2);
  // handleTouch() peut demarrer la capture apres la lecture de `now` faite en
  // tete de boucle. On relit donc l'heure ici : sinon la premiere soustraction
  // non signee deborde et la capture saute directement au resultat "Fuit".
  uint32_t battleAnimNow = millis();
  if (battleVisualAnim && battleAnimNow - lastBattleVisualFrame >= 240UL) {
    lastBattleVisualFrame = battleAnimNow;
    if (battleCatchAnimPhase == 1 || battleCatchAnimPhase == 2) {
      uint32_t elapsed = battleAnimNow - battleCatchAnimStart;
      battleCatchAnimPhase = elapsed < 650UL ? 1 : 2;
      // Laisse la Ball fermee assez longtemps pour que la capture soit lisible.
      if (elapsed >= 4000UL) {
        // Une seule sauvegarde, apres le lancer et la secousse de la Ball.
        battleCatchSuccess=pet.throwCaptureBall(battleBallUsed,battleDex,battleEnemyShiny,
                                                battleCatchChance,battleBallRoll,battleRespectCatch,true);
        battleCatchAnimPhase = battleCatchSuccess ? 3 : 4;
        battleCatchDone = true;
        galleryDirty = true;
        sfxPlay(battleCatchSuccess ? SFX_CATCH_OK : SFX_CATCH_FAIL);
      }
    }
    battleDirty = true;
  }

  static uint32_t lastBiomeSearchFrame = 0;
  if (biomeSelectOpen && biomeSearchUntil) {
    if (now >= biomeSearchUntil) {
      int16_t foundDex = biomeSearchDex;
      uint8_t foundLevel = biomeSearchLevel;
      battleEnvironmentBiome = biomeSelected;
      biomeBattlePending = true;
      biomeSearchUntil = 0;
      biomeSelectOpen = false;
      startBattleWith(foundDex, foundLevel, -1);
    } else if (now - lastBiomeSearchFrame >= 260UL) {
      lastBiomeSearchFrame = now;
      biomeDirty = true;
    }
  }

  // Die Expeditionskarte bleibt sonst als statischer Screen stehen. Ein
  // sekundenweises Dirty-Render ist nur aktiv, waehrend ihr Countdown sichtbar ist.
  static uint32_t lastExpeditionCardTick = 0;
  if (cardOpen && cardPage == 8 && now - lastExpeditionCardTick >= 1000UL) {
    lastExpeditionCardTick = now;
    cardDirty = true;
  }

  // pulsacion corta del PWR: pantalla on/off
  static uint32_t lastPwr = 0;
  if (now - lastPwr > 60) {
    lastPwr = now;
    if (pwrShortPressed()) {
      bool wasOff = screenOff;
      screenOff = !screenOff;
      screenAutoOff = false;
      if (!screenOff) {
        lastInteract = now;
        if (wasOff) {
          ignoreTouchUntil = now + 900;
          swallowGesture = true;
          wasPressed = false;
          // Le framebuffer precedent reste visible jusqu'au nouveau frame
          // complet. Le reveil PWR ne montre donc jamais un ecran noir.
          markUiDirty();
          render();
          lastRender = millis();
        }
      }
    }
  }

  updateBrightness(now);

  // vuelca el autoguardado periodico SOLO con la pantalla atenuada/apagada o
  // durmiendo: la escritura a NVS congela ~1s ambos cores (caché de flash off),
  // y aqui no hay animacion que se corte ni dedo esperando respuesta. Con 90s
  // de inactividad la pantalla ya atenua, asi que se vuelca enseguida; el uso
  // activo persiste igual por los guardados de cada accion (comer/jugar/...).
  if (pet.savePending() && (screenOff || dimStage >= 1 || pet.sleeping)) {
    pet.flushSave();
  }

  // anota la hora real cada 30 s (se persiste en cada save del juego)
  static uint32_t lastClock = 0;
  uint32_t clockPollMs = powerSave ? 60000UL : 30000UL;
  if (now - lastClock > clockPollMs) {
    lastClock = now;
    uint32_t e = rtcEpoch();
    if (e) pet.lastSeenEpoch = e;
  }

  static bool expeditionWasActive = false;
  bool expeditionActiveNow = pet.expeditionActive(pet.lastSeenEpoch);
  if (expeditionWasActive && !expeditionActiveNow && pet.expeditionEndEpoch) {
    sfxPlay(SFX_EXPEDITION_FOUND);
    if (cardOpen && cardPage == 8) cardDirty = true;
  }
  expeditionWasActive = expeditionActiveNow;

  // latido de salud cada 5 min (para el soak test; se descarta si no hay monitor)
  static uint32_t lastHealth = 0;
  uint32_t healthMs = powerSave ? 600000UL : 300000UL;
  if (now - lastHealth > healthMs) {
    lastHealth = now;
    Serial.printf("HEALTH up=%lus heap=%u min=%u rMax=%lums lMax=%lums screen=%s\n",
                  (unsigned long)(now / 1000), ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                  (unsigned long)perfRenderMaxMs, (unsigned long)perfLoopMaxMs, screenName());
    perfRenderMaxMs = 0;
    perfLoopMaxMs = 0;
  }

  // Juego/combate usan intervalos conservadores para que el redibujado no pise
  // el envio DMA del frame anterior; las pantallas estaticas se saltan si no
  // estan "dirty".
  if (now - lastRender >= renderIntervalMs()) {
    lastRender = now;
    uint32_t rt0 = millis();
    render();
    if (pet.captureSavePending) pet.flushCaptureSave();
    perfRenderLastMs = millis() - rt0;
    if (perfRenderLastMs > perfRenderMaxMs) perfRenderMaxMs = perfRenderLastMs;
    perfRenderCount++;
  }

  maybeLightSleep(millis());
  perfLoopLastMs = millis() - loopStart;
  if (perfLoopLastMs > perfLoopMaxMs) perfLoopMaxMs = perfLoopLastMs;
  lastLoopStart = loopStart;
}

// brillo segun sueno + inactividad (proteccion del AMOLED)
void updateBrightness(uint32_t now) {
  // los eventos visibles despiertan la pantalla solos
  if (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart()) {
    lastInteract = now;
  }
  // lastInteract peut etre plus recent que `now`, lu en debut de boucle.
  uint32_t idle = int32_t(now - lastInteract) > 0 ? now - lastInteract : 0;
  bool busy = battleOpen || gameOpen || sackOpen || biomeSelectOpen || pet.awaitingStarter();
#ifdef POKETAMA_LOCAL_PLAY
  busy = busy || LocalLink::open;
#endif
  if (!screenOff && !busy && idle >= SCREEN_AUTO_OFF_MS) screenOff = screenAutoOff = true;
  dimStage = (idle > 300000) ? 2 : (idle > 90000) ? 1 : 0;
  // Luminosite stable : l'etat USB du PMU peut osciller une fraction de
  // seconde pendant la charge. Le suivre ici provoquait des sauts visibles
  // pris pour des flashs noirs. Seuls sommeil/inactivite/PWR la modifient.
  uint8_t target = pet.sleeping ? 25 : 160;
  if (dimStage == 1) target = pet.sleeping ? 10 : 60;
  else if (dimStage == 2) target = 8;
  if (screenOff) target = 0;
  static uint8_t current = 255;
  if (target != current) {
    current = target;
    panel->setBrightness(target);
  }
}

// ---------- consola serie (provision de SD + depuracion) ----------

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
  lastInteract = millis();  // installation USB en cours : ecran allume
  if (sdSerialCommand(line)) return;

  if (line == "PERF") {
    Serial.printf("screen=%s render=%lums max=%lums count=%lu skip=%lu loop=%lums loopMax=%lums interval=%u dirty ui=%d card=%d clock=%d help=%d kb=%d menu=%d battle=%d gallery=%d\n",
                  screenName(),
                  (unsigned long)perfRenderLastMs, (unsigned long)perfRenderMaxMs,
                  (unsigned long)perfRenderCount, (unsigned long)perfRenderSkipCount,
                  (unsigned long)perfLoopLastMs, (unsigned long)perfLoopMaxMs,
                  renderIntervalMs(), uiDirty, cardDirty, clockDirty, helpDirty,
                  keyboardDirty, gameMenuDirty, battleDirty, galleryDirty);
    perfRenderMaxMs = 0;
    perfLoopMaxMs = 0;
    Serial.println("DONE");
  } else if (line == "HATCH") {
    pet.eggTap(); pet.eggTap(); pet.eggTap();
    Serial.println("DONE");
  } else if (line.startsWith("SPEC ")) {
    int n = line.substring(5).toInt();
    if (n >= 1 && n <= DEX_COUNT) {
      pet.prevSpeciesId = pet.speciesId;
      pet.speciesId = n;
      Serial.printf("especie #%d %s\n", n, DEX_TBL[n].name);
    }
    Serial.println("DONE");
  } else if (line.startsWith("LVL ")) {
    pet.ageMinutes = (uint32_t)line.substring(4).toInt() * MINUTES_PER_LEVEL;
    Serial.println("DONE");
  } else if (line.startsWith("TIME ")) {
    uint32_t e = (uint32_t)line.substring(5).toInt();
    rtcSetEpoch(e);
    pet.setClock(e);
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line.startsWith("RTCSET ")) {  // solo RTC (simular apagados en pruebas)
    rtcSetEpoch((uint32_t)line.substring(7).toInt());
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line == "TIME") {
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line == "GAL") {
    galleryOpen = !galleryOpen;
    galleryDetail = 0;
    galleryDirty = true;
    if (!galleryOpen) galleryPmd.unload();
    Serial.println("DONE");
  } else if (line == "EGGS") {
    // simula 20 tiradas de huevo (no cambia el estado del juego)
    for (int i = 0; i < 20; i++) {
      int16_t d = pet.pickEggSpecies();
      Serial.printf("%d:%s(r%u) ", d, DEX_TBL[d].name, DEX_TBL[d].rarity);
    }
    Serial.println();
    Serial.println("DONE");
  } else if (line == "SHINY") {  // alterna shiny del actual (pruebas)
    pet.shiny = !pet.shiny;
    Serial.printf("shiny=%d\n", pet.shiny);
    Serial.println("DONE");
  } else if (line.startsWith("NICK ")) {
    pet.rename(line.substring(5).c_str());
    Serial.printf("nick=%s\n", pet.nick);
    Serial.println("DONE");
  } else if (line == "CAREDAY") {  // simula un dia nuevo cuidado (pruebas)
    pet.setClock(pet.lastSeenEpoch + 86400);
    pet.caress();
    Serial.printf("streak=%u bond=%u medals=0x%X\n", pet.streak, pet.bond, pet.medals);
    Serial.println("DONE");
  } else if (line == "BEEP") {
    sfxPlay(SFX_HATCH);  // prueba de audio
    Serial.println("DONE");
  } else if (line == "WIPE") {
    pet.factoryReset();     // borra NVS y reinicia -> partida nueva (eleccion de inicial)
    Serial.println("DONE");
    delay(100);
    ESP.restart();
  } else if (line == "REG") {
    Serial.printf("pokedex %u/386:", pet.registeredCount());
    for (int i = 1; i <= DEX_COUNT; i++)
      if (pet.isRegistered(i)) Serial.printf(" %d", i);
    Serial.println();
    Serial.println("DONE");
  } else if (line == "SAVEINFO") {
    Serial.printf("fw=%s save=%s createdBoot=%d spec=%d level=%u egg=%d starter=%d age=%lu\n",
                  FW_VERSION, pet.saveLoadedFromNvs ? "loaded" : "created",
                  pet.saveCreatedThisBoot, pet.speciesId, pet.level(), pet.isEgg(),
                  pet.awaitingStarter(), (unsigned long)pet.ageMinutes);
    Serial.printf("battle wins=%u losses=%u streak=%u best=%u nick=%s\n",
                  pet.battleWins, pet.battleLosses, pet.battleStreak,
                  pet.bestBattleStreak, pet.nick);
    Serial.printf("records ball=%u catch=%u memo=%u sack=%u\n",
                  pet.gameHi, pet.catchHi, pet.memoHi, pet.strHi);
    Serial.println("DONE");
  } else if (line == "HEALTH") {
    Serial.printf("up=%lus heap=%u min=%u sd=%d mon=%d\n",
                  (unsigned long)(millis() / 1000), ESP.getFreeHeap(),
                  ESP.getMinFreeHeap(), sdReady, pmd.loaded || mon.loaded);
    Serial.println("DONE");
  } else if (line == "STATS") {
    Serial.printf("spec=%d nv=%u com=%u fel=%u ene=%u lim=%u desc=%u sd=%d mon=%d bat=%d usb=%d rtc=%u\n",
                  pet.speciesId, pet.level(), pet.fullness, pet.joy, pet.energy,
                  pet.hygiene, pet.careMistakes, sdReady, mon.loaded,
                  batPercent(), usbPresent(), rtcEpoch());
    Serial.printf("peso=%u fue=%u def=%u vel=%u genes=%u/%u/%u tr=%u/%u/%u baya=%d\n",
                  pet.weight, pet.atkStat(), pet.defStat(), pet.speStat(),
                  pet.geneAtk, pet.geneDef, pet.geneSpe,
                  pet.trAtk, pet.trDef, pet.trSpe, pet.berryKnown);
    Serial.printf("shiny=%d streak=%u/%u bond=%u medals=0x%X(%u) nick=%s\n",
                  pet.shiny, pet.streak, pet.bestStreak, pet.bond, pet.medals,
                  pet.totalMedals, pet.nick);
    Serial.println("DONE");
  }
}

// ---------- entrada tactil ----------

bool inPetZone(int16_t x, int16_t y) {
  return x > 110 && x < 356 && y > 95 && y < 310;
}

// el toque se resuelve al LEVANTAR el dedo para distinguir tap de deslizar
void handleTouch() {
  static uint32_t lastPoll = 0;
  uint32_t now = millis();
  if (now < ignoreTouchUntil) {
    gTouchIrq = false;
    wasPressed = false;
    return;
  }
  if (now - lastPoll < (powerSave && screenOff ? 80UL : 20UL)) return;  // 50 Hz activo; menos si pantalla apagada
  lastPoll = millis();
  // solo tocamos el bus si el chip aviso por INT o si el dedo sigue abajo (hay
  // que detectar el levantamiento). Leer el CST9217 dormido se colgaba ~1s y
  // congelaba el loop entero; SensorLib no respeta el timeout de Wire.
  if (!gTouchIrq && !wasPressed) return;
  gTouchIrq = false;
  int16_t x, y;
  bool pressed = touch.getPoint(&x, &y, 1) > 0;

  // Pantalla apagada por PWR: no despertar por cualquier roce accidental.
  // PWR corto sigue despertando al instante; touch requiere mantener pulsado.
  if (screenOff) {
    if (pressed && !wasPressed) {
      tX0 = tXl = x;
      tY0 = tYl = y;
      tStart = now;
      holdFired = false;
      wasPressed = true;
    } else if (pressed) {
      tXl = x;
      tYl = y;
      if (!holdFired && (screenAutoOff || now - tStart >= 700UL) &&
          abs(tXl - tX0) < 42 && abs(tYl - tY0) < 42) {
        screenOff = false;
        screenAutoOff = false;
        dimStage = 0;
        lastInteract = now;
        holdFired = true;
        swallowGesture = true;
        markUiDirty();
        lockTouchBrief(320);
        sfxPlay(SFX_TAP);
      }
    } else {
      wasPressed = false;
      holdFired = false;
    }
    return;
  }

  // saco de entrenamiento: cada toque cuenta al instante (aporrear rapido)
  if (sackOpen) {
    if (pressed && !wasPressed) {
      lastInteract = millis();
      if (y < 72) sackOpen = false;  // tocar arriba = abandonar
      else sackTap();
    }
    wasPressed = pressed;
    return;
  }

  if (pressed && !wasPressed) {  // empieza el gesto
    tX0 = tXl = x;
    tY0 = tYl = y;
    tStart = millis();
    holdFired = false;
    swallowGesture = (dimStage > 0) || screenOff;  // si estaba a oscuras, solo despierta
    screenOff = false;
    lastInteract = millis();
    volumeDrag = !swallowGesture && clockOpen && settingsPage == 2 && y >= 174 && y <= 250 && x >= 58 && x <= 408;
    if (volumeDrag) {
      audioPreviewVolume((uint8_t)constrain((int32_t)(x - 76) * 100 / 314, 0, 100));
      clockDirty = true;
      swallowGesture = true;
    }
    if (!swallowGesture && gameOpen && gameMode == 0) {
      gameTap(x, y);         // ball: cuenta al tocar, no al soltar
      swallowGesture = true; // evita doble tap al levantar el dedo
    } else if (!swallowGesture && gameOpen && gameMode == 1) {
      catchTap(x, y);        // juego de reflejos: cuenta al tocar, no al soltar
      swallowGesture = true; // evita doble tap al levantar el dedo
    }
  } else if (pressed) {  // sigue apoyado
    tXl = x;
    tYl = y;
    if (volumeDrag) {
      audioPreviewVolume((uint8_t)constrain((int32_t)(x - 76) * 100 / 314, 0, 100));
      clockDirty = true;
    }
  } else if (wasPressed) {  // levanta el dedo: resolver gesto
    lastInteract = millis();
    int dx = tXl - tX0, dy = tYl - tY0;
    uint32_t dt = millis() - tStart;
    if (volumeDrag) {
      audioSetVolume(audioVolume());
      volumeDrag = false;
      clockDirty = true;
      if (audioEnabled()) sfxPlay(SFX_LEVEL);
    } else if (!holdFired && !swallowGesture) {
      if (abs(dx) > 80 && abs(dy) < 70 && dt < 800) onSwipe(dx > 0 ? 1 : -1);
      else if (abs(dy) > 80 && abs(dx) < 70 && dt < 800) onSwipeV(dy > 0 ? 1 : -1);
      else if (dt < 1500 && abs(dx) < 40 && abs(dy) < 40) onTap(tX0, tY0);
    }
  }
  wasPressed = pressed;
}

// deslizar vertical: abre/cierra la ficha del bicho
void openClock();  // prototipo
uint16_t boxPageCount();
uint8_t currentDayPhase();
StrId dayPhaseTextId(uint8_t phase);
void startCleanGame();
void startTypeGame();
void cleanTap(int16_t x, int16_t y);
void typeTap(int16_t x, int16_t y);
void expeditionCardTap(int16_t x, int16_t y);

void onSwipeV(int dir) {
#ifdef POKETAMA_LOCAL_PLAY
  if(localPage) return;
#endif
  if (helpOpen) { helpOpen = false; clockOpen = true; clockDirty = true; lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  if (pet.awaitingStarter()) return;  // bloqueado durante la eleccion de inicial
  if (wildPromptUntil && millis() < wildPromptUntil) return;
  if (wildPromptUntil) wildPromptUntil = 0;
  if (gameMenuOpen) return;
  if (biomeSelectOpen || gameOpen || galleryOpen || kbOpen || sackOpen || battleOpen || pet.ceremony) return;
  if (clockOpen) { clockOpen = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  if (cardOpen) {
    if (dir < 0) { cardOpen = false; expeditionTrainChoiceOpen = false; kantoArenaDetail = -1; arenaRequirementInfo = -1; galleryPmd.unload(); markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }  // arriba cierra la ficha
    return;
  }
  if (dir > 0) {                    // deslizar abajo: ajustar hora
    if (!feedMenuUntil) openClock();
  } else if (!pet.isEgg() && !feedMenuUntil) {
    cardOpen = true;                // deslizar arriba: ficha
    cardPage = 0;
    cardDirty = true;
    lockTouchBrief();
    sfxPlay(SFX_MENU);
  }
}

// deslizar: dir +1 = hacia la derecha
void onSwipe(int dir) {
#ifdef POKETAMA_LOCAL_PLAY
  if(localPage) return;
#endif
  if (helpOpen) {
    if (dir < 0 && helpPage + 1 < HELP_VISIBLE_COUNT) { helpPage++; helpDirty = true; }
    else if (dir > 0 && helpPage > 0) { helpPage--; helpDirty = true; }
    sfxPlay(SFX_MENU);
    return;
  }
  if (pet.awaitingStarter()) return;  // bloqueado durante la eleccion de inicial
  if (wildPromptUntil && millis() < wildPromptUntil) return;
  if (wildPromptUntil) wildPromptUntil = 0;
  if (gameMenuOpen) return;
  if (biomeSelectOpen || gameOpen || kbOpen || clockOpen || battleOpen) return;
  if (cardOpen) {  // dentro de la ficha: cambiar paginas
    int p = (int)cardPage + (dir > 0 ? -1 : 1);  // izquierda avanza
    uint8_t old = cardPage;
    cardPage = p < 0 ? CARD_COUNT - 1 : (p >= CARD_COUNT ? 0 : p);
    if (cardPage != old) { expeditionTrainChoiceOpen = false; kantoArenaDetail = -1; arenaRequirementInfo = -1; galleryPmd.unload(); cardDirty = true; sfxPlay(SFX_MENU); }
    return;
  }
  if (!galleryOpen) {
#ifndef POKETAMA_LOCAL_PLAY
    if (!pet.ceremony) {
      galleryOpen=true; shinyDexMode=dir>0; galleryPage=0; galleryDetail=0;
      galleryDirty=true; lockTouchBrief(); sfxPlay(SFX_MENU);
    }
#endif
    return;
  }
  if (galleryDetail) {  // en detalle: volver a la rejilla
    galleryDetail = 0;
    galleryPmd.unload();
    galleryDirty = true;
    lockTouchBrief();
    return;
  }
  int np = galleryPage - dir;  // deslizar a la izquierda avanza pagina
  int maxPage = galleryPageCount() - 1;
  if (np < 0) {                // retroceder desde la primera = salir
    galleryOpen = false;
    galleryPmd.unload();
    markUiDirty();
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }
  if (np > maxPage) np = maxPage;
  if (np != galleryPage) {
    galleryPage = np;
    galleryDirty = true;
    sfxPlay(SFX_MENU);
  }
}

struct GameMenuTile {
  int16_t x, y, w, h;
  uint8_t game;
};

static const GameMenuTile GAME_MENU_TILES[6] = {
  { 88, 150, 138, 54, 0 },
  { 240, 150, 138, 54, 1 },
  { 88, 214, 138, 54, 2 },
  { 240, 214, 138, 54, 3 },
  { 88, 278, 138, 54, 4 },
  { 240, 278, 138, 54, 5 },
};

int8_t gameMenuHit(int16_t x, int16_t y) {
  for (uint8_t i = 0; i < 6; i++) {
    const GameMenuTile &t = GAME_MENU_TILES[i];
    if (x >= t.x && x <= t.x + t.w && y >= t.y && y <= t.y + t.h) return i;
  }
  return -1;
}

void startGameMenuChoice(uint8_t idx) {
  switch (GAME_MENU_TILES[idx].game) {
    case 0: startGame(); break;
    case 1: startCatchGame(); break;
    case 2: startMemoGame(); break;
    case 3: startCleanGame(); break;
    case 4: startTypeGame(); break;
    case 5: startRunnerGame(); break;
  }
}

void onTap(int16_t x, int16_t y) {
#ifdef POKETAMA_LOCAL_PLAY
  if(localPage) {
    bool back=localPage==4 ? (x>=99 && x<222 && y>=305 && y<345)
             : localPage==3 && LocalLink::joined ? (x>=240 && x<398 && y>=383 && y<431)
             : localPage>=2 ? (x>=173 && x<293 && y>=398 && y<434)
                           : (x>=160 && x<306 && y>=304 && y<348);
    if(back) {
      if(LocalLink::open && !exchangeSaveFailed && !LocalLink::canLeave(millis())) {
        markUiDirty(); lockTouchBrief(); return;  // quelques instants, le temps de conclure
      }
      if(LocalLink::open) LocalLink::stop();
      localOpponent.unload();
      localOffer.unload();
      localPage=localPage==1?0:1;
    } else if(localPage==2 && y>=335 && y<385) {
      if(exchangeStage==0 && x>=135 && x<=331) {
        exchangeStage=1; exchangeDex=0; exchangeIndex=-1; exchangeShinyTab=false; stepExchangeDex(1);
      } else if(exchangeStage==1) {
        if(x>=92 && x<142) stepExchangeDex(-1);
        else if(x>=324 && x<374) stepExchangeDex(1);
        else if(x>=151 && x<=315 && exchangeDex) {
          StoredPetProfile profile{};
          uint64_t id=exchangeOfferId;
          if((id && id==pet.activeCaptureId) || (!id && exchangeDex==pet.speciesId)) {
            exchangeSaveFailed=true; markUiDirty(); lockTouchBrief(); return;
          }
          if(!pet.exportCapture(exchangeDex,id,exchangeShiny,profile)) {
            exchangeSaveFailed=true; markUiDirty(); lockTouchBrief(); return;
          }
          exchangeSaveFailed=false;
          exchangeRetired=false;
          exchangeStage=2;
          uint32_t lv=1+profile.ageMinutes/MINUTES_PER_LEVEL;
          LocalLink::setupDuel(exchangeDex,uint8_t(lv>MAX_LEVEL?MAX_LEVEL:lv),exchangeShiny,true);
          LocalLink::own.captureId=id;
          LocalLink::own.profile=profile;
        }
      } else if(exchangeStage==2 && x>=135 && x<=331 && LocalLink::own.target && !LocalLink::lost) {
        LocalLink::own.consent=1;
      }
    } else if(localPage==3) {
      if(LocalLink::joined) {
        if(y>=330 && y<378 && x>=68 && x<226) LocalLink::attack(millis());
        if(y>=330 && y<378 && x>=240 && x<398) LocalLink::attack(millis(),LocalLink::Dodge);
        if(y>=383 && y<431 && x>=68 && x<226) LocalLink::attack(millis(),LocalLink::Heal);
      } else if(x>=135 && x<=331 && y>=343 && y<389 && LocalLink::own.target && !LocalLink::lost)
        LocalLink::own.consent=1;
    } else if(localPage==4) {
      bool second=LocalLink::seen && LocalLink::haveBlePeer &&
                  strcmp(LocalLink::seenName,LocalLink::blePeerName)!=0;
      const char *first=LocalLink::seen?LocalLink::seenName:
                        LocalLink::haveBlePeer?LocalLink::blePeerName:"";
      if(x>=89 && x<378 && y>=181 && y<227) {
        snprintf(lobbySelection,sizeof(lobbySelection),"%s",first);
      } else if(x>=89 && x<378 && y>=236 && y<279 && second) {
        snprintf(lobbySelection,sizeof(lobbySelection),"%s",LocalLink::blePeerName);
      }
      bool firstSelected=*first && strcmp(lobbySelection,first)==0;
      bool secondSelected=second && strcmp(lobbySelection,LocalLink::blePeerName)==0;
      if(x>=244 && x<368 && y>=305 && y<345 && (firstSelected||secondSelected) &&
         LocalLink::selectSeenPeer(secondSelected)) {
        localPage=localDestination;
        if(localPage==2) { exchangeStage=0; exchangeDex=0; exchangeSaveFailed=false; }
        else LocalLink::setupDuel(pet.speciesId,pet.level(),pet.shiny);
      }
    } else if(localPage==1 && x>=122 && x<344) {
      if(y>=186 && y<304) {
        localDestination=y<244?2:3;
        lobbySelection[0]=0;
        localPage=4;
        LocalLink::start();
      }
    }
    markUiDirty(); lockTouchBrief(); return;
  }
#endif
  // Serial.printf("TOUCH %d %d\n", x, y);  // diagnostico (silenciado: satura el log)
  if (pet.awaitingStarter()) {
    if (!starterLanguageChosen) {
      static const int16_t LANG_X[2] = { 50, 242 };
      static const int16_t LANG_Y[3] = { 148, 224, 300 };
      for (uint8_t row = 0; row < 3; row++) {
        for (uint8_t col = 0; col < 2; col++) {
          if (x >= LANG_X[col] && x <= LANG_X[col] + 174 &&
              y >= LANG_Y[row] && y <= LANG_Y[row] + 58) {
            setLang((Lang)(row * 2 + col));
            starterLanguageChosen = true;
            starterGeneration = 0;
            starterDirty = true;
            markUiDirty();
            lockTouchBrief();
            sfxPlay(SFX_TAP);
            return;
          }
        }
      }
      return;
    }
    if (starterPreviewDex > 0) {
      // Page plein ecran : confirmer a droite, revenir a gauche.
      if (x >= 242 && x <= 382 && y >= 358 && y <= 408) {
        pet.chooseStarter(starterPreviewDex);
        starterPreviewDex = 0;
      } else if (x >= 84 && x <= 224 && y >= 358 && y <= 408) {
        starterPreviewDex = 0;
      }
      starterDirty = true;
      markUiDirty();
      lockTouchBrief();
      sfxPlay(SFX_TAP);
      return;
    }
    if (starterGeneration == 0) {
      // Retour langue centre en bas.
      if (x >= 96 && x <= 370 && y >= 368 && y <= 414) {
        starterLanguageChosen = false;
        starterDirty = true;
        markUiDirty();
        lockTouchBrief();
        sfxPlay(SFX_TAP);
        return;
      }
      for (uint8_t i = 0; i < 3; i++) {
        int gy = STARTER_GEN_Y + i * 82;
        if (x >= 82 && x <= 384 && y >= gy && y <= gy + STARTER_GEN_H) {
          starterGeneration = i + 1;
          starterDirty = true;
          markUiDirty();
          lockTouchBrief();
          sfxPlay(SFX_TAP);
          break;
        }
      }
    } else {
      // Retour generations centre en bas.
      if (x >= 96 && x <= 370 && y >= 368 && y <= 414) {
        starterGeneration = 0;
      } else {
        static const int BALL_X[3] = { 104, 233, 362 };
        for (uint8_t i = 0; i < 3; i++) {
          int dx = x - BALL_X[i], dy = y - STARTER_BALL_Y;
          if (dx * dx + dy * dy <= (STARTER_BALL_R + 12) * (STARTER_BALL_R + 12)) {
            starterPreviewDex = STARTER_DEX[starterGeneration - 1][i];
            speciesChirpPlay(starterPreviewDex);
            break;
          }
        }
      }
      starterDirty = true;
      markUiDirty();
      lockTouchBrief();
      sfxPlay(SFX_TAP);
    }
    return;
  }
  if (biomeSelectOpen) {
    biomeTap(x, y);
    return;
  }
  if (galleryOpen) {
    galleryTap(x, y);
    return;
  }
  if (kbOpen) {
    keyboardTap(x, y);
    return;
  }
  if (helpOpen) {
    helpTap(x, y);
    return;
  }
  if (clockOpen) {
    clockTap(x, y);
    return;
  }
  if (pet.ceremony) return;  // durante la despedida no hay botones
  if (cardOpen) {
#ifdef POKETAMA_LOCAL_PLAY
    if(cardPage==1 && LocalLink::open) {
      if(x>=145 && x<=321 && y>=305 && y<=351) {
        LocalLink::stop(); cardDirty=true; lockTouchBrief();
      }
      return;
    }
#endif
    // Fleches tactiles en complement du glissement horizontal.
    int cardNavY = 354;
    if (y >= cardNavY && y <= cardNavY + 58 && x >= 76 && x <= 132) {
      cardPage = cardPage > 0 ? cardPage - 1 : CARD_COUNT - 1;
      expeditionTrainChoiceOpen = false;
      kantoArenaDetail = -1;
      arenaRequirementInfo = -1;
      galleryPmd.unload();
      cardDirty = true;
      sfxPlay(SFX_MENU);
      lockTouchBrief();
      return;
    }
    if (y >= cardNavY && y <= cardNavY + 58 && x >= 334 && x <= 390) {
      cardPage = (uint8_t)((cardPage + 1) % CARD_COUNT);
      expeditionTrainChoiceOpen = false;
      kantoArenaDetail = -1;
      arenaRequirementInfo = -1;
      galleryPmd.unload();
      cardDirty = true;
      sfxPlay(SFX_MENU);
      lockTouchBrief();
      return;
    }
    if (x >= 136 && x <= 330 && y >= cardNavY && y <= cardNavY + 58) {
      if (cardPage == 3 && (kantoArenaDetail >= 0 || arenaRequirementInfo >= 0)) {
        kantoArenaDetail = -1;
        arenaRequirementInfo = -1;
        galleryPmd.unload();
        cardDirty = true;
      } else {
        cardOpen=false;
        markUiDirty();
      }
      lockTouchBrief();
      sfxPlay(SFX_TAP);
      return;
    }
    if (cardPage == 0 && y < 84) openKeyboard();  // tocar el nombre = renombrar
    else if (cardPage == 1) {
      if(boxSelectionDex>0) {
        if(boxSelectionId && !(x>=82 && x<=384 && y>=302 && y<=346)) {
          lockTouchBrief(); return;
        }
        if(y>=254 && y<=296 && x>=82 && x<=226) {
          if(pet.toggleBoxFavorite(0,boxSelectionDex)) {
            cardDirty=true;
            sfxPlay(SFX_MENU);
          } else sfxPlay(SFX_DENY);
        } else if(y>=254 && y<=296 && x>=240 && x<=384) {
          if(pet.toggleBoxFavorite(1,boxSelectionDex)) {
            cardDirty=true;
            sfxPlay(SFX_MENU);
          } else sfxPlay(SFX_DENY);
        } else if(x>=82 && x<=226 && y>=302 && y<=346) {
          boxSelectionDex=0;
          galleryPmd.unload();
          cardDirty=true;
          sfxPlay(SFX_TAP);
        } else if(x>=240 && x<=384 && y>=302 && y<=346) {
          int16_t dex=boxSelectionDex;
          if(boxSelectionId?pet.switchToCapture(boxSelectionId,dex,boxSelectionShiny):
             pet.switchToCaught(dex)) {
            sdDirty=true;
            boxSelectionDex=0;
            galleryPmd.unload();
            cardDirty=true;
            sfxPlay(dex==pet.speciesId?SFX_TAP:SFX_CATCH_OK);
          } else sfxPlay(SFX_DENY);
        }
        lockTouchBrief();
      } else if (x >= 290 && x <= 384 && y >= 258 && y <= 298) {
        boxFavoriteView = boxFavoriteView == 3 ? 0 : 3;
        boxPage = 0;
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      } else if (y >= 258 && y <= 298 && x >= 82 && x <= 176) {
        boxFavoriteView = boxFavoriteView == 1 ? 0 : 1;
        boxPage = 0;
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      } else if (y >= 258 && y <= 298 && x >= 186 && x <= 280) {
        boxFavoriteView = boxFavoriteView == 2 ? 0 : 2;
        boxPage = 0;
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      } else if (x >= 76 && x <= 170 && y >= 300 && y <= 350) {
        if (boxFavoriteView == 1 || boxFavoriteView == 2) { boxFavoriteView = 0; boxPage = 0; cardDirty = true; }
        if (boxPage > 0) { boxPage--; cardDirty = true; }
        sfxPlay(SFX_TAP);
      } else if (x >= 296 && x <= 390 && y >= 300 && y <= 350) {
        if (boxFavoriteView == 1 || boxFavoriteView == 2) { boxFavoriteView = 0; boxPage = 0; cardDirty = true; }
        uint16_t pages = boxPageCount();
        if (boxPage + 1 < pages) { boxPage++; cardDirty = true; }
        sfxPlay(SFX_TAP);
      } else {
        int col = (x - 81) / 78;
        int row = (y - 109) / 74;
        if (col >= 0 && col < 4 && row >= 0 && row < 2 &&
            x >= 81 + col * 78 && x <= 151 + col * 78 &&
            y >= 109 + row * 74 && y <= 179 + row * 74) {
          BoxEntry entry=boxDisplayedEntryAt((uint16_t)boxPage * 8 + row * 4 + col);
          int16_t dex=entry.dex;
          if (dex > 0) {
            boxSelectionDex=dex;
            boxSelectionId=entry.id;
            boxSelectionShiny=entry.shiny;
            galleryPmd.unload();
            galleryPmd.load(dex,entry.shiny);
            cardDirty=true;
            sfxPlay(SFX_MENU);
            lockTouchBrief();
          }
        } else if (y >= 400) {
          cardOpen = false;
          markUiDirty();
          lockTouchBrief();
        }
      }
    } else if (cardPage == 2 && y >= 264 && y <= 310 && x >= 82 && x <= 384) {
      cardOpen = false;
      markUiDirty();
      lockTouchBrief();
      startBattle();
    } else if (cardPage == 2 && y >= 312 && y <= 358 && x >= 82 && x <= 384) {
      cardOpen = false;            // boton ENTRENAR FUERZA
      markUiDirty();
      lockTouchBrief();
      startSack();
    } else if (cardPage == 8) {
      expeditionCardTap(x, y);
    } else if (cardPage == 3) {
      if (arenaRequirementInfo >= 0) {
        if (x >= 136 && x <= 330 && y >= 302 && y <= 348) {
          arenaRequirementInfo = -1;
          cardDirty = true;
          sfxPlay(SFX_TAP);
          lockTouchBrief();
        }
      } else if (kantoArenaDetail >= 0) {
        if (x >= ARENA_FIGHT_X && x < ARENA_FIGHT_X+ARENA_FIGHT_W &&
            y >= ARENA_FIGHT_Y && y < ARENA_FIGHT_Y+ARENA_FIGHT_H) {
          uint8_t arena = (uint8_t)kantoArenaDetail;
          cardOpen = false;
          kantoArenaDetail = -1;
          galleryPmd.unload();
          markUiDirty();
          lockTouchBrief();
          startArenaBattle(arenaRegion, arena);
        }
      } else if (y >= 302 && y <= 346) {
        uint8_t requested = x < CX ? 0 : 1;
        // La ligue Johto reste consultable avant sa disponibilité : Albert
        // explique alors qu'il faut d'abord terminer les huit arènes Kanto.
        arenaRegion = requested;
        arenaRequirementInfo = -1;
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      } else if (y >= 94 && y <= 296) {
        int col = x >= 242 ? 1 : (x >= 54 && x <= 224 ? 0 : -1);
        int row = (y - 94) / 52;
        int arena = row * 2 + col;
        uint8_t unlocked = 0;
        for (uint8_t i = 0; i < 8; i++)
          if (arenaRegion ? pet.hasJohtoBadge(i) : pet.hasKantoBadge(i)) unlocked++;
        bool earned = arena >= 0 && arena < 8 &&
          (arenaRegion ? pet.hasJohtoBadge((uint8_t)arena) : pet.hasKantoBadge((uint8_t)arena));
        bool nextArena = arena == unlocked;
        bool requirementsMet = arena >= 0 && arena < 8 &&
          (!arenaRegion || kantoBadgeCount() == 8) &&
          pet.level() >= (arenaRegion ? JOHTO_REQUIRED_LEVEL[arena] : KANTO_REQUIRED_LEVEL[arena]) &&
          (arenaRegion ? johtoCaughtCount() : kantoCaughtCount()) >=
            (arenaRegion ? JOHTO_REQUIRED_CAUGHT[arena] : KANTO_REQUIRED_CAUGHT[arena]);
        if (col >= 0 && row >= 0 && row < 4 && (earned || (nextArena && requirementsMet) || testArenasAvailable())) {
          kantoArenaDetail = arena;
          arenaRequirementInfo = -1;
          galleryPmd.unload();
          galleryPmd.load(arenaRegion ? JOHTO_LEADER_DEX[arena] : KANTO_LEADER_DEX[arena], false);
          cardDirty = true;
          sfxPlay(SFX_MENU);
        } else if (col >= 0 && row >= 0 && row < 4 && arena >= 0 && arena < 8) {
          arenaRequirementInfo = arena;
          kantoArenaDetail = -1;
          cardDirty = true;
          sfxPlay(SFX_MENU);
        } else sfxPlay(SFX_DENY);
        lockTouchBrief();
      }
    } else if (y >= 400) {
      cardOpen = false;
      markUiDirty();
      lockTouchBrief();
      sfxPlay(SFX_TAP);
    }
    return;
  }
  if (gameOpen) {
    gameTap(x, y);
    return;
  }
  if (battleOpen) {
    battleTap(x, y);
    return;
  }
#ifdef POKETAMA_LOCAL_PLAY
  if(!pet.isEgg() && !gameMenuOpen && !wildPromptUntil && !feedMenuUntil && !choiceKind &&
     !gameOpen && !sackOpen && !biomeSelectOpen && !pet.ceremony) {
    if (homeTabHit(x,y,382,89)) {
      localPage=1; markUiDirty(); lockTouchBrief(); return;
    }
    if (homeTabHit(x,y,414,224) || homeTabHit(x,y,0,224)) {
      galleryOpen=true; shinyDexMode=x<233; galleryPage=0; galleryDetail=0;
      galleryDirty=true; lockTouchBrief(); sfxPlay(SFX_MENU); return;
    }
  }
#endif
  if (petEventUntil && millis() < petEventUntil && inPetEventHit(x, y)) {
    acceptPetEvent();
    return;
  }
  if (gameMenuOpen) {
    int8_t hit = gameMenuHit(x, y);
    if (hit >= 0) { lockTouchBrief(140); startGameMenuChoice((uint8_t)hit); }
    else { gameMenuOpen = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }
    return;
  }
  if (wildPromptUntil) {
    if (millis() < wildPromptUntil) {
      bool fight = (x >= 93 && x <= 373 && y >= 226 && y <= 270);
      bool later = (x >= 93 && x <= 373 && y >= 278 && y <= 322);
      if (fight) {
        startBattleWith(wildPromptDex, wildPromptLevel, -1);
      } else if (later) {
        wildPromptUntil = 0;
        scheduleNextWild(millis());
        sfxPlay(SFX_TAP);
      }
    } else {
      wildPromptUntil = 0;
    }
    return;
  }
  if (choiceKind == 2) {     // Evoli : toucher une forme, puis confirmer
    if (y >= 148 && y < 226 && x >= 53 && x < 413) {
      eeveePick = (uint8_t)((x - 53) / 72);
      choiceUntil = millis() + 30000;
      sfxPlay(SFX_TAP);
    } else if (y >= 288 && y < 340 && x >= 63 && x < 403) {
      if (x < 233) { pet.evolve(EEVEE_FORMS[eeveePick]); evoPmd.load(DEX_EEVEE, pet.shiny); }
      else pet.declineEvolve();
      choiceKind = 0;
      lockTouchBrief();
    }
    return;
  }
  if (choiceKind) {          // dialogo de decision: boton accion (arriba) / mantener (abajo)
    bool b1 = (x >= 93 && x <= 373 && y >= 206 && y <= 258);  // accion
    bool b2 = (x >= 93 && x <= 373 && y >= 268 && y <= 320);  // mantener / quedaros
    if (choiceKind == 1) {                 // evolucion
      if (b1) { int16_t old = pet.speciesId; pet.evolve(); evoPmd.load(old, pet.shiny); }
      else if (b2) pet.declineEvolve();
    }
    choiceKind = 0;
    return;
  }
  if (feedMenuUntil) {       // selector de comida
    if (millis() < feedMenuUntil && y >= 288 && y <= 352 && x >= 101 && x <= 365) {
      int item = (x - 101) / 66;
      if (item == 3) pet.feedCandy();
      else pet.feedBerry(item);
      sfxPlay(SFX_EAT);
    }
    feedMenuUntil = 0;
    return;
  }
  // Raccourci permanent : toucher la cabane du décor ouvre les arènes.
  if (showHomeGym && x >= 155 && x <= 311 && y >= 122 && y <= 270) {
    cardOpen = true;
    cardPage = 3;
    kantoArenaDetail = -1;
    galleryPmd.unload();
    cardDirty = true;
    lockTouchBrief();
    sfxPlay(SFX_MENU);
    return;
  }
  if (pet.isEgg()) {
    pet.eggTap();
    sfxPlay(SFX_TAP);
    return;
  }
  // boton de evolucion: abre el dialogo evolucionar/mantener
  if (pet.wantEvolveButton() && x >= EVO_BTN_X && x <= EVO_BTN_X + EVO_BTN_W &&
      y >= EVO_BTN_Y && y <= EVO_BTN_Y + EVO_BTN_H) {
    choiceKind = 1; choiceUntil = millis() + 12000;
    if (pet.speciesId == DEX_EEVEE) {
      choiceKind = 2; choiceUntil = millis() + 30000;
      eeveePick = 0;
      // Preselectionne la premiere forme qui manque encore a la Boite.
      while (eeveePick < 4 && pet.isCaught(EEVEE_FORMS[eeveePick])) eeveePick++;
      if (pet.isCaught(EEVEE_FORMS[eeveePick])) eeveePick = 0;
      lockTouchBrief();
    }
    return;
  }
  for (int i = 0; i < 5; i++) {
    int dx = x - buttons[i].cx, dy = y - buttons[i].cy;
    int hit = buttons[i].hitRadius;
    if (dx * dx + dy * dy <= hit * hit) {
      Serial.printf("BTN %d\n", i);
      sfxPlay(SFX_TAP);
      if (i == 0) {
        if (!pet.sleeping) {
          feedMenuUntil = millis() + 6000;
          sfxPlay(SFX_MENU);
        }
      } else if (i == 1) {
        if (!pet.sleeping) {
          gameMenuOpen = true;
          gameMenuDirty = true;
          lockTouchBrief();
          sfxPlay(SFX_MENU);
        }
      } else if (i == 2) {
        pet.toggleLight();
        if (pet.sleeping) sfxPlay(SFX_NEED_SLEEP);
      } else if (i == 3) {
        startBath();
      } else {
        if (!pet.sleeping) startBattle();
        else sfxPlay(SFX_DENY);
      }
      return;
    }
  }
  // tocar al bicho = caricia
  if (inPetZone(x, y)) {
    Serial.println("PET");
    uint8_t r = pet.interactPet(currentDayPhase() == 2);
    StrId msg = S_WAIT;
    if (r & PET_INTERACT_BOND) msg = S_BOND_GAIN;
    else if (r & PET_INTERACT_JOY) msg = S_HAPPY_FB;
    snprintf(petEventMsg, sizeof(petEventMsg), "%s", T(msg));
    petEventFeedbackUntil = millis() + 1600;
    if (r != PET_INTERACT_NONE && audioMode() != SOUND_OFF) {
      speciesChirpPlay(pet.speciesId);  // vrai cri /cries/xxx.wav si installe
      if (r & PET_INTERACT_BOND) sfxPlay(SFX_HEART);
    } else if (!pet.sleeping) {
      sfxPlay(SFX_TAP);
    }
  }
}

// ---------- render ----------

bool gNight = false;  // noche real (por hora) o durmiendo: lo fija render()
uint16_t inkColor() { return (darkMode || gNight) ? UI_INK_NIGHT : UI_INK; }

// ---------- escena de fondo: bioma del tipo + hora real del RTC ----------

#define HORIZON 232  // linea donde el cielo se encuentra con el suelo

uint16_t lerp565(uint16_t a, uint16_t b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar + (br - ar) * i / n) << 11)) |
                    (((ag + (bg - ag) * i / n) << 5)) | (ab + (bb - ab) * i / n));
}

// hora del dia 0-23 (de la hora real cacheada cada 30s; 13 si no hay reloj)
int sceneHour() {
  uint32_t e = pet.lastSeenEpoch;
  return e ? (int)((e / 3600) % 24) : 13;
}

uint8_t currentDayPhase() {
  int h = sceneHour();
  if (h >= 6 && h < 12) return 0;
  if (h >= 12 && h < 18) return 1;
  if (h >= 18 && h < 22) return 2;
  return 3;
}

StrId dayPhaseTextId(uint8_t phase) {
  switch (phase) {
    case 0: return S_MORNING;
    case 2: return S_EVENING;
    case 3: return S_NIGHT;
    default: return S_DAY;
  }
}

// suelo de cada bioma de dia (de noche se mezcla hacia el azul nocturno)
static const uint16_t BIOME_SOIL[6] = {
  C565(0x7e, 0xc0, 0x7f),  // 0 pradera
  C565(0xdc, 0xca, 0x94),  // 1 playa (arena)
  C565(0x4f, 0x8a, 0x55),  // 2 bosque
  C565(0x8a, 0x55, 0x44),  // 3 volcan
  C565(0xa8, 0x90, 0x6a),  // 4 montana
  C565(0xe6, 0xee, 0xf5),  // 5 nieve
};

void drawClouds(uint32_t now, uint16_t col) {
  for (int k = 0; k < 2; k++) {
    int cx = (int)((now / 50 + k * 250) % 560) - 40;
    int cy = 70 + k * 34;
    gfx->fillCircle(cx, cy, 16, col);
    gfx->fillCircle(cx + 18, cy + 3, 13, col);
    gfx->fillCircle(cx - 15, cy + 4, 12, col);
  }
}

// Arène miniature validée : façade claire, grand toit rouge, emblème central,
// colonnes et doubles portes cyan. Les volumes restent volontairement larges
// pour conserver un vrai rendu pixel-art sur l'écran AMOLED rond.
void drawHomeGymCabinLegacy(uint8_t phase, uint8_t biome) {
  const int x=318, y=132;
  uint16_t outline=(phase==3)?C565(0x10,0x14,0x28):C565(0x24,0x2e,0x43);
  uint16_t stone=(phase==3)?C565(0x55,0x5f,0x78):C565(0xc7,0xd0,0xd8);
  uint16_t stoneHi=(phase==3)?C565(0x7c,0x88,0xa2):C565(0xf1,0xf3,0xf4);
  uint16_t roof=(phase==3)?C565(0x71,0x25,0x3f):C565(0xc8,0x32,0x45);
  uint16_t roofHi=(phase==3)?C565(0xa0,0x3b,0x5e):C565(0xec,0x53,0x5e);
  uint16_t glass=(phase==3)?C565(0xff,0xd8,0x62):C565(0x57,0xc8,0xe8);
  uint16_t door=(phase==3)?C565(0x1d,0x29,0x43):C565(0x30,0x6e,0x91);
  uint16_t warm=(phase==3)?C565(0xff,0xd2,0x58):C565(0xf5,0xb9,0x3d);
  uint16_t ground=lerp565(BIOME_SOIL[biome<6?biome:0],outline,7,16);

  // Ombre, perron et trois marches comme sur le visuel validé.
  gfx->fillRect(x+2,y+101,124,5,ground);
  gfx->fillRect(x+14,y+94,100,7,outline);
  gfx->fillRect(x+20,y+94,88,3,stoneHi);
  gfx->fillRect(x+26,y+88,76,6,outline);
  gfx->fillRect(x+32,y+88,64,3,stoneHi);

  // Façade symétrique et ailes légèrement avancées.
  gfx->fillRect(x+6,y+40,116,50,outline);
  gfx->fillRect(x+11,y+44,106,42,stone);
  gfx->fillRect(x+1,y+34,126,11,outline);
  gfx->fillRect(x+7,y+34,114,6,roof);
  gfx->fillRect(x+16,y+40,96,3,roofHi);

  // Toit rouge étagé, large et immédiatement lisible.
  gfx->fillRect(x+39,y+3,50,4,outline);
  gfx->fillRect(x+29,y+7,70,5,outline);
  gfx->fillRect(x+19,y+12,90,5,outline);
  gfx->fillRect(x+9,y+17,110,8,outline);
  gfx->fillRect(x+15,y+20,98,15,roof);
  gfx->fillRect(x+25,y+15,78,6,roofHi);
  gfx->fillRect(x+35,y+10,58,5,roofHi);

  // Grand emblème Poké Ball centré dans le fronton.
  gfx->fillCircle(x+64,y+27,13,outline);
  gfx->fillCircle(x+64,y+27,9,C565(0xf2,0x42,0x4f));
  gfx->fillRect(x+55,y+27,18,4,outline);
  gfx->fillCircle(x+64,y+29,4,stoneHi);
  gfx->drawCircle(x+64,y+29,4,outline);

  // Deux colonnes épaisses encadrent les doubles portes.
  gfx->fillRect(x+20,y+47,14,39,outline);
  gfx->fillRect(x+24,y+47,7,35,stoneHi);
  gfx->fillRect(x+94,y+47,14,39,outline);
  gfx->fillRect(x+97,y+47,7,35,stoneHi);
  gfx->fillRect(x+42,y+50,44,38,outline);
  gfx->fillRect(x+46,y+54,17,34,door);
  gfx->fillRect(x+65,y+54,17,34,door);
  gfx->fillRect(x+62,y+54,4,34,stoneHi);
  gfx->fillRect(x+50,y+59,9,16,glass);
  gfx->fillRect(x+69,y+59,9,16,glass);
  gfx->fillCircle(x+59,y+81,2,warm);
  gfx->fillCircle(x+69,y+81,2,warm);

  // Fenêtres des ailes, lumineuses la nuit.
  gfx->fillRect(x+7,y+53,15,23,outline);
  gfx->fillRect(x+11,y+57,7,15,warm);
  gfx->fillRect(x+106,y+53,15,23,outline);
  gfx->fillRect(x+110,y+57,7,15,warm);

  if (biome==5) {
    uint16_t snow=C565(0xf1,0xf6,0xff);
    gfx->fillRect(x+9,y+17,29,4,snow);
    gfx->fillRect(x+90,y+17,29,4,snow);
    gfx->fillRect(x+7,y+34,114,3,snow);
    gfx->fillRect(x+14,y+88,100,3,snow);
  }
}

// Affiche directement le sprite validé, sans le reconstruire avec des formes.
// Les pixels transparents laissent apparaître le décor dynamique de l'accueil.
void drawHomeGymCabin(uint8_t phase, uint8_t biome) {
  constexpr uint8_t HOME_GYM_W=156, HOME_GYM_H=136;
  const SceneArt art=sceneArt(SceneGym,0);
  if(art.size!=uint32_t(HOME_GYM_W)*HOME_GYM_H) { drawHomeGymCabinLegacy(phase,biome); return; }
  const int16_t x0=155, y0=128;
  for (uint8_t y=0; y<HOME_GYM_H; y++) {
    uint8_t x=0;
    while (x<HOME_GYM_W) {
      uint8_t color=pgm_read_byte(&art.data[(uint16_t)y*HOME_GYM_W+x]);
      uint8_t start=x++;
      while (x<HOME_GYM_W &&
             pgm_read_byte(&art.data[(uint16_t)y*HOME_GYM_W+x])==color) x++;
      if (color) {
        uint16_t rgb=pgm_read_word(&art.pal[color]);
        gfx->fillRect(x0+start,y0+y,x-start,1,rgb);
      }
    }
  }
}

// Sols d'accueil validés : six décors pixel art partageant exactement la
// même ligne d'horizon. Chaque pixel source est affiché en bloc 2x2.
void drawHomeHabitatGround(uint8_t biome) {
  uint8_t b=biome<6?biome:0;
  constexpr uint8_t HOME_HABITAT_W=250, HOME_HABITAT_H=105;
  const SceneArt art=sceneArt(SceneHabitat,b);
  if(art.size!=uint32_t(HOME_HABITAT_W)*HOME_HABITAT_H) {
    // Sans microSD : un sol uni de la couleur du biome.
    static const uint16_t plain[6]={C565(0x6c,0xb8,0x48),C565(0x3a,0x8f,0xd0),C565(0x3f,0x8a,0x3c),
                                    C565(0x5a,0x38,0x34),C565(0x9a,0x86,0x6c),C565(0xe4,0xee,0xf6)};
    gfx->fillRect(0,262,466,204,plain[b]);
    return;
  }
  const uint8_t *pixels=art.data;
  const uint16_t *palette=art.pal;
  const int16_t x0=-17;
  // Volcan reste à sa position dédiée ; Roche est remonté exactement de 4 px.
  const int16_t y0=(b==3)?181:(b==4?189:193);
  for (uint8_t y=0; y<HOME_HABITAT_H; y++) {
    uint8_t x=0;
    while (x<HOME_HABITAT_W) {
      uint8_t color=pgm_read_byte(&pixels[(uint16_t)y*HOME_HABITAT_W+x]);
      uint8_t start=x++;
      while (x<HOME_HABITAT_W &&
             pgm_read_byte(&pixels[(uint16_t)y*HOME_HABITAT_W+x])==color) x++;
      if (color) {
        uint16_t rgb=pgm_read_word(&palette[color]);
        gfx->fillRect(x0+start*2,y0+y*2,(x-start)*2,2,rgb);
      }
    }
  }
}

// Sur le décor aquatique, l'arène repose sur un petit îlot herbeux plutôt
// que directement dans le lac. La forme reste volontairement pixelisée.
void drawHomeGymPlatform(uint8_t biome, uint8_t phase) {
  if (biome==1) {
    uint16_t edge=(phase==3)?C565(0x16,0x35,0x2c):C565(0x28,0x62,0x35);
    uint16_t grass=(phase==3)?C565(0x25,0x58,0x3b):C565(0x63,0xa8,0x42);
    uint16_t light=(phase==3)?C565(0x36,0x70,0x47):C565(0x91,0xce,0x58);
    gfx->fillRoundRect(131,242,204,38,17,edge);
    gfx->fillRoundRect(135,237,196,36,16,grass);
    gfx->fillRect(147,239,172,5,light);
    for (int x=147;x<=307;x+=20)
      gfx->fillTriangle(x,243,x+5,233,x+10,243,light);
  }
}

void drawScene(uint8_t biome, uint32_t now, bool night) {
  int h=sceneHour();
  // 4 phases explicites sur 24 h :
  // 06-07 lever, 08-17 jour, 18-19 coucher, 20-05 nuit.
  uint8_t phase = (h>=6 && h<8) ? 0 : (h>=8 && h<18) ? 1 : (h>=18 && h<20) ? 2 : 3;
  if (night) phase=3;

  // Soleil de gauche (06 h) a droite (20 h), avec une arche haute a midi.
  // La progression utilise aussi les minutes : pas de saut a chaque heure.
  int minuteOfDay=pet.lastSeenEpoch ? (int)((pet.lastSeenEpoch/60) % 1440) : 13*60;
  int daylight=minuteOfDay-6*60;
  if (daylight<0) daylight=0;
  if (daylight>14*60) daylight=14*60;
  int sunX=94+(278*daylight)/(14*60);
  int sunY=HORIZON-18-(600L*daylight*(14*60-daylight))/((14L*60)*(14L*60));

  uint16_t top,mid,bot;
  if (phase==0) {       // lever du soleil
    top=C565(0x3b,0x32,0x8f); mid=C565(0xb8,0x55,0x9b); bot=C565(0xff,0xb0,0x58);
  } else if (phase==1) {// jour
    top=C565(0x0d,0x68,0xb8); mid=C565(0x39,0xa7,0xe3); bot=C565(0xa8,0xdf,0xee);
  } else if (phase==2) {// coucher
    top=C565(0x52,0x20,0x72); mid=C565(0xd2,0x43,0x62); bot=C565(0xff,0x9a,0x38);
  } else {              // nuit
    top=C565(0x07,0x10,0x31); mid=C565(0x0e,0x25,0x5a); bot=C565(0x18,0x39,0x78);
  }

  // Bandes pixel-art douces, proches du rendu validé.
  for (int y=0;y<HORIZON;y+=8) {
    uint16_t c = y < HORIZON/2
      ? lerp565(top,mid,y,HORIZON/2)
      : lerp565(mid,bot,y-HORIZON/2,HORIZON/2);
    gfx->fillRect(0,y,466,8,c);
  }

  // Astres et ciel.
  if (phase==3) {
    gfx->fillCircle(366,76,25,C565(0xf5,0xef,0xc8));
    gfx->fillCircle(376,68,23,lerp565(top,mid,1,3)); // croissant
    for (auto &st:STARS) gfx->fillRect(st[0],st[1],3,3,UI_WHITE);
  } else if (phase==0) {
    gfx->fillCircle(sunX,sunY,32,C565(0xff,0xd0,0x58));
    drawClouds(now,C565(0xff,0xc0,0xb8));
  } else if (phase==1) {
    gfx->fillCircle(sunX,sunY,25,C565(0xff,0xe2,0x58));
    drawClouds(now,C565(0xf7,0xfb,0xff));
  } else {
    gfx->fillCircle(sunX,sunY,34,C565(0xff,0xc1,0x45));
    drawClouds(now,C565(0xeb,0x7b,0x76));
  }

  uint8_t b=biome<6?biome:0;
  // Aucun ancien habitat n'est dessine ici : ni bande d'eau, ni arbres, ni
  // reliefs. Le ciel dynamique reste seul derriere les nouveaux sols pixel-art.
  gfx->fillRect(0,HORIZON,466,466-HORIZON,bot);

  // Les sols restent au fond. L'îlot aquatique puis l'arène sont dessinés
  // devant afin que la façade et les marches ne soient plus masquées.
  drawHomeHabitatGround(b);
  if(showHomeGym) {
    drawHomeGymPlatform(b,phase);
    drawHomeGymCabin(phase,b);
  }
}

void drawStarterPokeball(int cx, int cy, int r) {
  (void)r;
  // Meme vraie Poke Ball pixel-art 16x16 que dans le reste du firmware.
  // Echelle x5 : 80 px, centree dans chacune des trois zones tactiles.
  drawMap(SPR_ICON_PLAY, 16, cx - 40, cy - 40, 5, false);
}

void drawStarterThumbCentered(const uint8_t *b, int16_t dex, int cx, int cy, int maxSize) {
  if (!b) return;
  uint8_t w=b[0], h=b[1], n=b[2];
  const uint8_t *pal=b+3;
  const uint8_t *data=pal+n*2;
  int minX=w, minY=h, maxX=-1, maxY=-1;
  for (uint8_t y=0; y<h; y++) for (uint8_t x=0; x<w; x++) {
    if (data[(uint16_t)y*w+x] == 0xFF) continue;
    minX=min(minX,(int)x); minY=min(minY,(int)y);
    maxX=max(maxX,(int)x); maxY=max(maxY,(int)y);
  }
  if (maxX < minX || maxY < minY) return;
  int visibleW=maxX-minX+1, visibleH=maxY-minY+1;
  // La fiche starter doit respirer sur l'ecran rond : taille volontairement
  // plus sobre que l'accueil et le combat.
  const bool large=maxSize>2;  // apercu du starter, sinon case 64x64 de la Boite
  // Boite : zoom x2 net pour tous, reduit seulement si l'image deborde de la case.
  const int side=max(visibleW,visibleH);
  int zoom=large?pokemonPixelZoom(dex,visibleW,visibleH,150,170,150,3,6):side<=31?512:384;
  uint16_t colors[256];
  memcpy(colors,pal,n*2);
  drawSpriteZoom(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,data,w,{minX,minY,visibleW,visibleH},colors,
                 cx-visibleW*zoom/512,cy-visibleH*zoom/512,zoom,false,0);
}

// Miniature de secours de la fenetre de la Boite, a la taille de la fiche.
void drawBoxSelectionThumbCentered(const uint8_t *b, int16_t dex, int cx, int groundY) {
  if (!b) return;
  uint8_t w=b[0], h=b[1], n=b[2];
  const uint8_t *pal=b+3;
  const uint8_t *data=pal+n*2;
  int minX=w, minY=h, maxX=-1, maxY=-1;
  for (uint8_t y=0; y<h; y++) for (uint8_t x=0; x<w; x++) {
    if (data[(uint16_t)y*w+x] == 0xFF) continue;
    minX=min(minX,(int)x); minY=min(minY,(int)y);
    maxX=max(maxX,(int)x); maxY=max(maxY,(int)y);
  }
  if (maxX < minX || maxY < minY) return;
  int visibleW=maxX-minX+1, visibleH=maxY-minY+1;
  const int zoom=pokemonCardZoom(dex,visibleW,visibleH);
  uint16_t colors[256];
  memcpy(colors,pal,n*2);
  drawSpriteZoom(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,data,w,{minX,minY,visibleW,visibleH},colors,
                 cx-visibleW*zoom/512,groundY-visibleH*zoom/256,zoom,false,0);
}

void drawStarterCentered(const char *text, int y, uint8_t size, uint16_t color) {
  gfx->setTextColor(color);
  gfx->setTextSize(size);
  gfx->setCursor(CX - (int)strlen(text) * 3 * size, y);
  gfx->print(text);
}

// Premier demarrage : generation -> Pokeball -> popup du starter -> confirmation.
void renderStarterSelect() {
  if (!starterDirty) { perfRenderSkipCount++; return; }
  starterDirty = false;
  gfx->fillScreen(uiBg());

  if (!starterLanguageChosen) {
    drawStarterCentered("PokeTama", 48, 3, uiInk());
    drawStarterCentered("Moretro3D", 86, 2, C565(0xe8,0x32,0x3f));
    static const char *LANG_NAMES[6] = {
      "ESPANOL", "ENGLISH", "FRANCAIS", "DEUTSCH", "ITALIANO", "PORTUGUES"
    };
    static const int16_t LANG_X[2] = { 50, 242 };
    static const int16_t LANG_Y[3] = { 148, 224, 300 };
    for (uint8_t row=0; row<3; row++) {
      for (uint8_t col=0; col<2; col++) {
        uint8_t lang=row*2+col;
        gfx->fillRoundRect(LANG_X[col],LANG_Y[row],174,58,16,uiPanel());
        gfx->drawRoundRect(LANG_X[col],LANG_Y[row],174,58,16,UI_TRACK);
        gfx->setTextColor(uiInk()); gfx->setTextSize(2);
        gfx->setCursor(LANG_X[col]+87-strlen(LANG_NAMES[lang])*6,LANG_Y[row]+21);
        gfx->print(LANG_NAMES[lang]);
      }
    }
    gfx->flush();
    return;
  }

  if (starterGeneration == 0) {
    drawStarterCentered(T(S_CHOOSE_GENERATION), 92, 2, 0x0000);
    static const uint16_t GEN_COLORS[3] = { 0xF800, 0xFD20, 0x07E0 };
    for (uint8_t i = 0; i < 3; i++) {
      int gy = STARTER_GEN_Y + i * 82;
      gfx->fillRoundRect(82, gy, 302, STARTER_GEN_H, 18, lerp565(GEN_COLORS[i], uiPanel(), 3, 8));
      gfx->drawRoundRect(82, gy, 302, STARTER_GEN_H, 18, GEN_COLORS[i]);
      char generation[20];
      snprintf(generation, sizeof(generation), T(S_GENERATION_FMT), i + 1);
      drawStarterCentered(generation, gy + 22, 2, 0x0000);
    }
    gfx->fillRoundRect(96,368,274,46,14,UI_TRACK);
    gfx->setTextColor(uiContrastText(UI_TRACK)); gfx->setTextSize(2);
    const char *backText=T(S_LAN_BACK);
    gfx->setCursor(CX-(int)strlen(backText)*6,383); gfx->print(backText);
  } else {
    char generation[20];
    snprintf(generation, sizeof(generation), T(S_GENERATION_FMT), starterGeneration);
    drawStarterCentered(generation, 112, 2, 0x0000);
    static const int BALL_X[3] = { 104, 233, 362 };
    static const uint16_t STARTER_COLORS[3] = {
      C565(0x35,0xb8,0x58), // plante
      C565(0xef,0x45,0x3a), // feu
      C565(0x38,0x88,0xe8)  // eau
    };
    for (uint8_t i = 0; i < 3; i++) {
      drawStarterPokeball(BALL_X[i], STARTER_BALL_Y, STARTER_BALL_R);
      const char *starterName=dexName(STARTER_DEX[starterGeneration - 1][i]);
      gfx->setTextColor(STARTER_COLORS[i]);
      gfx->setTextSize(2);
      gfx->setCursor(BALL_X[i] - strlen(starterName) * 6, 286);
      gfx->print(starterName);
    }
    drawStarterCentered(T(S_TOUCH_POKEBALL), 330, 1, 0x0000);
    gfx->fillRoundRect(96,368,274,46,14,UI_TRACK);
    gfx->setTextColor(uiContrastText(UI_TRACK)); gfx->setTextSize(2);
    const char *backText=T(S_LAN_BACK);
    gfx->setCursor(CX-(int)strlen(backText)*6,383); gfx->print(backText);
  }

  if (starterPreviewDex > 0) {
    const DexEntry &de = DEX_TBL[starterPreviewDex];
    // Vraie fiche plein ecran, claire et sans carte posee au milieu.
    gfx->fillScreen(UI_WHITE);
    const uint8_t *th = thumbs.get(starterPreviewDex);
    drawStarterThumbCentered(th, starterPreviewDex, CX, 190, 8);
    drawStarterCentered(dexName(starterPreviewDex), 302, 3, de.accent);
    // Zone sure du rond 1,75 pouce : aucun coin de bouton n'est coupe.
    gfx->fillRoundRect(84,358,140,50,14,UI_TRACK);
    gfx->fillRoundRect(242,358,140,50,14,UI_BAR_OK);
    gfx->setTextSize(2);
    const char *backText=T(S_LAN_BACK);
    gfx->setTextColor(uiContrastText(UI_TRACK));
    gfx->setCursor(154-(int)strlen(backText)*6,375); gfx->print(backText);
    const char *okText=T(S_VALIDATE);
    gfx->setTextColor(uiContrastText(UI_BAR_OK));
    gfx->setCursor(312-(int)strlen(okText)*6,375); gfx->print(okText);
  }
  gfx->flush();
}

void render() {
  if (staticScreenClean()) { perfRenderSkipCount++; return; }
  if (pet.awaitingStarter()) {  // primera partida: elegir inicial (prioridad total)
    renderStarterSelect();
    return;
  }
  if (biomeSelectOpen) {
    renderBiomeSelection();
    return;
  }
  if (galleryOpen) {
    renderGallery();
    return;
  }
  if (gameOpen) {
    renderGame();
    return;
  }
  if (sackOpen) {
    renderSack();
    return;
  }
  if (battleOpen) {
    renderBattle();
    return;
  }
  if (kbOpen) {
    renderKeyboard();
    return;
  }
  if (helpOpen) {
    renderHelp();
    return;
  }
  if (clockOpen) {
    renderClock();
    return;
  }
  if (cardOpen) {
    renderCard();
    return;
  }
  int h = sceneHour();
  gNight = pet.sleeping || h < 6 || h >= 20;
  // drawScene cubre los 466x466 completos: sin fillScreen(NEGRO) previo para
  // que un flush DMA solapado nunca capture negro a medias (anti-parpadeo)
  drawScene(pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome, millis(), gNight);

  if (pet.ceremony) {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    const char *msg = (pet.ceremony == CER_FAREWELL) ? T(S_FAREWELL)
                      : (pet.ceremony == CER_RUNAWAY) ? T(S_RUNAWAY)
                                                      : T(S_GOODBYE);
    drawHeader(dexName(pet.speciesId), d.accent, msg);
    drawCeremony();
    gfx->flush();
    return;
  }

  if (pet.isEgg()) {
    drawHeader(T(S_EGG_HDR), inkColor(), eggMsg());
    int s = 5, x = CX - 16 * s, y = PET_CY - 16 * s;
    drawMap(SPR_EGG, SPRITE_H, x, y, s, false);
    if (pet.eggCracks() >= 1)
      for (auto &c : CRACK1) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggCracks() >= 2)
      for (auto &c : CRACK2) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggRarity() >= R_RARO) {
      const char *rar = (pet.eggRarity() == R_LEGENDARIO) ? T(S_EGG_LEGEND) : T(S_EGG_RARE);
      gfx->setTextColor(pet.eggRarity() == R_LEGENDARIO ? UI_BAR_WARN : 0x4C98);
      gfx->setTextSize(2);
      gfx->setCursor(CX - strlen(rar) * 6, 316);
      gfx->print(rar);
    }
    char reg[24];
    snprintf(reg, sizeof(reg), T(S_POKEDEX_FMT), pet.registeredCount());
    gfx->fillRect(0, 312, 466, 154, gNight ? UI_BG_NIGHT : uiBg());
    gfx->setTextColor(inkColor());
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(reg) * 6, 348);
    gfx->print(reg);
  } else {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    char name[28];
    const char *base = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
    snprintf(name, sizeof(name), "%s%s", pet.shiny ? "*" : "", base);
    drawHomeIdentity(name, pet.level(), gNight ? UI_INK_NIGHT : d.accent, statusMsg());
    // L'identité en haut remplace l'ancien badge qui encombrait le petit écran.

    drawPet();
    drawBath();
    drawPoops();
    // panel inferior: base limpia para barras y botones sobre el paisaje
    gfx->fillRect(0, 312, 466, 154, gNight ? UI_BG_NIGHT : uiBg());
    drawBars();
    drawButtons();
    drawCelebration();
    drawPetEvent();
    if (gameMenuOpen) drawGameMenu();
    if (pet.wantEvolveButton()) drawEvolveButton();
  }

  if (pet.sleeping) {
    gfx->setTextColor(UI_INK_NIGHT);
    gfx->setTextSize(3);
    gfx->setCursor(320, 130);
    gfx->print("Zz");
  }

  if (wildPromptUntil) {
    if (millis() > wildPromptUntil) wildPromptUntil = 0;
    else drawWildPrompt();
  }

#ifdef POKETAMA_LOCAL_PLAY
  if (!localPage && !pet.isEgg() && !gameMenuOpen && !wildPromptUntil && !feedMenuUntil && !choiceKind && !pet.ceremony) {
    auto drawTab=[&](const HomeTabPixel *pixels,size_t count,int x,int y) {
      for (size_t i=0;i<count;i++) {
        HomeTabPixel pixel;
        memcpy_P(&pixel,pixels+i,sizeof(pixel));
        gfx->drawPixel(x+pixel.x,y+pixel.y,pixel.color);
      }
    };
    drawTab(HOME_TAB_LOCAL,sizeof(HOME_TAB_LOCAL)/sizeof(HomeTabPixel),382,89);
    drawTab(HOME_TAB_POKEDEX,sizeof(HOME_TAB_POKEDEX)/sizeof(HomeTabPixel),382,224);
    drawTab(HOME_TAB_SHINYDEX,sizeof(HOME_TAB_SHINYDEX)/sizeof(HomeTabPixel),0,224);
  }
  if(localPage!=1) releaseLocalPopup();
  if(localPage==2) { renderLocalExchange(); gfx->flush(); return; }
  if(localPage==3) { renderLocalDuel(); gfx->flush(); return; }
  if(localPage==1) {
    if(!drawLocalPopup(gfx)) {
      gfx->fillRoundRect(111,140,244,213,14,C565(12,25,48));
      gfx->setTextSize(2); gfx->setTextColor(UI_WHITE);
      printCentered(tr6("MODO LOCAL","LOCAL MODE","MODE LOCAL","LOKALMODUS","LOCALE","MODO LOCAL"),233,158,2);
      gfx->fillRoundRect(127,190,212,50,8,C565(17,128,151));
      printCentered(tr6("INTERCAMBIO","TRADE","ECHANGE","TAUSCH","SCAMBIO","TROCA"),233,208,2);
      gfx->fillRoundRect(127,248,212,51,8,C565(180,45,57));
      printCentered(tr6("COMBATE","BATTLE","COMBAT","KAMPF","LOTTA","BATALHA"),233,266,2);
      gfx->fillRoundRect(174,308,118,32,7,C565(68,88,111));
      printCentered(tr6("CERRAR","CLOSE","FERMER","ENDE","CHIUDI","FECHAR"),233,317,2);
    }
    else if(gLang!=LANG_FR) {
      // Le texte francais fait partie de l'image : on le recouvre.
      auto cover=[](int x,int y,int w,int h,uint16_t color,const char *label) {
        gfx->fillRect(x,y,w,h,color); gfx->setTextColor(UI_WHITE);
        printCentered(label,x+w/2,y+h/2-8,int(strlen(label))*12<=w?2:1);
      };
      cover(152,151,162,20,C565(12,38,78),tr6("MODO LOCAL","LOCAL MODE","MODE LOCAL","LOKALMODUS","LOCALE","MODO LOCAL"));
      cover(203,196,130,36,C565(0,172,200),tr6("CAMBIAR","TRADE","ECHANGE","TAUSCH","SCAMBIO","TROCA"));
      cover(203,256,130,34,C565(243,50,56),tr6("COMBATE","BATTLE","COMBAT","KAMPF","LOTTA","BATALHA"));
      cover(182,312,102,22,C565(61,89,126),tr6("CERRAR","CLOSE","FERMER","ENDE","CHIUDI","FECHAR"));
    }
    gfx->flush(); return;
  }
  if(localPage==4) {
    bool art=drawArenaArt(gfx,"local",2);
    uint16_t navy=C565(22,39,65), teal=C565(25,159,182), gold=C565(255,215,95);
    if(!art) {
      gfx->fillScreen(C565(245,231,200));
      gfx->fillRoundRect(67,130,332,228,16,navy);
      gfx->setTextSize(2); gfx->setTextColor(UI_WHITE);
      
    }
    if(!art || gLang!=LANG_FR) {
      if(art) gfx->fillRect(124,129,218,25,C565(8,36,74));
      gfx->setTextColor(UI_WHITE); printCentered(tr6("SALA LOCAL","LOCAL LOBBY","SALON LOCAL","LOKALE LOBBY","SALA LOCALE","SALA LOCAL"),CX,134,2);
    }
    const char *first=LocalLink::seen?LocalLink::seenName:
                      LocalLink::haveBlePeer?LocalLink::blePeerName:"";
    bool second=LocalLink::seen && LocalLink::haveBlePeer &&
                strcmp(LocalLink::seenName,LocalLink::blePeerName)!=0;
    auto row=[&](int y,const char *name) {
      bool chosen=*name && strcmp(lobbySelection,name)==0;
      gfx->fillRoundRect(88,y,290,45,6,chosen?teal:navy);
      gfx->drawRoundRect(88,y,290,45,6,chosen?gold:UI_WHITE);
      if(chosen) gfx->fillTriangle(101,y+12,101,y+32,115,y+22,gold);
      gfx->setTextSize(2); gfx->setTextColor(UI_WHITE);
      gfx->setCursor(CX-int(strlen(name))*6,y+14); gfx->print(name);
      return chosen;
    };
    bool chosen=row(181,*first?first:tr6("Buscando...","Searching...","Recherche...","Suche...","Ricerca...","Procurando..."));
    chosen=row(235,second?LocalLink::blePeerName:"")||chosen;
    auto key=[&](int x,int w,const char *label,uint16_t color) {
      gfx->fillRoundRect(x,305,w,39,6,color);
      gfx->drawRoundRect(x,305,w,39,6,UI_WHITE);
      gfx->setTextSize(2); gfx->setTextColor(UI_WHITE);
      gfx->setCursor(x+(w-int(strlen(label))*12)/2,317); gfx->print(label);
    };
    key(98,124,tr6("Volver","Back","Retour","Zurueck","Indietro","Voltar"),C565(62,81,101));
    key(244,125,tr6("Aceptar","Confirm","Confirmer","Okay","Conferma","Confirmar"),chosen?C565(211,43,52):C565(62,81,101));
    gfx->flush(); return;
  }
#endif
  // selector de comida
  if (feedMenuUntil) {
    if (millis() > feedMenuUntil) {
      feedMenuUntil = 0;
    } else {
      gfx->fillRoundRect(101, 288, 264, 64, 14, uiPanel());
      gfx->drawRoundRect(101, 288, 264, 64, 14, inkColor());
      drawMap(SPR_ICON_FOOD, 16, 110, 296, 3, false);
      drawMap(SPR_ICON_BERRY_B, 16, 176, 296, 3, false);
      drawMap(SPR_ICON_BERRY_G, 16, 242, 296, 3, false);
      drawMap(SPR_ICON_CANDY, 16, 308, 296, 3, false);
    }
  }

  // dialogo de decision (evolucionar/mantener, despedirse/quedaros)
  if (choiceKind) {
    if (millis() > choiceUntil) choiceKind = 0;
    else if (choiceKind == 2) drawEeveeChoice();
    else drawChoiceDialog();
  }

  gfx->flush();
}

// ---------- minijuego: toques con la pokeball ----------

void drawGameMenu() {
  gameMenuDirty = false;
  gfx->fillRoundRect(78, 112, 310, 266, 18, uiPanel());
  gfx->drawRoundRect(78, 112, 310, 266, 18, uiInk());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  const char *title = T(S_GOAL_PLAY);
  gfx->setCursor(CX - strlen(title) * 9, 124);
  gfx->print(title);
  static const char *runnerLabels[LANG_COUNT] = { "CORRER", "RUN", "COURSE", "LAUF", "CORSA", "CORRIDA" };
  const char *labels[6] = { T(S_GAME_BALL), T(S_GAME_CATCH), T(S_GAME_MEMO), T(S_GAME_CLEAN), T(S_GAME_TYPE), runnerLabels[gLang < LANG_COUNT ? gLang : LANG_EN] };
  uint16_t cols[6] = { UI_BAR_BAD, UI_BAR_WARN, 0x4C98, UI_BAR_OK, 0xF3B7, 0x7D8C };
  for (int i = 0; i < 6; i++) {
    const GameMenuTile &t = GAME_MENU_TILES[i];
    gfx->fillRoundRect(t.x, t.y, t.w, t.h, 14, cols[i]);
    gfx->drawRoundRect(t.x, t.y, t.w, t.h, 14, uiInk());
    gfx->setTextColor(uiContrastText(cols[i]));
    gfx->setTextSize(2);
    gfx->setCursor(t.x + (t.w - (int)strlen(labels[i]) * 12) / 2, t.y + (t.h - 16) / 2);
    gfx->print(labels[i]);
  }
}

void startGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 0;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  hitTime = 0;
  ballLastHitAt = 0;
  gamePetX = 233;
  respawnBall();
  sfxPlay(SFX_GAME_START);
}

void spawnCatchTarget() {
  catchX = 86 + random(294);
  catchY = 118 + random(206);
  catchIcon = random(3);
  uint32_t life = 980;
  uint32_t speedup = (uint32_t)gameScore * 35;
  if (speedup > 530) speedup = 530;
  life -= speedup;
  catchTargetUntil = millis() + life;
}

void startCatchGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 1;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  catchUntil = millis() + 20000;
  spawnCatchTarget();
  sfxPlay(SFX_GAME_START);
}

void startMemoRound() {
  if (memoLen < 14) memoSeq[memoLen++] = random(4);
  memoShow = 0;
  memoInput = 0;
  memoActivePad = -1;
  memoHintPad = -1;
  memoShowing = true;
  memoNextAt = millis() + 350;
  memoTurnUntil = 0;
}

void startMemoGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 2;
  gameOverUntil = 0;
  gameScore = 0;
  gameNewHi = false;
  gameGain = 0;
  memoLen = 0;
  memoRounds = 0;
  memoFlashPad = -1;
  memoHintPad = -1;
  memoFlashUntil = memoFailUntil = memoTurnUntil = 0;
  startMemoRound();
  sfxPlay(SFX_GAME_START);
}

void spawnCleanSpot() {
  for (uint8_t i = 0; i < 4; i++) {
    if (cleanAlive[i]) continue;
    cleanX[i] = 88 + random(290);
    cleanY[i] = 122 + random(224);
    cleanAlive[i] = true;
    cleanActive++;
    return;
  }
}

void startCleanGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 3;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  cleanActive = 0;
  for (uint8_t i = 0; i < 4; i++) cleanAlive[i] = false;
  cleanUntil = millis() + 18000;
  cleanSpawnAt = millis();
  spawnCleanSpot();
  sfxPlay(SFX_GAME_START);
}

static const uint8_t TYPE_DEF_POOL[] = {
  TYPE_GRASS, TYPE_FIRE, TYPE_WATER, TYPE_ELECTRIC, TYPE_ROCK, TYPE_GROUND,
  TYPE_FLYING, TYPE_POISON, TYPE_PSYCHIC, TYPE_GHOST, TYPE_DRAGON, TYPE_ICE
};
static const uint8_t TYPE_COUNTER_POOL[] = {
  TYPE_FIRE, TYPE_WATER, TYPE_GRASS, TYPE_GROUND, TYPE_WATER, TYPE_WATER,
  TYPE_ELECTRIC, TYPE_PSYCHIC, TYPE_BUG, TYPE_GHOST, TYPE_ICE, TYPE_FIRE
};
static const uint8_t TYPE_OPTION_POOL[] = {
  TYPE_NORMAL, TYPE_FIRE, TYPE_WATER, TYPE_ELECTRIC, TYPE_GRASS, TYPE_ICE,
  TYPE_FIGHTING, TYPE_POISON, TYPE_GROUND, TYPE_FLYING, TYPE_PSYCHIC, TYPE_BUG,
  TYPE_ROCK, TYPE_GHOST, TYPE_DRAGON
};

void nextTypeQuestion() {
  uint8_t q = (uint8_t)random(sizeof(TYPE_DEF_POOL));
  typeEnemy = TYPE_DEF_POOL[q];
  uint8_t correct = TYPE_COUNTER_POOL[q];
  typeCorrect = (uint8_t)random(3);
  for (uint8_t i = 0; i < 3; i++) typeChoice[i] = TYPE_NONE;
  typeChoice[typeCorrect] = correct;
  for (uint8_t i = 0; i < 3; i++) {
    if (i == typeCorrect) continue;
    uint8_t cand;
    do {
      cand = TYPE_OPTION_POOL[random(sizeof(TYPE_OPTION_POOL))];
    } while (cand == correct || cand == typeChoice[0] || cand == typeChoice[1] || cand == typeChoice[2] ||
             battleTypeEffectPct(cand, typeEnemy, TYPE_NONE) > 100);
    typeChoice[i] = cand;
  }
  typeUntil = millis() + 4200;
}

void startTypeGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 4;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  nextTypeQuestion();
  sfxPlay(SFX_GAME_START);
}

void startRunnerGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 5;
  gameOverUntil = 0;
  gameScore = 0;
  gameGain = 0;
  gameNewHi = false;
  runnerY = 315;
  runnerVY = 0;
  runnerObstacleX = 438;
  runnerGrounded = true;
  runnerLastFrameAt = millis();
  sfxPlay(SFX_GAME_START);
}

void respawnBall() {
  ballX = 112 + random(242);
  ballY = 82;
  float sp = 3.35f + gameScore * 0.14f;
  if (sp > 8.4f) sp = 8.4f;
  ballVX = random(2) ? sp : -sp;
  ballVX += ((int)random(9) - 4) * 0.28f;
  ballVY = 2.05f;
}

int ballHitRadius() {
  if (gameScore >= 20) return 38;
  if (gameScore >= 8) return 44;
  return 50;
}

void gameTap(int16_t x, int16_t y) {
  if (gameMode == 5) {
    if (gameOverUntil) { gameOpen = false; sfxPlay(SFX_TAP); return; }
    if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
    if (runnerGrounded) {
      runnerVY = -9.8f;
      runnerGrounded = false;
      sfxPlay(SFX_TAP);
    }
    return;
  }
  if (gameMode == 1) {
    catchTap(x, y);
    return;
  }
  if (gameMode == 2) {
    memoTap(x, y);
    return;
  }
  if (gameMode == 3) {
    cleanTap(x, y);
    return;
  }
  if (gameMode == 4) {
    typeTap(x, y);
    return;
  }
  if (gameOverUntil) return;
  if (y < 72) {  // tocar la cabecera = abandonar sin premio
    gameOpen = false;
    sfxPlay(SFX_TAP);
    return;
  }
  float dx = ballX - x, dy = ballY - y;
  int hitRadius = ballHitRadius();
  if (dx * dx + dy * dy < hitRadius * hitRadius) {  // toque a la bola!
    uint32_t now = millis();
    if (now - ballLastHitAt < 260 || ballVY < -0.25f) return;
    gameScore++;
    sfxPlay(SFX_MINIGAME_OK);
    float lift = 4.65f + (gameScore > 16 ? 1.7f : gameScore * 0.11f);
    ballVY = -lift;
    float drift = 0.38f + (gameScore >= 6 ? 0.08f : 0.0f) + (gameScore >= 14 ? 0.10f : 0.0f);
    float chaos = ((int)random(17) - 8) * 0.26f;
    ballVX += dx * drift + chaos;
    if (random(100) < 28) ballVX = -ballVX * (0.72f + random(45) * 0.01f);
    if (ballVX > 11.5f) ballVX = 11.5f;
    if (ballVX < -11.5f) ballVX = -11.5f;
    hitX = ballX;
    hitY = ballY;
    hitTime = now;
    ballLastHitAt = now;
  }
}

void finishCatchGame() {
  gameNewHi = (gameScore > pet.catchHi);
  gameGain = pet.applyCatchResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

void catchTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  int dx = x - catchX, dy = y - catchY;
  if (dx * dx + dy * dy <= 52 * 52) {
    gameScore++;
    hitX = catchX;
    hitY = catchY;
    hitTime = millis();
    sfxPlay(SFX_MINIGAME_OK);
    spawnCatchTarget();
  } else if (++gameMisses >= 3) {
    finishCatchGame();
  } else {
    sfxPlay(SFX_MINIGAME_BAD);
  }
}

void finishMemoGame() {
  gameScore = memoRounds;
  gameNewHi = (memoRounds > pet.memoHi);
  gameGain = pet.applyMemoResult(memoRounds);
  sfxPlay(gameNewHi && memoRounds > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

int memoPadAt(int16_t x, int16_t y) {
  const int16_t px[4] = { 142, 324, 142, 324 };
  const int16_t py[4] = { 164, 164, 318, 318 };
  for (int i = 0; i < 4; i++) {
    int dx = x - px[i], dy = y - py[i];
    if (dx * dx + dy * dy <= 54 * 54) return i;
  }
  return -1;
}

void memoPadSound(uint8_t pad) {
  if (pad < 4) sfxPlay((uint8_t)(SFX_MEMO_PAD_0 + pad));
}

void memoTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  if (memoShowing || memoFailUntil || millis() < memoTurnUntil) return;
  int pad = memoPadAt(x, y);
  if (pad < 0) return;
  if (pad != memoSeq[memoInput]) {
    memoFlashPad = pad;
    memoFlashGood = false;
    memoFlashUntil = millis() + 620;
    memoHintPad = memoSeq[memoInput];
    memoFailUntil = memoFlashUntil;
    sfxPlay(SFX_MINIGAME_BAD);
    return;
  }
  memoFlashPad = pad;
  memoFlashGood = true;
  memoFlashUntil = millis() + 180;
  memoPadSound((uint8_t)pad);
  memoInput++;
  if (memoInput >= memoLen) {
    memoRounds++;
    if (memoLen >= 14) finishMemoGame();
    else startMemoRound();
  }
}

void finishCleanGame() {
  gameNewHi = (gameScore > pet.cleanHi);
  gameGain = pet.applyCleanResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

void cleanTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  for (uint8_t i = 0; i < 4; i++) {
    if (!cleanAlive[i]) continue;
    int dx = x - cleanX[i], dy = y - cleanY[i];
    if (dx * dx + dy * dy <= 38 * 38) {
      cleanAlive[i] = false;
      if (cleanActive) cleanActive--;
      gameScore++;
      hitX = cleanX[i];
      hitY = cleanY[i];
      hitTime = millis();
      sfxPlay(SFX_MINIGAME_OK);
      return;
    }
  }
  if (++gameMisses >= 3) finishCleanGame();
  else sfxPlay(SFX_MINIGAME_BAD);
}

void finishTypeGame() {
  gameNewHi = (gameScore > pet.typeHi);
  gameGain = pet.applyTypeResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

void finishRunnerGame() {
  if (gameOverUntil) return;
  gameNewHi = (gameScore > pet.gameHi);
  gameGain = pet.applyRunnerResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : (gameScore >= 6 ? SFX_LEVEL : SFX_MINIGAME_BAD));
  gameOverUntil = millis() + 5200;
}

void typeTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  int idx = -1;
  for (int i = 0; i < 3; i++) {
    int by = 210 + i * 60;
    if (x >= 70 && x <= 396 && y >= by - 8 && y <= by + 56) idx = i;
  }
  if (idx < 0) return;
  if ((uint8_t)idx == typeCorrect) {
    gameScore++;
    sfxPlay(SFX_MINIGAME_OK);
    nextTypeQuestion();
  } else {
    if (++gameMisses >= 3) finishTypeGame();
    else sfxPlay(SFX_MINIGAME_BAD);
  }
}

void stepGame() {
  float grav = 1.14f + gameScore * 0.046f;
  if (gameScore >= 5) grav += 0.14f;
  if (gameScore >= 12) grav += 0.18f;
  if (grav > 2.10f) grav = 2.10f;
  ballVX += sinf((millis() + gameScore * 97) * 0.018f) * 0.11f;
  if (random(100) < 7) ballVX += ((int)random(7) - 3) * 0.22f;
  ballVY += grav;
  ballX += ballVX;
  ballY += ballVY;
  // rebote en la pared circular
  float dx = ballX - CX, dy = ballY - CY;
  float d = sqrtf(dx * dx + dy * dy);
  if (d > 205) {
    float nx = dx / d, ny = dy / d;
    float dot = ballVX * nx + ballVY * ny;
    if (dot > 0) {
      ballVX = (ballVX - 2 * dot * nx) * 1.05f;
      ballVY = (ballVY - 2 * dot * ny) * 0.88f;
      ballVX += ((int)random(9) - 4) * 0.18f;
      sfxPlay(SFX_BALL_BOUNCE);
    }
    ballX = CX + nx * 205;
    ballY = CY + ny * 205;
  }
  if (ballY > 384) {  // al suelo
    if (++gameMisses >= 3) {
      gameNewHi = (gameScore > pet.gameHi);
      pet.playResult(gameScore);  // actualiza el record y da felicidad
      sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
      gameOverUntil = millis() + 4000;
    } else {
      respawnBall();
      sfxPlay(SFX_BALL_MISS);
    }
  }
  // el bicho la sigue por abajo
  float chase = (ballX - gamePetX) * 0.12f;
  if (chase > 7) chase = 7;
  if (chase < -7) chase = -7;
  gamePetX += chase;
}

// ---------- saco de entrenamiento (entrena la fuerza) ----------

void startSack() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  sackOpen = true;
  sackUntil = millis() + 10000;
  sackOverUntil = 0;
  sackHits = 0;
  sackShake = 0;
  sackNewHi = false;
  sfxPlay(SFX_GAME_START);
}

void sackTap() {
  if (millis() >= sackUntil) return;  // ya termino el tiempo
  sackHits++;
  sackShake = 16;  // sacude el saco
  if ((sackHits & 1) == 1) sfxPlay(SFX_PLAY);
}

void drawGameScene();  // prototipo (definida mas abajo)
const char *battleTypeName(uint8_t type);
uint16_t battleTypeColor(uint8_t type);

void renderSack() {
  uint32_t now = millis();
  drawGameScene();  // fondo del habitat
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;

  // pantalla de resultado
  if (sackOverUntil) {
    if (now > sackOverUntil) { sackOpen = false; return; }
    char b[20];
    snprintf(b, sizeof(b), T(S_HITS_FMT), sackHits);
    gfx->setTextColor(ink);
    gfx->setTextSize(4);
    gfx->setCursor(CX - strlen(b) * 12, 150);
    gfx->print(b);
    char g[18];
    snprintf(g, sizeof(g), T(S_STR_GAIN_FMT), sackGain);
    gfx->setTextColor(UI_BAR_BAD);
    gfx->setTextSize(3);
    gfx->setCursor(CX - strlen(g) * 9, 210);
    gfx->print(g);
    gfx->setTextSize(2);
    if (sackNewHi && sackHits > 0) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 256);
      gfx->print(T(S_NEW_RECORD));
    } else {
      char r[18];
      snprintf(r, sizeof(r), T(S_RECORD_FMT), pet.strHi);
      gfx->setTextColor(ink);
      gfx->setCursor(CX - strlen(r) * 6, 256);
      gfx->print(r);
    }
    gfx->flush();
    return;
  }

  // se acabaron los 10 s: aplicar entrenamiento
  if (now >= sackUntil) {
    sackNewHi = (sackHits > pet.strHi);
    sackGain = pet.trainStrength(sackHits);
    sfxPlay(sackNewHi ? SFX_MEDAL : SFX_PLAY);
    sackOverUntil = now + 3500;
    gfx->flush();
    return;
  }

  // aporreo activo
  sackShake *= 0.84f;
  int off = (int)(sackShake * sinf(now * 0.05f));
  int sx = CX + off, top = 86, sy = 150;
  gfx->fillRect(CX - 3, 56, 6, top - 56, ink);          // gancho/cuerda
  gfx->fillRect(sx - 4, top - 30, 8, 34, ink);          // cadena
  gfx->fillRoundRect(sx - 42, top, 84, 150, 26, C565(0xb5, 0x3a, 0x3a));  // saco
  gfx->fillRoundRect(sx - 42, top, 84, 22, 18, C565(0x7e, 0x28, 0x28));   // tapa
  gfx->drawRoundRect(sx - 42, top, 84, 150, 26, ink);
  gfx->fillRect(sx - 42, top + 70, 84, 4, C565(0x7e, 0x28, 0x28));        // costura

  // contador de golpes
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", sackHits);
  gfx->setTextColor(ink);
  gfx->setTextSize(6);
  gfx->setCursor(CX - strlen(buf) * 18, 268);
  gfx->print(buf);

  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_HIT_FAST)) * 6, 322);
  gfx->print(T(S_HIT_FAST));

  // barra de tiempo
  uint32_t left = sackUntil - now;
  int bw = 280, fw = (int)((uint32_t)bw * left / 10000);
  gfx->fillRoundRect(CX - bw / 2, 350, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 350, fw, 16, 5, UI_BAR_OK);

  gfx->flush();
}

// fondo del minijuego: hatibat del bicho (cielo por hora + suelo del bioma)
void drawGameScene() {
  int hh = sceneHour();
  bool night = darkMode || hh < 6 || hh >= 20;
  uint16_t top, bot;
  if (night)       { top = C565(0x0c, 0x12, 0x24); bot = C565(0x1e, 0x26, 0x46); }
  else if (hh < 8) { top = C565(0xd1, 0x6a, 0x86); bot = C565(0xf3, 0xb8, 0x7c); }
  else if (hh < 18){ top = C565(0x8f, 0xc8, 0xea); bot = C565(0xdc, 0xee, 0xe6); }
  else             { top = C565(0xc7, 0x5a, 0x4a); bot = C565(0xf0, 0xae, 0x64); }
  int hor = 376;
  for (int y = 0; y < hor; y += 8)
    gfx->fillRect(0, y, 466, 8, lerp565(top, bot, y, hor));
  if (night)
    for (auto &st : STARS) gfx->fillRect(st[0], st[1], 4, 4, UI_WHITE);
  uint8_t bio = pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome;
  uint16_t soil = BIOME_SOIL[bio < 6 ? bio : 0];
  if (night) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), 9, 16);
  gfx->fillRect(0, hor, 466, 466 - hor, soil);
}

void drawGameResult(const char *recordFmt, uint16_t record, StrId gainFmt) {
  drawGameScene();
  if (millis() > gameOverUntil) {
    gameOpen = false;
    return;
  }
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  char buf[22];
  snprintf(buf, sizeof(buf), T(S_SCORE_FMT), gameScore);
  gfx->setTextColor(ink);
  gfx->setTextSize(4);
  gfx->setCursor(CX - strlen(buf) * 12, 148);
  gfx->print(buf);
  char gain[18];
  snprintf(gain, sizeof(gain), T(gainFmt), gameGain);
  gfx->setTextColor(gainFmt == S_DEF_GAIN_FMT ? 0x4C98 : (gainFmt == S_HYG_GAIN_FMT ? UI_BAR_OK : UI_BAR_WARN));
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(gain) * 9, 204);
  gfx->print(gain);
  gfx->setTextSize(2);
  if (gameNewHi && gameScore > 0) {
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 256);
    gfx->print(T(S_NEW_RECORD));
  } else {
    char rec[20];
    snprintf(rec, sizeof(rec), recordFmt, record);
    gfx->setTextColor(ink);
    gfx->setCursor(CX - strlen(rec) * 6, 256);
    gfx->print(rec);
  }
  gfx->flush();
}

void renderCatchGame() {
  uint32_t now = millis();
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.catchHi, S_SPD_GAIN_FMT);
    return;
  }
  if (now >= catchUntil || gameMisses >= 3) {
    finishCatchGame();
    return;
  }
  if (now > catchTargetUntil) {
    if (++gameMisses >= 3) {
      finishCatchGame();
      return;
    }
    spawnCatchTarget();
  }
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  gfx->setTextColor(ink);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_CATCH_TITLE)) * 9, 32);
  gfx->print(T(S_CATCH_TITLE));
  char score[16], rec[16];
  snprintf(score, sizeof(score), T(S_SCORE_FMT), gameScore);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.catchHi);
  gfx->setTextSize(2);
  gfx->setCursor(50, 78);
  gfx->print(score);
  gfx->setCursor(294, 78);
  gfx->print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }
  const char *const *icon = catchIcon == 0 ? SPR_ICON_FOOD : (catchIcon == 1 ? SPR_ICON_BERRY_B : SPR_ICON_BERRY_G);
  gfx->fillCircle(catchX, catchY, 34, UI_WHITE);
  gfx->drawCircle(catchX, catchY, 36, UI_BAR_WARN);
  drawMap(icon, 16, catchX - 24, catchY - 24, 3, false);
  int bw = 280;
  int fw = (int)((uint32_t)bw * (catchUntil - now) / 20000);
  if (fw < 0) fw = 0;
  gfx->fillRoundRect(CX - bw / 2, 362, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 362, fw, 16, 5, UI_BAR_OK);
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 220) gfx->drawCircle((int)hitX, (int)hitY, 42 + ht / 8, UI_BAR_WARN);
  gfx->flush();
}

void stepMemoGame() {
  uint32_t now = millis();
  if (memoFailUntil) {
    if (now >= memoFailUntil) {
      memoFailUntil = 0;
      memoHintPad = -1;
      finishMemoGame();
    }
    return;
  }
  if (!memoShowing || now < memoNextAt) return;
  if (memoActivePad >= 0) {
    memoActivePad = -1;
    memoShow++;
    if (memoShow >= memoLen) {
      memoShowing = false;
      memoInput = 0;
      memoTurnUntil = now + 520;
    } else {
      memoNextAt = now + 150;
    }
    return;
  }
  memoActivePad = memoSeq[memoShow];
  memoPadSound((uint8_t)memoActivePad);
  memoNextAt = now + 480;
}

void renderMemoGame() {
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.memoHi, S_DEF_GAIN_FMT);
    return;
  }
  stepMemoGame();
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  char roundBuf[18], rec[16];
  snprintf(roundBuf, sizeof(roundBuf), T(S_ROUND_FMT), memoRounds + 1);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.memoHi);
  gfx->setTextColor(ink);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_GAME_MEMO)) * 9, 34);
  gfx->print(T(S_GAME_MEMO));
  gfx->setTextSize(2);
  gfx->setCursor(60, 82);
  gfx->print(roundBuf);
  gfx->setCursor(310, 82);
  gfx->print(rec);
  const int16_t px[4] = { 142, 324, 142, 324 };
  const int16_t py[4] = { 164, 164, 318, 318 };
  const uint16_t col[4] = { UI_BAR_BAD, UI_BAR_WARN, 0x4C98, UI_BAR_OK };
  int active = memoShowing ? memoActivePad : (memoFailUntil ? memoHintPad : -1);
  for (int i = 0; i < 4; i++) {
    uint16_t fill = i == active ? lerp565(col[i], UI_WHITE, 5, 8) : col[i];
    gfx->fillCircle(px[i], py[i], 48, fill);
    gfx->drawCircle(px[i], py[i], 52, ink);
    if (i == active) {
      int pulse = 56 + (int)((millis() / 70) % 5);
      gfx->drawCircle(px[i], py[i], pulse, col[i]);
    }
    if (i == memoFlashPad && millis() < memoFlashUntil) {
      gfx->drawCircle(px[i], py[i], 60, memoFlashGood ? UI_BAR_OK : UI_BAR_BAD);
      gfx->drawCircle(px[i], py[i], 64, memoFlashGood ? UI_BAR_OK : UI_BAR_BAD);
    }
  }
  char phase[28];
  if (memoFailUntil) snprintf(phase, sizeof(phase), "%s", T(S_MEMO_WRONG));
  else if (memoShowing) snprintf(phase, sizeof(phase), "%s", T(S_MEMO_WATCH));
  else snprintf(phase, sizeof(phase), T(S_MEMO_TURN_FMT), memoInput + 1, memoLen);
  gfx->setTextColor(memoFailUntil ? UI_BAR_BAD : (memoShowing ? UI_BAR_WARN : UI_BAR_OK));
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(phase) * 6, 112);
  gfx->print(phase);
  gfx->flush();
}

void renderCleanGame() {
  uint32_t now = millis();
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.cleanHi, S_HYG_GAIN_FMT);
    return;
  }
  if (now >= cleanUntil || gameMisses >= 3) {
    finishCleanGame();
    return;
  }
  if (now >= cleanSpawnAt) {
    if (cleanActive < 4) spawnCleanSpot();
    cleanSpawnAt = now + 720 - (gameScore > 12 ? 260 : gameScore * 20);
  }
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  gfx->setTextColor(ink);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_CLEAN_TITLE)) * 9, 32);
  gfx->print(T(S_CLEAN_TITLE));
  char score[16], rec[16];
  snprintf(score, sizeof(score), T(S_SCORE_FMT), gameScore);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.cleanHi);
  gfx->setTextSize(2);
  gfx->setCursor(50, 78);
  gfx->print(score);
  gfx->setCursor(294, 78);
  gfx->print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }
  for (uint8_t i = 0; i < 4; i++) {
    if (!cleanAlive[i]) continue;
    gfx->fillCircle(cleanX[i], cleanY[i], 26, C565(0x8a, 0x66, 0x45));
    gfx->drawCircle(cleanX[i], cleanY[i], 28, UI_INK);
    gfx->fillCircle(cleanX[i] - 8, cleanY[i] - 8, 5, C565(0x62, 0x45, 0x2e));
    gfx->fillCircle(cleanX[i] + 10, cleanY[i] + 4, 6, C565(0x62, 0x45, 0x2e));
  }
  int bw = 280;
  int fw = (int)((uint32_t)bw * (cleanUntil - now) / 18000);
  if (fw < 0) fw = 0;
  gfx->fillRoundRect(CX - bw / 2, 362, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 362, fw, 16, 5, UI_BAR_OK);
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 220) gfx->drawCircle((int)hitX, (int)hitY, 42 + ht / 8, UI_BAR_OK);
  gfx->flush();
}

void renderTypeGame() {
  uint32_t now = millis();
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.typeHi, S_ATK_GAIN_FMT);
    return;
  }
  if (now >= typeUntil) {
    if (++gameMisses >= 3) {
      finishTypeGame();
      return;
    }
    sfxPlay(SFX_MINIGAME_BAD);
    nextTypeQuestion();
  }
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  gfx->setTextColor(ink);
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_TYPE_TITLE)) * 9, 32);
  gfx->print(T(S_TYPE_TITLE));
  char score[16], rec[16];
  snprintf(score, sizeof(score), T(S_SCORE_FMT), gameScore);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.typeHi);
  gfx->setTextSize(2);
  gfx->setCursor(50, 78);
  gfx->print(score);
  gfx->setCursor(294, 78);
  gfx->print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }

  const char *enemy = battleTypeName(typeEnemy);
  gfx->fillRoundRect(118, 126, 230, 54, 14, lerp565(battleTypeColor(typeEnemy), uiPanel(), 4, 8));
  gfx->drawRoundRect(118, 126, 230, 54, 14, ink);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(enemy) * 9, 143);
  gfx->print(enemy);

  for (int i = 0; i < 3; i++) {
    int bx = 88;
    int by = 210 + i * 60;
    const char *label = battleTypeName(typeChoice[i]);
    gfx->fillRoundRect(bx, by, 290, 48, 12, lerp565(battleTypeColor(typeChoice[i]), uiPanel(), 5, 8));
    gfx->drawRoundRect(bx, by, 290, 48, 12, ink);
    gfx->setTextColor(uiInk());
    gfx->setTextSize(2);
    gfx->setCursor(bx + (290 - (int)strlen(label) * 12) / 2, by + 17);
    gfx->print(label);
  }
  int bw = 280;
  int fw = (int)((uint32_t)bw * (typeUntil - now) / 4200);
  if (fw < 0) fw = 0;
  gfx->fillRoundRect(CX - bw / 2, 392, bw, 14, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 392, fw, 14, 5, UI_BAR_OK);
  gfx->flush();
}

void drawRunnerCreature(int x, int y) {
  const uint16_t body = C565(0x35, 0x42, 0x5d);
  const uint16_t light = C565(0x62, 0xd6, 0xb3);
  const uint16_t ink = C565(0x12, 0x18, 0x29);
  gfx->fillRect(x + 7, y + 5, 20, 17, body);
  gfx->fillRect(x + 17, y, 15, 13, body);
  gfx->fillRect(x + 1, y + 13, 12, 6, body);
  gfx->fillRect(x + 9, y + 20, 6, 9, body);
  gfx->fillRect(x + 22, y + 20, 6, 9, body);
  gfx->fillRect(x + 25, y + 4, 3, 3, light);
  gfx->fillRect(x + 28, y + 10, 4, 3, ink);
}

void renderRunnerGame() {
  const int groundY = 344;
  const int runnerX = 108;
  uint32_t now = millis();
  uint32_t elapsed = now - runnerLastFrameAt;
  if (elapsed > 120) elapsed = 120;
  runnerLastFrameAt = now;
  float step = elapsed / 16.0f;

  if (!gameOverUntil) {
    runnerVY += 0.72f * step;
    runnerY += runnerVY * step;
    if (runnerY >= 315) {
      runnerY = 315;
      runnerVY = 0;
      runnerGrounded = true;
    }
    runnerObstacleX -= (4.2f + (gameScore > 20 ? 3.0f : gameScore * 0.15f)) * step;
    if (runnerObstacleX < -28) {
      runnerObstacleX = 470 + random(70, 170);
      if (gameScore < 250) gameScore++;
      sfxPlay(SFX_MINIGAME_OK);
    }
    int ox = (int)runnerObstacleX;
    if (runnerX + 29 > ox + 3 && runnerX + 4 < ox + 23 && (int)runnerY + 29 > groundY - 35) {
      finishRunnerGame();
    }
  }

  uint16_t skyTop = C565(0x75, 0xc9, 0xef);
  uint16_t skyMid = C565(0xae, 0xe1, 0xf3);
  uint16_t skyLow = C565(0xe8, 0xf4, 0xe8);
  uint16_t cloud = C565(0xf8, 0xfc, 0xff);
  uint16_t grass = C565(0x68, 0xc6, 0x58);
  uint16_t grassDark = C565(0x3e, 0x91, 0x45);
  uint16_t dirt = C565(0xa8, 0x72, 0x47);
  uint16_t ink = C565(0x16, 0x20, 0x35);
  static const char *const runTitle[LANG_COUNT] = { "CARRERA", "RUN", "COURSE", "LAUF", "CORSA", "CORRIDA" };
  static const char *const jumpHint[LANG_COUNT] = { "TOCA PARA SALTAR", "TOUCH TO JUMP", "TOUCHE POUR SAUTER", "TIPPE ZUM SPRUNG", "TOCCA PER SALTARE", "TOCA PARA SALTAR" };
  static const char *const agilityWord[LANG_COUNT] = { "AGILIDAD", "AGILITY", "AGILITE", "BEWEGLICHKEIT", "AGILITA", "AGILIDADE" };
  static const char *const finishTitle[LANG_COUNT] = { "CARRERA TERMINADA", "RUN COMPLETE", "COURSE TERMINEE", "LAUF BEENDET", "CORSA FINITA", "CORRIDA TERMINADA" };
  static const char *const tapClose[LANG_COUNT] = { "TOCA PARA CERRAR", "TOUCH TO CLOSE", "TOUCHE POUR FERMER", "TIPPE ZUM SCHLIESSEN", "TOCCA PER CHIUDERE", "TOCA PARA FECHAR" };
  uint8_t uiLang = gLang < LANG_COUNT ? gLang : LANG_EN;
  gfx->fillRect(0, 0, 466, 120, skyTop);
  gfx->fillRect(0, 120, 466, 120, skyMid);
  gfx->fillRect(0, 240, 466, groundY - 240, skyLow);
  // Nuages pixel-art et collines en couches : aucun grand aplat vide.
  gfx->fillRect(38, 92, 88, 12, cloud); gfx->fillRect(54, 82, 54, 10, cloud);
  gfx->fillRect(316, 132, 104, 12, cloud); gfx->fillRect(337, 120, 60, 12, cloud);
  gfx->fillTriangle(0, groundY, 112, 244, 226, groundY, C565(0x87, 0xbe, 0x73));
  gfx->fillTriangle(166, groundY, 315, 230, 466, groundY, C565(0x72, 0xac, 0x69));
  gfx->fillRect(0, groundY, 466, 10, grass);
  gfx->fillRect(0, groundY + 10, 466, 112, dirt);
  for (int x = 0; x < 466; x += 16) gfx->fillRect(x, groundY + ((x / 16) & 1 ? 3 : 0), 8, 4, grassDark);
  for (int x = -20; x < 486; x += 34) gfx->drawLine(x, groundY + 31, x + 18, groundY + 43, C565(0x80, 0x55, 0x38));
  drawRunnerCreature(runnerX, (int)runnerY);
  int ox = (int)runnerObstacleX;
  gfx->fillRect(ox + 7, groundY - 35, 14, 35, C565(0x31, 0x9b, 0x58));
  gfx->fillRect(ox, groundY - 24, 9, 8, C565(0x31, 0x9b, 0x58));
  gfx->fillRect(ox + 19, groundY - 18, 9, 8, C565(0x31, 0x9b, 0x58));

  // HUD compact à double bordure : le score reste lisible sur tous les ciels.
  gfx->fillRoundRect(69, 21, 156, 52, 16, C565(0x34, 0x45, 0x66));
  gfx->fillRoundRect(241, 21, 156, 52, 16, C565(0x34, 0x45, 0x66));
  gfx->fillRoundRect(72, 24, 150, 46, 14, ink);
  gfx->fillRoundRect(244, 24, 150, 46, 14, ink);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(2);
  gfx->setCursor(147 - strlen(runTitle[uiLang]) * 6, 39);
  gfx->print(runTitle[uiLang]);
  char scoreText[18];
  snprintf(scoreText, sizeof(scoreText), T(S_SCORE_FMT), gameScore);
  gfx->setCursor(319 - strlen(scoreText) * 6, 39);
  gfx->print(scoreText);

  if (gameOverUntil) {
    if (now > gameOverUntil) { gameOpen = false; return; }
    const uint16_t panel = C565(0x12, 0x1b, 0x31);
    const uint16_t panelEdge = C565(0x55, 0xe0, 0xd0);
    const uint16_t gold = C565(0xff, 0xd1, 0x66);
    gfx->fillRoundRect(76, 139, 314, 214, 22, C565(0x2d, 0x3d, 0x5f));
    gfx->fillRoundRect(80, 135, 306, 214, 22, panel);
    gfx->drawRoundRect(80, 135, 306, 214, 22, panelEdge);
    gfx->fillRoundRect(105, 151, 256, 8, 4, panelEdge);
    gfx->setTextColor(UI_WHITE);
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(finishTitle[uiLang]) * 6, 171);
    gfx->print(finishTitle[uiLang]);
    gfx->setTextColor(gold);
    gfx->setTextSize(3);
    gfx->setCursor(CX - strlen(scoreText) * 9, 207);
    gfx->print(scoreText);
    char recordText[24];
    gfx->setTextSize(2);
    if (gameNewHi && gameScore > 0) {
      gfx->setTextColor(gold);
      gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 247);
      gfx->print(T(S_NEW_RECORD));
    } else {
      snprintf(recordText, sizeof(recordText), T(S_RECORD_FMT), pet.gameHi);
      gfx->setTextColor(C565(0xb8, 0xc6, 0xe5));
      gfx->setCursor(CX - strlen(recordText) * 6, 247);
      gfx->print(recordText);
    }
    char gainText[40];
    snprintf(gainText, sizeof(gainText), "+%u %s", gameGain, agilityWord[uiLang]);
    gfx->setTextColor(panelEdge);
    gfx->setCursor(CX - strlen(gainText) * 6, 277);
    gfx->print(gainText);
    gfx->setTextColor(C565(0xb8, 0xc6, 0xe5));
    gfx->setTextSize(1);
    gfx->setCursor(CX - strlen(tapClose[uiLang]) * 3, 320);
    gfx->print(tapClose[uiLang]);
  } else {
    gfx->setTextSize(2);
    gfx->fillRoundRect(108, 394, 250, 38, 12, C565(0xff, 0xf3, 0xc7));
    gfx->setTextColor(ink);
    gfx->setCursor(CX - strlen(jumpHint[uiLang]) * 6, 405);
    gfx->print(jumpHint[uiLang]);
  }
  gfx->flush();
}

void renderGame() {
  // sin fillScreen(NEGRO): drawGameScene cubre los 466x466 completos. Si el
  // DMA del flush anterior aun lee el buffer, vera contenido valido (no negro
  // a medio pintar), que era el parpadeo a 25 fps.
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;

  if (gameMode == 5) {
    renderRunnerGame();
    return;
  }

  if (gameMode == 1) {
    renderCatchGame();
    return;
  }
  if (gameMode == 2) {
    renderMemoGame();
    return;
  }
  if (gameMode == 3) {
    renderCleanGame();
    return;
  }
  if (gameMode == 4) {
    renderTypeGame();
    return;
  }

  if (gameOverUntil) {
    drawGameScene();
    if (millis() > gameOverUntil) {
      gameOpen = false;
      return;
    }
    char buf[22];
    snprintf(buf, sizeof(buf), T(S_SCORE_FMT), gameScore);
    gfx->setTextColor(ink);
    gfx->setTextSize(4);
    gfx->setCursor(CX - strlen(buf) * 12, 160);
    gfx->print(buf);
    gfx->setTextSize(2);
    if (gameNewHi && gameScore > 0) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 214);
      gfx->print(T(S_NEW_RECORD));
    } else {
      char rec[20];
      snprintf(rec, sizeof(rec), T(S_RECORD_FMT), pet.gameHi);
      gfx->setTextColor(ink);
      gfx->setCursor(CX - strlen(rec) * 6, 214);
      gfx->print(rec);
    }
    const char *msg = gameScore >= 10 ? T(S_GREAT_JOY) : T(S_PLUS_JOY);
    gfx->setTextColor(ink);
    gfx->setCursor(CX - strlen(msg) * 6, 250);
    gfx->print(msg);
    gfx->flush();
    return;
  }

  drawGameScene();
  stepGame();

  // marcador, record y vidas
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", gameScore);
  gfx->setTextColor(ink);
  gfx->setTextSize(4);
  gfx->setCursor(CX - strlen(buf) * 12, 30);
  gfx->print(buf);
  char rec[12];
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.gameHi);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(rec) * 6, 76);
  gfx->print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }

  if (pmd.loaded) {
    uint8_t act = (ballX > gamePetX + 4) ? PMD_WALKR : (ballX < gamePetX - 4) ? PMD_WALKL : PMD_IDLE;
    if (!pmd.has(act)) act = PMD_IDLE;
    drawPmdAct(act, (int)gamePetX, 394, millis(), true, false, 3);
  } else if (mon.loaded) {
    int s = (mon.h * 2 > 130) ? 1 : 2;
    int w = mon.w * s, h = mon.h * s;
    uint16_t fm = mon.frameMs ? mon.frameMs : 100;
    uint16_t fi = (millis() / fm) % mon.frames;
    const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
    int px = (int)gamePetX - w / 2, py = 394 - h;
    for (int r = 0; r < mon.h; r++)
      for (int c = 0; c < mon.w; c++) {
        uint8_t idx = fr[r * mon.w + c];
        if (idx == 0xFF) continue;
        gfx->fillRect(px + c * s, py + r * s, s, s, mon.pal[idx]);
      }
  }

  // anillo de impacto que se expande y desvanece (feedback suave del golpe)
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 260) {
    int rad = 22 + (int)(ht / 6);
    gfx->drawCircle((int)hitX, (int)hitY, rad, C565(0xff, 0xe7, 0x9f));
    gfx->drawCircle((int)hitX, (int)hitY, rad - 2, C565(0xff, 0xd9, 0x8a));
  }

  // la pokeball
  drawMap(SPR_ICON_PLAY, 16, (int)ballX - 24, (int)ballY - 24, 3, false);

  gfx->flush();
}

// ---------- combate salvaje manual ----------

uint16_t battleHpFor(const BattleStats &stats) {
  return stats.hp ? stats.hp : (uint16_t)(30 + stats.level * 5 + stats.def);
}

BattleStats petBattleStats() {
  BattleStats stats = {};
  stats.level = pet.level();
  stats.atk = pet.atkStat();
  stats.def = pet.defStat();
  stats.spe = pet.speStat();
  stats.hp = 0;
  if (!pet.isEgg() && pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT) {
    stats.type1 = DEX_TBL[pet.speciesId].type1;
    stats.type2 = DEX_TBL[pet.speciesId].type2;
    stats.baseHp = DEX_TBL[pet.speciesId].bHp;
  }
  return stats;
}

// Entrainement moyen (0..100) : les adversaires en tiennent compte.
uint8_t petTraining() {
  return (uint8_t)(((uint16_t)pet.trAtk + pet.trDef + pet.trSpe) / 3);
}

void scheduleNextWild(uint32_t now) {
  nextWildEligible = now + WILD_COOLDOWN_MS;
}

bool mainScreenReadyForWild() {
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony) return false;
  if (battleOpen || biomeSelectOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (feedMenuUntil || choiceKind || bathUntil || petEventUntil) return false;
  if (pet.evolving() || pet.wantEvolveButton()) return false;
  return true;
}

void maybeOfferWildEncounter(uint32_t now) {
  if (nextWildEligible == 0) {
    scheduleNextWild(now);
    return;
  }
  if (wildPromptUntil) return;
  if (now - lastWildCheck < WILD_CHECK_MS) return;
  lastWildCheck = now;
  if (now < nextWildEligible) return;
  if (!mainScreenReadyForWild()) return;
  int16_t cand = pickWildSpecies((uint32_t)random(0x7FFFFFFF));
  uint8_t phase = currentDayPhase();
  uint8_t chance = (phase == 3) ? 4 : (phase == 0 ? 7 : 8);
  if (phase == 3 && cand >= 1 && cand <= DEX_COUNT) {
    const DexEntry &d = DEX_TBL[cand];
    if (d.type1 == TYPE_GHOST || d.type2 == TYPE_GHOST ||
        d.type1 == TYPE_POISON || d.type2 == TYPE_POISON) chance = 8;
  }
  if ((uint8_t)random(100) >= chance) return;

  wildPromptDex = cand;
  wildPromptLevel = wildLevelFor(pet.level(), (uint8_t)random(100));
  wildPromptUntil = now + WILD_PROMPT_MS;
  scheduleNextWild(now);
  sfxPlay(SFX_MENU);
}

void scheduleNextPetEvent(uint32_t now) {
  nextPetEventEligible = now + PET_EVENT_COOLDOWN_MS;
}

bool mainScreenReadyForPetEvent() {
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony) return false;
  if (battleOpen || biomeSelectOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (feedMenuUntil || choiceKind || bathUntil || wildPromptUntil) return false;
  if (pet.evolving() || pet.wantEvolveButton()) return false;
  return true;
}

void maybeOfferPetEvent(uint32_t now) {
  if (nextPetEventEligible == 0) {
    scheduleNextPetEvent(now);
    return;
  }
  if (petEventUntil) {
    if (now > petEventUntil) petEventUntil = 0;
    return;
  }
  if (now - lastPetEventCheck < PET_EVENT_CHECK_MS) return;
  lastPetEventCheck = now;
  if (now < nextPetEventEligible) return;
  if (!mainScreenReadyForPetEvent()) return;
  uint8_t phase = currentDayPhase();
  uint8_t chance = (phase == 0) ? 14 : (phase == 3 ? 8 : 10);
  if ((uint8_t)random(100) >= chance) return;

  petEventType = (uint8_t)random(3);
  petEventUntil = now + PET_EVENT_PROMPT_MS;
  scheduleNextPetEvent(now);
  sfxPlay(SFX_EVENT_SPARKLE);
}

bool inPetEventHit(int16_t x, int16_t y) {
  int16_t ex = 366, ey = 286;
  int dx = x - ex, dy = y - ey;
  return dx * dx + dy * dy <= 44 * 44;
}

void acceptPetEvent() {
  uint8_t type = petEventType;
  petEventUntil = 0;
  scheduleNextPetEvent(millis());
  if (!pet.applyPetEvent(type)) return;
  StrId msg = S_EVENT_FOUND;
  if (type == PET_EVENT_HEART) msg = S_EVENT_PET;
  else if (type == PET_EVENT_SPARKLE) msg = S_EVENT_LUCKY;
  snprintf(petEventMsg, sizeof(petEventMsg), "%s", T(msg));
  petEventFeedbackUntil = millis() + 1800;
  sfxPlay(type == PET_EVENT_BERRY ? SFX_EAT : (type == PET_EVENT_SPARKLE ? SFX_EVENT_SPARKLE : SFX_HEART));
}

void closeBattle() {
  bool returnToArena = battleArena;
  battleOpen = false;
  battleResolved = false;
  battleAttackMenuUntil = 0;
  battleCatchOffered = false;
  battleCatchTried = false;
  battleBallPicker = battleMasterConfirm = false;
  battleBallUsed = 0;
  battleCatchDone = false;
  battleCatchSuccess = false;
  battleRespectCatch = false;
  battleCatchChance = 0;
  battleCatchAnimPhase = 0;
  battleCatchAnimStart = 0;
  battleArena = false;
  battleArenaBadgeWon = false;
  battleEnvironmentBiome = -1;
  wildPmd.unload();
  if (returnToArena) {
    cardOpen = true;
    cardPage = 3;
    cardDirty = true;
  }
  markUiDirty();
  lockTouchBrief();
}

void startBattleWith(int16_t forcedDex, uint8_t forcedLevel, int8_t forcedShiny) {
  if (!canStartWildBattle(pet.isEgg(), pet.sleeping, pet.ceremony)) return;
  wildPromptUntil = 0;
  biomeSelectOpen = false;
  biomeSearchUntil = 0;
  if (!biomeBattlePending) battleEnvironmentBiome = -1;
  biomeBattlePending = false;
  battleArena = false;
  battleArenaBadgeWon = false;
  scheduleNextWild(millis());
  if (forcedDex >= 1 && forcedDex <= DEX_COUNT) {
    battleDex = forcedDex;
    battleLevel = forcedLevel ? forcedLevel : wildLevelFor(pet.level(), (uint8_t)random(100));
  } else {
    uint32_t speciesRoll = (uint32_t)random(0x7FFFFFFF);
    uint8_t levelRoll = random(100);
    battleDex = pickWildSpecies(speciesRoll);
    battleLevel = wildLevelFor(pet.level(), levelRoll);
  }
  battlePlayer = petBattleStats();
  battleEnemy = wildBattleStats(battleDex, battleLevel);
  trainOpponent(battleEnemy, petTraining(), 0);
  battlePlayerSex=(uint8_t)((pet.geneAtk+pet.geneDef+pet.geneSpe)&1);
  battleEnemySex=(uint8_t)random(2);
  battleEnemyShiny=(forcedShiny >= 0) ? (forcedShiny != 0) : (random(128)==0);
  if(battleEnemyShiny) pet.noteShinySeen(battleDex);
  battleShinyFxUntil=battleEnemyShiny ? millis()+1800 : 0;
  battleEnemy.hp = 0;
  battleResult = {};
  battleRun = beginBattleRuntime(battlePlayer, battleEnemy, battleTierFor(battleLevel, false));
  battleTurn = {};
  battleReward = {};
  battleMsg[0] = 0;
  battleAttackMenuUntil = 0;
  battleLowHpWarned = false;
  battleCatchOffered = false;
  battleCatchTried = false;
  battleCatchDone = false;
  battleCatchSuccess = false;
  battleRespectCatch = false;
  battleCatchChance = 0;
  battleCatchAnimPhase = 0;
  battleCatchAnimStart = 0;
  battleResolved = false;
  battleOpen = true;
  battleDirty = true;
  wildPmd.unload();
  wildPmd.load(battleDex, battleEnemyShiny);
  sfxPlay(battleEnemyShiny ? SFX_EVENT_SPARKLE : SFX_TAP);
  speciesChirpPlay(battleDex);
}

void startBattle() {
  if (!canStartWildBattle(pet.isEgg(), pet.sleeping, pet.ceremony)) return;
  biomeSelectOpen = true;
  biomeSearchUntil = 0;
  biomeSearchDex = 0;
  biomeDirty = true;
  markUiDirty();
  sfxPlay(SFX_MENU);
}

void startArenaBattle(uint8_t region, uint8_t index) {
  if (index >= 8) return;
  if (region > 1 || (!testArenasAvailable() && region == 1 && kantoBadgeCount() < 8)) return;
  uint8_t requiredLevel = region ? JOHTO_REQUIRED_LEVEL[index] : KANTO_REQUIRED_LEVEL[index];
  uint8_t requiredCaught = region ? JOHTO_REQUIRED_CAUGHT[index] : KANTO_REQUIRED_CAUGHT[index];
  uint8_t caught = region ? johtoCaughtCount() : kantoCaughtCount();
  if (!testArenasAvailable() && (pet.level() < requiredLevel || caught < requiredCaught)) {
    sfxPlay(SFX_DENY);
    return;
  }
  startBattleWith(region ? JOHTO_LEADER_DEX[index] : KANTO_LEADER_DEX[index],
                  region ? JOHTO_LEADER_LEVEL[index] : KANTO_LEADER_LEVEL[index], 0);
  if (!battleOpen) return;
  battleEnemy = wildBattleStats(battleDex, battleLevel);
  trainOpponent(battleEnemy, petTraining(), region * 8 + index);
  battleRun = beginBattleRuntime(battlePlayer, battleEnemy, BATTLE_TIER_ARENA);
  battleArena = true;
  battleArenaIndex = index;
  battleArenaRegion = region;
  battleArenaBadgeWon = false;
}

void finishBattle() {
  if (battleResolved) return;
  battleResolved = true;
  battleDirty = true;
  if (battleTurn.playerWon) {
    bool closeWin = battleRun.playerHp <= battleRun.playerMaxHp / 3;
    battleReward = pet.applyBattleWin(battleDex, closeWin);
    battleCatchOffered = !battleArena;
    battleRespectCatch = false;
    battleCatchChance = pet.catchChanceForWild(battleDex, battleLevel, battlePlayer.level, closeWin);
    if (battleArena) {
      if (battleArenaRegion) pet.awardJohtoBadge(battleArenaIndex);
      else pet.awardKantoBadge(battleArenaIndex);
      battleArenaBadgeWon = true;
      battleCatchChance = 0;
    }
    sfxPlay(SFX_BATTLE_WIN);
  } else {
    battleReward = {};
    pet.applyBattleLoss();
    bool closeLoss = battleRun.enemyHp > 0 && battleRun.enemyHp * 100UL <= battleRun.enemyMaxHp * 30UL;
    battleCatchChance = closeLoss ? pet.respectCatchChanceForWild(battleDex, battleLevel, battlePlayer.level) : 0;
    battleCatchOffered = !battleArena && battleCatchChance > 0;
    battleRespectCatch = battleCatchOffered;
    sfxPlay(SFX_BATTLE_LOSS);
  }
}

void performBattleAction(BattleAction action) {
  if (battleResolved) return;
  battleDirty = true;
  battleAttackMenuUntil = 0;
  battleLastAction = action;
  battleTurn = stepBattle(battleRun, action, (uint8_t)random(100));
  if (battleTurn.restFailed) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_NO_REST));
  } else if (battleTurn.counterReady) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_COUNTER_READY));
  } else if (battleTurn.playerRested) {
    char healMsg[18];
    snprintf(healMsg, sizeof(healMsg), T(S_RESTED_FMT), battleTurn.playerHeal);
    snprintf(battleMsg, sizeof(battleMsg), "%s %s", healMsg, T(S_GUARD));
  } else if (battleTurn.playerDamage > 0 && battleTurn.enemyDid == ENEMY_GUARD) {
    snprintf(battleMsg, sizeof(battleMsg), "%s %u",
             battleTurn.guardPierced ? tr6("Guardia rota!","Guard broken!","Garde brisee !","Deckung weg!","Guardia rotta!","Guarda quebrada!")
                                     : tr6("Bloqueado:","Blocked:","Bloque :","Geblockt:","Bloccato:","Bloqueado:"),
             battleTurn.playerDamage);
  } else if (battleTurn.playerDamage > 0) {
    if (battleTurn.playerTypePct > 100) snprintf(battleMsg, sizeof(battleMsg), "%s %u", T(S_EFFECTIVE), battleTurn.playerDamage);
    else if (battleTurn.playerTypePct < 100) snprintf(battleMsg, sizeof(battleMsg), "%s %u", T(S_NOT_EFFECTIVE), battleTurn.playerDamage);
    else snprintf(battleMsg, sizeof(battleMsg), T(S_HIT_FMT), battleTurn.playerDamage);
  } else if (battleTurn.enemyDodged) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_ENEMY_DODGED));
  } else if (battleTurn.playerDodged) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_DODGED));
  } else if (action == BATTLE_DODGE && battleTurn.enemyDamage == 0) {
    snprintf(battleMsg, sizeof(battleMsg), "%s", tr6("Nada que esquivar","Nothing to dodge","Rien a esquiver","Kein Angriff","Niente da schivare","Nada a esquivar"));
  } else {
    snprintf(battleMsg, sizeof(battleMsg), T(S_MISSED));
  }
  if (battleTurn.battleEnded) {
    finishBattle();
    return;
  }
  if (!battleLowHpWarned && battleRun.playerHp > 0 && battleRun.playerHp <= battleRun.playerMaxHp * 3 / 10) {
    battleLowHpWarned = true;
    sfxPlay(SFX_LOW_HP);
  }
  if (battleTurn.restFailed) sfxPlay(SFX_DENY);
  else if (battleTurn.counterReady) sfxPlay(SFX_COUNTER);
  else if (battleTurn.playerRested) sfxPlay(SFX_REST);
  else if (action == BATTLE_ATTACK_QUICK) sfxPlay(SFX_ATTACK_QUICK);
  else if (action == BATTLE_ATTACK_HEAVY) sfxPlay(SFX_ATTACK_HEAVY);
  else if (battleTurn.playerDamage > 0 && battleTurn.playerTypePct > 100) sfxPlay(SFX_EFFECTIVE);
  else if (battleTurn.playerDamage > 0 && battleTurn.playerTypePct < 100) sfxPlay(SFX_WEAK_HIT);
  else if (battleTurn.enemyDamage > 0) sfxPlay(SFX_ENEMY_HIT);
  else sfxPlay(battleTurn.playerDamage > 0 ? SFX_PLAY : SFX_TAP);
}

void battleTap(int16_t x, int16_t y) {
  if (battleResolved) {
    if (battleCatchAnimPhase == 1 || battleCatchAnimPhase == 2) return;
    if (battleCatchOffered && !battleCatchDone) {
      if (battleBallPicker) {
        if (y>=342 && y<390) {
          if (battleMasterConfirm && x>=236 && x<365) launchCaptureBall(3);
          else if (x>=101 && x<230) {
            if (battleMasterConfirm) battleMasterConfirm=false;
            else battleBallPicker=false;
            battleDirty=true;
          }
          lockTouchBrief();
          return;
        }
        if (!battleMasterConfirm && x>=94 && x<=372 && y>=131 && y<323) {
          uint8_t ball=(y-131)/48;
          if (ball && !pet.captureBalls[ball-1]) { sfxPlay(SFX_DENY); return; }
          if (ball==3) { battleMasterConfirm=true; battleDirty=true; }
          else launchCaptureBall(ball);
          lockTouchBrief();
        }
        return;
      }
      if (x >= 76 && x <= 224 && y >= 392 && y <= 448) {
        if (pet.captureBalls[0] || pet.captureBalls[1] || pet.captureBalls[2]) battleBallPicker=true;
        else launchCaptureBall(0);
        battleDirty=true;
        lockTouchBrief();
        return;
      }
      if (x >= 242 && x <= 390 && y >= 392 && y <= 448) {
        battleCatchDone = true;
        battleCatchTried = false;
        battleDirty = true;
        sfxPlay(SFX_TAP);
        return;
      }
      return;
    }
    if (x >= 118 && x <= 348 && y >= 392 && y <= 454) closeBattle();
    return;
  }
  if (battleAttackMenuUntil) {
    // Toute la largeur de chaque cellule est tactile, y compris les petits
    // espaces visuels entre les boutons. C'est plus fiable au doigt.
    if (y >= 332 && y <= 426) {
      if (x >= 48 && x <= 179) { performBattleAction(BATTLE_ATTACK_QUICK); return; }
      if (x >= 180 && x <= 292) { performBattleAction(BATTLE_ATTACK); return; }
      if (x >= 293 && x <= 418) { performBattleAction(BATTLE_ATTACK_HEAVY); return; }
    }
    battleAttackMenuUntil=0;
    battleDirty=true;
    sfxPlay(SFX_TAP);
    return;
  }
  // Grandes zones tactiles en quatre quadrants. Elles dépassent légèrement
  // les rectangles visibles sans jamais se chevaucher.
  if (x >= 40 && x <= 232 && y >= 326 && y <= 381) {
    battleAttackMenuUntil = 1;
    battleDirty=true;
    sfxPlay(SFX_TAP);
  } else if (x >= 233 && x <= 426 && y >= 326 && y <= 381) {
    performBattleAction(BATTLE_DODGE);
  } else if (x >= 40 && x <= 232 && y >= 382 && y <= 452) {
    performBattleAction(BATTLE_REST);
  } else if (x >= 233 && x <= 426 && y >= 382 && y <= 452) {
    // Sortie neutre : finishBattle() n'est pas appele, donc aucun gain ni malus.
    sfxPlay(SFX_TAP);
    closeBattle();
  }
}

void launchCaptureBall(uint8_t ball) {
  battleBallPicker=battleMasterConfirm=false;
  battleBallUsed=ball;
  battleCatchTried=true;
  battleCatchSuccess=false;
  battleBallRoll=(uint8_t)random(100);
  battleCatchAnimPhase=1;
  battleCatchAnimStart=millis();
  battleDirty=true;
  sfxPlay(SFX_TAP);
}

void drawBattleHpBar(int x, int y, uint16_t cur, uint16_t maxHp, uint16_t color) {
  if (maxHp == 0) maxHp = 1;
  int w = 150;
  int fw = (int)((uint32_t)cur * w / maxHp);
  if (fw > w) fw = w;
  gfx->fillRoundRect(x, y, w, 14, 4, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(x, y, fw, 14, 4, color);
}

void battleRewardText(char *buf, size_t len) {
  if (battleReward.amount == 0) { buf[0] = 0; return; }
  StrId fmt = S_SPD_GAIN_FMT;
  if (battleReward.stat == BATTLE_REWARD_ATK) fmt = S_ATK_GAIN_FMT;
  else if (battleReward.stat == BATTLE_REWARD_DEF) fmt = S_DEF_GAIN_FMT;
  snprintf(buf, len, T(fmt), battleReward.amount);
}

void drawBattleButtonLabel(int x, int y, int w, const char *label) {
  int px = (int)strlen(label) * 12;
  if (px <= w - 8) {
    gfx->setTextSize(2);
    gfx->setCursor(x + (w - px) / 2, y);
    gfx->print(label);
  } else {
    gfx->setTextSize(1);
    gfx->setCursor(x + (w - (int)strlen(label) * 6) / 2, y + 3);
    gfx->print(label);
    gfx->setTextSize(2);
  }
}

const char *battleTypeName(uint8_t type) {
  static const char *const TYPE_NAMES[LANG_COUNT][19] = {
    { "", "NORMAL", "FUEGO", "AGUA", "ELEC", "PLANTA", "HIELO", "LUCHA", "VENENO", "TIERRA", "VUELO", "PSI", "BICHO", "ROCA", "FANT", "DRAGON", "SINIE", "ACERO", "HADA" },
    { "", "NORMAL", "FIRE", "WATER", "ELEC", "GRASS", "ICE", "FIGHT", "POISON", "GROUND", "FLY", "PSY", "BUG", "ROCK", "GHOST", "DRAGON", "DARK", "STEEL", "FAIRY" },
    { "", "NORMAL", "FEU", "EAU", "ELEC", "PLANTE", "GLACE", "COMBAT", "POISON", "SOL", "VOL", "PSY", "INSECT", "ROCHE", "SPECTRE", "DRAGON", "TENEBR", "ACIER", "FEE" },
    { "", "NORMAL", "FEUER", "WASSER", "ELEKTRO", "PFLANZE", "EIS", "KAMPF", "GIFT", "BODEN", "FLUG", "PSYCHO", "KAEFER", "GESTEIN", "GEIST", "DRACHE", "UNLICHT", "STAHL", "FEE" },
    { "", "NORMALE", "FUOCO", "ACQUA", "ELETTRO", "ERBA", "GHIACCIO", "LOTTA", "VELENO", "TERRA", "VOLANTE", "PSICO", "COLEOT", "ROCCIA", "SPETTRO", "DRAGO", "BUIO", "ACCIAIO", "FOLLETTO" },
    { "", "NORMAL", "FOGO", "AGUA", "ELETR", "PLANTA", "GELO", "LUTA", "VENENO", "TERRA", "VOO", "PSI", "INSETO", "PEDRA", "FANT", "DRAGAO", "SOMBRIO", "ACO", "FADA" },
  };
  if (type < 19) return TYPE_NAMES[gLang][type];
  switch (type) {
    case TYPE_NORMAL: return "NORMAL";
    case TYPE_FIRE: return "FIRE";
    case TYPE_WATER: return "WATER";
    case TYPE_ELECTRIC: return "ELEC";
    case TYPE_GRASS: return "GRASS";
    case TYPE_ICE: return "ICE";
    case TYPE_FIGHTING: return "FIGHT";
    case TYPE_POISON: return "POISON";
    case TYPE_GROUND: return "GROUND";
    case TYPE_FLYING: return "FLY";
    case TYPE_PSYCHIC: return "PSY";
    case TYPE_BUG: return "BUG";
    case TYPE_ROCK: return "ROCK";
    case TYPE_GHOST: return "GHOST";
    case TYPE_DRAGON: return "DRAGON";
    case TYPE_DARK: return "DARK";
    case TYPE_STEEL: return "STEEL";
    case TYPE_FAIRY: return "FAIRY";
  }
  return "";
}

uint16_t battleTypeColor(uint8_t type) {
  switch (type) {
    case TYPE_FIRE: return 0xEA87;
    case TYPE_WATER: return 0x4C98;
    case TYPE_ELECTRIC: return 0xBCA1;
    case TYPE_GRASS: return 0x3C49;
    case TYPE_ICE: return 0x5D99;
    case TYPE_FIGHTING: return 0xA2A5;
    case TYPE_POISON: return 0x8A73;
    case TYPE_GROUND: return 0xB447;
    case TYPE_FLYING: return 0x8D7F;
    case TYPE_PSYCHIC: return 0xD28F;
    case TYPE_BUG: return 0x7CC4;
    case TYPE_ROCK: return 0x9407;
    case TYPE_GHOST: return 0x6B33;
    case TYPE_DRAGON: return 0x5A5F;
    case TYPE_DARK: return 0x5ACB;
    case TYPE_STEEL: return 0xA534;
    case TYPE_FAIRY: return 0xF3B7;
    default: return 0x8C4D;
  }
}

void typeText(char *buf, size_t len, const DexEntry &d) {
  if (d.type2 == TYPE_NONE) snprintf(buf, len, "%s", battleTypeName(d.type1));
  else snprintf(buf, len, "%s %s", battleTypeName(d.type1), battleTypeName(d.type2));
}

int typeChipWidth(uint8_t type) {
  return (int)strlen(battleTypeName(type)) * 6 + 14;
}

void drawTypeChip(int x, int y, uint8_t type) {
  if (type == TYPE_NONE) return;
  const char *label = battleTypeName(type);
  int w = typeChipWidth(type);
  gfx->fillRoundRect(x, y, w, 16, 5, lerp565(battleTypeColor(type), uiPanel(), 5, 8));
  gfx->drawRoundRect(x, y, w, 16, 5, uiInk());
  gfx->setTextSize(1);
  gfx->setTextColor(uiInk());
  gfx->setCursor(x + 7, y + 5);
  gfx->print(label);
}

void drawTypeChips(int x, int y, const DexEntry &d, bool alignRight) {
  int w1 = typeChipWidth(d.type1);
  int w2 = d.type2 == TYPE_NONE ? 0 : typeChipWidth(d.type2);
  int total = w1 + (w2 ? 4 + w2 : 0);
  int sx = alignRight ? x - total : x;
  drawTypeChip(sx, y, d.type1);
  if (d.type2 != TYPE_NONE) drawTypeChip(sx + w1 + 4, y, d.type2);
  gfx->setTextSize(2);
}

void drawWildPrompt() {
  gfx->fillRoundRect(82, 156, 302, 178, 18, uiPanel());
  gfx->drawRoundRect(82, 156, 302, 178, 18, uiInk());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_WILD_Q)) * 9, 176);
  gfx->print(T(S_WILD_Q));
  char name[28];
  snprintf(name, sizeof(name), "%s Lv.%u", dexName(wildPromptDex), wildPromptLevel);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(name) * 6, 206);
  gfx->print(name);

  gfx->fillRoundRect(93, 226, 280, 44, 12, UI_BAR_BAD);
  gfx->fillRoundRect(93, 278, 280, 44, 12, UI_TRACK);
  gfx->setTextColor(UI_WHITE);
  gfx->setCursor(CX - strlen(T(S_FIGHT)) * 6, 240);
  gfx->print(T(S_FIGHT));
  gfx->setTextColor(uiContrastText(UI_TRACK));
  gfx->setCursor(CX - strlen(T(S_LATER)) * 6, 292);
  gfx->print(T(S_LATER));
}

void drawPetEvent() {
  uint32_t now = millis();
  if (petEventUntil && now > petEventUntil) petEventUntil = 0;
  if (!petEventUntil && (!petEventFeedbackUntil || now > petEventFeedbackUntil)) return;

  int16_t ex = 366, ey = 286;
  if (petEventUntil) {
    gfx->fillCircle(ex, ey, 32, UI_WHITE);
    gfx->drawCircle(ex, ey, 34, UI_BAR_WARN);
    if (petEventType == PET_EVENT_BERRY) {
      drawMap(SPR_ICON_BERRY_G, 16, ex - 24, ey - 24, 3, false);
    } else if (petEventType == PET_EVENT_HEART) {
      drawMap(SPR_HEART, 32, ex - 32, ey - 32, 2, false);
    } else {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setTextSize(4);
      gfx->setCursor(ex - 12, ey - 18);
      gfx->print("*");
      gfx->fillCircle(ex - 14, ey + 12, 4, UI_WHITE);
      gfx->fillCircle(ex + 16, ey + 10, 4, UI_WHITE);
    }
  }
  if (petEventFeedbackUntil && now <= petEventFeedbackUntil) {
    gfx->setTextColor(UI_BAR_WARN);
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(petEventMsg) * 6, 292);
    gfx->print(petEventMsg);
  }
}


// Hors combat (Boite, echange, arenes) l'image reste dans une case autour de
// target. En combat, `stage` pose le Pokemon sur sa plateforme (battle_stage.h).
uint8_t battleGroundStyleForDex(int16_t dex);
static int battleZoom(int16_t dex, int visibleW, int visibleH, int target) {
  // Demi-pas de zoom : pixels nets et reguliers.
  return max(256,(pokemonZoom(dex,visibleW,visibleH,target,target*115/100,target*110/100)+32)/128*128);
}
void drawBattlePmd(PmdMon &m, int16_t dex, int cx, int groundY, int target, bool playerSide, bool sil=false, const BattleStage *stage=nullptr) {
  const PmdAct &a=m.acts[PMD_IDLE];
  if (!a.frames) return;
  // En combat, une pose fixe garantit une silhouette et une taille strictement
  // stables. Les animations PMD continuent normalement sur l'accueil.
  uint8_t fi=0;
  const uint8_t *fr=a.data+(uint32_t)fi*a.w*a.h;
  int minC=a.w, maxC=-1, minR=a.h, maxR=-1;
  for (int r=0;r<a.h;r++) {
    for (int c=0;c<a.w;c++) {
      if (fr[r*a.w+c]==0xFF) continue;
      if (c<minC) minC=c;
      if (c>maxC) maxC=c;
      if (r<minR) minR=r;
      if (r>maxR) maxR=r;
    }
  }
  if (maxC<minC || maxR<minR) return;
  int visibleW=maxC-minC+1, visibleH=maxR-minR+1;
  if(stage) {
    drawOnStage(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,fr,a.w,{minC,minR,visibleW,visibleH},m.pal,dex,
                target*82/100,*stage,battleGroundStyleForDex(dex)==1,sil,INK_K);
    return;
  }
  int zoom=battleZoom(dex,visibleW,visibleH,target);
  drawSpriteZoom(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,fr,a.w,{minC,minR,visibleW,visibleH},m.pal,
                 cx-visibleW*zoom/512,groundY-visibleH*zoom/256,zoom,sil,INK_K);
}

// Vues de combat : le joueur de dos, l'adversaire tourne vers lui. Chargees au
// premier affichage, liberees des la fin du combat.
static PmdMon battleViews[2];
static int16_t battleViewKey[2]={0,0};      // espece, negative si Shiny
static uint8_t battleViewFrame[2]={0,0};
static void releaseBattleViews() {
  for(int i=0;i<2;i++) if(battleViewKey[i]) { battleViews[i].unload(); battleViewKey[i]=0; }
}
static bool battleViewsMoved(uint32_t now) {
  for(int i=0;i<2;i++) if(battleViews[i].loaded &&
    pmdFrameAt(battleViews[i].acts[i],now,true)!=battleViewFrame[i]) return true;
  return false;
}
static bool drawBattleView(int16_t dex, bool shiny, bool enemy, const BattleStage &stage) {
  const int side=enemy?1:0;
  const int16_t key=shiny?-dex:dex;
  PmdMon &view=battleViews[side];
  if(battleViewKey[side]!=key) { battleViewKey[side]=key; view.loadBattle(dex,shiny); }
  if(!view.loaded) return false;
  const PmdAct &a=view.acts[side];
  int minC=a.w, maxC=-1, minR=a.h, maxR=-1;
  for(int r=0;r<a.h;r++) for(int c=0;c<a.w;c++) if(a.data[r*a.w+c]!=0xFF) {
    minC=min(minC,c); maxC=max(maxC,c); minR=min(minR,r); maxR=max(maxR,r);
  }
  if(maxC<minC) return false;
  battleViewFrame[side]=pmdFrameAt(a,millis(),true);
  drawOnStage(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,a.data,a.w,{minC,minR,maxC-minC+1,maxR-minR+1},view.pal,
              dex,enemy?68:85,stage,battleGroundStyleForDex(dex)==1,false,INK_K,
              a.data+uint32_t(battleViewFrame[side])*a.w*a.h,a.h);
  return true;
}

void drawBattleThumb(const uint8_t *b,int16_t dex,int cx,int groundY,int target,bool playerSide,bool sil=false,const BattleStage *stage=nullptr) {
  uint8_t w=b[0],h=b[1],n=b[2];
  const uint8_t *pal=b+3;
  const uint8_t *data=pal+n*2;
  int minC=w,maxC=-1,minR=h,maxR=-1;
  for(int r=0;r<h;r++) for(int c=0;c<w;c++) if(data[r*w+c]!=0xFF) {
    minC=min(minC,c); maxC=max(maxC,c); minR=min(minR,r); maxR=max(maxR,r);
  }
  if(maxC<minC||maxR<minR) return;
  int visibleW=maxC-minC+1,visibleH=maxR-minR+1;
  uint16_t colors[256];
  memcpy(colors,pal,n*2);
  if(stage) {
    drawOnStage(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,data,w,{minC,minR,visibleW,visibleH},colors,dex,
                target*82/100,*stage,battleGroundStyleForDex(dex)==1,sil,INK_K);
    return;
  }
  int zoom=battleZoom(dex,visibleW,visibleH,target);
  drawSpriteZoom(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,data,w,{minC,minR,visibleW,visibleH},colors,
                 cx-visibleW*zoom/512,groundY-visibleH*zoom/256,zoom,sil,INK_K);
}

void drawBattleName(const char *name, uint8_t level, int x, int y, int maxW) {
  char line[28];
  snprintf(line,sizeof(line),"%s Lv.%u",name,(unsigned)level);
  int len=(int)strlen(line);
  uint8_t ts=(len*12<=maxW)?2:1;
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(ts);
  gfx->setCursor(x,y+(ts==1?3:0));
  gfx->print(line);
}

void drawBattleCaughtBall(int cx, int cy, int outW=27, int outH=29) {
  // Le meme sprite transparent sert au combat et au bouton de l'accueil.
  int left=cx-outW/2, top=cy-outH/2;
  for(int y=0;y<outH;y++) {
    int sy=(int)((uint32_t)y*BATTLE_BALL_H/outH);
    for(int x=0;x<outW;x++) {
      int sx=(int)((uint32_t)x*BATTLE_BALL_W/outW);
      uint16_t pos=(uint16_t)sy*BATTLE_BALL_W+sx;
      if(!(pgm_read_byte(&BATTLE_BALL_MASK[pos>>3])&(1<<(pos&7)))) continue;
      gfx->drawPixel(left+x,top+y,pgm_read_word(&BATTLE_BALL_PIXELS[pos]));
    }
  }
}

void drawBattleHpInfo(int x,int y,uint16_t cur,uint16_t maxHp,uint16_t color) {
  if (maxHp==0) maxHp=1;
  if (cur>maxHp) cur=maxHp;
  gfx->setTextColor(UI_INK);
  gfx->setTextSize(1);
  gfx->setCursor(x,y);
  gfx->print(T(S_HP));
  drawBattleHpBar(x+22,y-1,cur,maxHp,color);
  char hp[18];
  snprintf(hp,sizeof(hp),"%u/%u",(unsigned)cur,(unsigned)maxHp);
  gfx->setCursor(x+176,y);
  gfx->print(hp);
}

bool battleSpeciesGenderless(int16_t dex) {
  return dex==81||dex==82||dex==100||dex==101||dex==120||dex==121||dex==132||dex==137||
         dex==201||dex==233||dex==292||dex==337||dex==338||dex==343||dex==344||
         (dex>=374&&dex<=386)||(dex>=144&&dex<=151)||(dex>=243&&dex<=251);
}

void drawBattleSex(uint8_t sex,int x,int y) {
  if(sex>1) return;
  uint16_t c=sex?C565(0xf0,0x48,0xa0):C565(0x28,0xa8,0xf0);
  gfx->drawCircle(x,y,4,c);
  if(sex==0) {
    gfx->drawLine(x+3,y-3,x+8,y-8,c);
    gfx->drawFastHLine(x+5,y-8,4,c);
    gfx->drawFastVLine(x+8,y-8,4,c);
  } else {
    gfx->drawFastVLine(x,y+4,7,c);
    gfx->drawFastHLine(x-3,y+8,7,c);
  }
}

void drawBattleStatusBar(const char *name,uint8_t level,uint8_t sex,int x,int y,int w,
                         uint16_t cur,uint16_t maxHp,uint16_t nameColor) {
  if(maxHp==0) maxHp=1;
  if(cur>maxHp) cur=maxHp;
  uint16_t ink=C565(0x18,0x20,0x28), edge=C565(0x50,0x58,0x58), empty=C565(0xb8,0xc0,0xb0);
  uint8_t nameSize=strlen(name)<=9?2:1;
  gfx->setTextColor(nameColor); gfx->setTextSize(nameSize);
  gfx->setCursor(x+10,y+(nameSize==2?1:6)); gfx->print(name);
  char lv[12]; snprintf(lv,sizeof(lv),"Nv.%u",(unsigned)level);
  gfx->setTextColor(nameColor); gfx->setTextSize(1); gfx->setCursor(x+w-45,y+5); gfx->print(lv);
  drawBattleSex(sex,x+w-58,y+9);
  gfx->fillRect(x+8,y+24,w-16,30,ink);
  gfx->fillTriangle(x,y+39,x+8,y+24,x+8,y+54,ink);
  gfx->fillTriangle(x+w,y+39,x+w-8,y+24,x+w-8,y+54,ink);
  gfx->drawFastHLine(x+10,y+25,w-20,edge);
  gfx->setTextColor(C565(0xf5,0xd8,0x48)); gfx->setTextSize(1); gfx->setCursor(x+16,y+35); gfx->print(T(S_HP));
  int bx=x+48, by=y+33, bw=w-66;
  gfx->fillRect(bx,by,bw,12,edge); gfx->fillRect(bx+2,by+2,bw-4,8,empty);
  int fill=(int)((uint32_t)(bw-4)*cur/maxHp);
  uint16_t hpCol=cur*4>maxHp?UI_BAR_OK:(cur*8>maxHp?C565(0xf2,0xc2,0x30):C565(0xe8,0x40,0x38));
  if(fill>0) gfx->fillRect(bx+2,by+2,fill,8,hpCol);
  char hp[18]; snprintf(hp,sizeof(hp),"%u/%u",(unsigned)cur,(unsigned)maxHp);
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(1); gfx->setCursor(x+w-78,y+47); gfx->print(hp);
}

uint8_t battleTerrainFor(uint8_t type1, uint8_t type2) {
  if (type1==TYPE_WATER || type1==TYPE_ICE || type2==TYPE_WATER || type2==TYPE_ICE) return 2;
  if (type1==TYPE_ROCK || type1==TYPE_GROUND || type1==TYPE_STEEL || type1==TYPE_FIRE ||
      type2==TYPE_ROCK || type2==TYPE_GROUND || type2==TYPE_STEEL || type2==TYPE_FIRE) return 1;
  return 0;
}

const char *biomeChooseTitle() {
  static const char *const L[LANG_COUNT]={
    "ELIGE BIOMA","CHOOSE BIOME","CHOISIS UN BIOME","BIOM WAHLEN","SCEGLI BIOMA","ESCOLHE BIOMA"
  };
  return L[gLang<LANG_COUNT?gLang:LANG_EN];
}

const char *biomeSearchText() {
  static const char *const L[LANG_COUNT]={
    "BUSCANDO...","SEARCHING...","EXPLORATION...","SUCHE...","RICERCA...","PROCURANDO..."
  };
  return L[gLang<LANG_COUNT?gLang:LANG_EN];
}

const char *battleBiomeName(uint8_t biome) {
  static const char *const L[LANG_COUNT][7]={
    {"PRADERA","PLAYA","BOSQUE","VOLCAN","MONTANA","NIEVE","CIELO"},
    {"GRASS","BEACH","FOREST","VOLCANO","MOUNTAIN","SNOW","SKY"},
    {"PRAIRIE","PLAGE","FORET","VOLCAN","MONTAGNE","NEIGE","CIEL"},
    {"WIESE","STRAND","WALD","VULKAN","BERG","SCHNEE","HIMMEL"},
    {"PRATO","SPIAGGIA","BOSCO","VULCANO","MONTAGNA","NEVE","CIELO"},
    {"CAMPO","PRAIA","FLORESTA","VULCAO","MONTANHA","NEVE","CEU"}
  };
  return L[gLang<LANG_COUNT?gLang:LANG_EN][biome<7?biome:0];
}

void biomeBubblePosition(uint8_t biome,int &cx,int &cy) {
  static const int16_t X[7]={112,233,354,72,179,287,394};
  static const int16_t Y[7]={126,126,126,252,252,252,252};
  uint8_t i=biome<7?biome:0;
  cx=X[i]; cy=Y[i];
}

void drawBiomeIcon(uint8_t biome,int cx,int cy) {
  uint8_t index=biome<7?biome:0;
  constexpr int BIOME_THUMB_W=88, BIOME_THUMB_H=88, BIOME_THUMB_COLORS=31, BIOME_THUMB_TRANSPARENT=255;
  const SceneArt art=sceneArt(SceneThumbs,0);
  if(art.size!=7UL*BIOME_THUMB_W*BIOME_THUMB_H || art.colors!=7*BIOME_THUMB_COLORS) {
    static const uint16_t plain[7]={C565(0x6c,0xb8,0x48),C565(0x3a,0x8f,0xd0),C565(0x3f,0x8a,0x3c),C565(0xb0,0x40,0x30),
                                    C565(0x9a,0x86,0x6c),C565(0xe4,0xee,0xf6),C565(0x86,0xc8,0xf0)};
    gfx->fillCircle(cx,cy,40,plain[index]);
    return;
  }
  const uint8_t *pixels=art.data+uint32_t(index)*BIOME_THUMB_W*BIOME_THUMB_H;
  const uint16_t *palette=art.pal+index*BIOME_THUMB_COLORS;
  int left=cx-BIOME_THUMB_W/2;
  int top=cy-BIOME_THUMB_H/2;
  for(int y=0;y<BIOME_THUMB_H;y++) {
    int x=0;
    while(x<BIOME_THUMB_W) {
      uint8_t color=pgm_read_byte(&pixels[(uint16_t)y*BIOME_THUMB_W+x]);
      int start=x++;
      while(x<BIOME_THUMB_W && pgm_read_byte(&pixels[(uint16_t)y*BIOME_THUMB_W+x])==color) x++;
      if(color!=BIOME_THUMB_TRANSPARENT)
        gfx->fillRect(left+start,top+y,x-start,1,pgm_read_word(&palette[color]));
    }
  }
}

void drawBiomeCanvasBackground(uint8_t biome) {
  // Sept decors originaux, composes specialement pour le cadran rond. Chaque
  // ressource 233x233 est affichee en pixel-perfect x2 sur les 466x466 pixels.
  // Aucune petite vignette n'est etiree et aucun ancien sol n'est superpose.
  uint8_t index=biome<7?biome:0;
  // La foret est dans le firmware ; elle remplace aussi un decor absent.
  const uint16_t *runs=RADAR_FORET_RUNS, *palette=RADAR_FORET_PALETTE;
  uint32_t runCount=sizeof(RADAR_FORET_RUNS)/2;
  if(index!=2) {
    const SceneArt art=sceneArt(SceneBiome,index);
    if(art && art.colors==RADAR_BIOME_COLORS) {
      runs=reinterpret_cast<const uint16_t*>(art.data); palette=art.pal; runCount=art.size/2;
    }
  }
  uint16_t x=0,y=0;
  for(uint32_t i=0;i<runCount && y<RADAR_BIOME_H;i++) {
    uint16_t packed=pgm_read_word(&runs[i]);
    uint16_t length=packed>>6;
    uint8_t color=packed&0x3f;
    gfx->fillRect(x*2,y*2,length*2,2,pgm_read_word(&palette[color]));
    x+=length;
    if(x>=RADAR_BIOME_W) { x=0; y++; }
  }
}

void renderBiomeSelection() {
  biomeDirty=false;
  if (biomeSearchUntil) {
    drawBiomeCanvasBackground(biomeSelected);
    gfx->fillRoundRect(76,24,314,58,18,C565(0x12,0x20,0x35));
    gfx->drawRoundRect(76,24,314,58,18,C565(0x61,0xda,0xf2));
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
    const char *search=biomeSearchText();
    gfx->setCursor(CX-(int)strlen(search)*6,46); gfx->print(search);
    uint8_t pulse=(millis()/260)%4;
    static constexpr int16_t radarRadius[4]={32,58,87,116};
    constexpr int16_t radarSpan=radarRadius[3];
    for(uint8_t i=0;i<4;i++) {
      gfx->drawCircle(CX,CY,radarRadius[i]+1,C565(0x08,0x12,0x20));
      gfx->drawCircle(CX,CY,radarRadius[i],(i==pulse)?UI_WHITE:C565(0x61,0xda,0xf2));
    }
    gfx->drawFastHLine(CX-radarSpan,CY+1,radarSpan*2,C565(0x08,0x12,0x20));
    gfx->drawFastVLine(CX+1,CY-radarSpan,radarSpan*2,C565(0x08,0x12,0x20));
    gfx->drawFastHLine(CX-radarSpan,CY,radarSpan*2,C565(0x61,0xda,0xf2));
    gfx->drawFastVLine(CX,CY-radarSpan,radarSpan*2,C565(0x61,0xda,0xf2));
    gfx->fillRoundRect(104,354,258,54,16,C565(0x12,0x20,0x35));
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
    const char *name=battleBiomeName(biomeSelected);
    gfx->setCursor(CX-(int)strlen(name)*6,373); gfx->print(name);
    gfx->flush();
    return;
  }

  gfx->fillScreen(C565(0x0a,0x12,0x22));
  // Halo discret adapte a l'ecran rond : les choix restent lisibles sans
  // recreer de grands cadres rectangulaires.
  gfx->drawCircle(CX,CY,214,C565(0x18,0x2b,0x42));
  gfx->drawCircle(CX,CY,213,C565(0x10,0x20,0x35));
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
  const char *title=biomeChooseTitle();
  gfx->setCursor(CX-(int)strlen(title)*6,40); gfx->print(title);
  const uint16_t colors[7]={C565(0x36,0x8e,0x45),C565(0x2f,0x83,0xc7),C565(0x20,0x69,0x3b),C565(0xb8,0x48,0x28),C565(0x70,0x69,0x62),C565(0x88,0xb8,0xd8),C565(0x4f,0x98,0xd8)};
  for(uint8_t biome=0;biome<7;biome++) {
    int cx,cy; biomeBubblePosition(biome,cx,cy);
    uint16_t dark=lerp565(colors[biome],C565(0x00,0x00,0x00),5,16);
    uint16_t light=lerp565(colors[biome],UI_WHITE,4,16);
    // Ombre, double contour et reflet donnent une vraie petite bulle.
    gfx->fillCircle(cx+3,cy+5,48,C565(0x04,0x09,0x12));
    gfx->fillCircle(cx,cy,48,dark);
    gfx->fillCircle(cx,cy,44,colors[biome]);
    gfx->drawCircle(cx,cy,47,C565(0x80,0xd9,0xf0));
    gfx->drawCircle(cx,cy,43,light);
    gfx->drawArc(cx,cy,35,38,205,315,light);
    drawBiomeIcon(biome,cx,cy);
    const char *name=battleBiomeName(biome);
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(1);
    int labelW=max(54,(int)strlen(name)*6+14);
    gfx->fillRoundRect(cx-labelW/2,cy+29,labelW,21,10,C565(0x0d,0x18,0x29));
    gfx->drawRoundRect(cx-labelW/2,cy+29,labelW,21,10,light);
    gfx->setCursor(cx-(int)strlen(name)*3,cy+36); gfx->print(name);
  }
  gfx->fillRoundRect(136,358,194,42,12,UI_TRACK);
  gfx->setTextColor(uiContrastText(UI_TRACK)); gfx->setTextSize(2);
  const char *back=T(S_LAN_BACK);
  gfx->setCursor(CX-(int)strlen(back)*6,372); gfx->print(back);
  gfx->flush();
}

void biomeTap(int16_t x,int16_t y) {
  if (!biomeSelectOpen || biomeSearchUntil) return;
  if (y>=352) {
    biomeSelectOpen=false; biomeDirty=true; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); return;
  }
  for(uint8_t biome=0;biome<7;biome++) {
    int bx,by; biomeBubblePosition(biome,bx,by);
    int32_t dx=x-bx,dy=y-by;
    if(dx*dx+dy*dy>58L*58L) continue;
    biomeSelected=biome;
    biomeSearchDex=pickWildSpeciesForBiome(biome,(uint32_t)random(0x7FFFFFFF));
    biomeSearchLevel=wildLevelFor(pet.level(),(uint8_t)random(100));
    biomeSearchUntil=millis()+2400UL;
    biomeDirty=true;
    lockTouchBrief(); sfxPlay(SFX_MENU); return;
  }
}

#ifdef POKETAMA_LOCAL_PLAY
static void stepExchangeDex(int direction) {
  auto old=boxFavoriteView;
  boxFavoriteView=0; int normal=boxEntryCount();
  boxFavoriteView=3; int total=normal+boxEntryCount();
  exchangeDex=0; exchangeOfferId=0; exchangeSaveFailed=false;
  for(int attempt=0;attempt<total;attempt++) {
    exchangeIndex=(exchangeIndex+direction+total)%total;
    exchangeShinyTab=exchangeIndex>=normal;
    boxFavoriteView=exchangeShinyTab?3:0;
    BoxEntry entry=boxDisplayedEntryAt(exchangeShinyTab?exchangeIndex-normal:exchangeIndex);
    if(!entry.dex || (entry.id?entry.id==pet.activeCaptureId:entry.dex==pet.speciesId)) continue;
    exchangeDex=entry.dex; exchangeOfferId=entry.id; exchangeShiny=entry.shiny;
    localOffer.load(exchangeDex,exchangeShiny);
    break;
  }
  if(!exchangeDex) localOffer.unload();
  boxFavoriteView=old;
}
static void renderLocalExchange() {
  using namespace LocalLink;
  if(!drawArenaArt(gfx,"local",0)) gfx->fillScreen(C565(12,25,48));
  const uint16_t cyan=C565(94,219,239);
  auto tile=[&](int x,int y,int w,int h,const char *label) {
    gfx->fillRoundRect(x,y,w,h,7,C565(12,24,44));
    gfx->drawRoundRect(x,y,w,h,7,cyan);
    gfx->setTextSize(1); gfx->setTextColor(UI_WHITE);
    gfx->setCursor(x+(w-int(strlen(label))*6)/2,y+(h-8)/2); gfx->print(label);
  };
  if(exchangeStage==0) {
    tile(112,302,242,27,tr6("Intercambio local","Local trade","Echange local","Lokaler Tausch","Scambio locale","Troca local"));
    tile(135,335,196,50,tr6("Iniciar intercambio","Start a trade","Lancer un echange","Tausch starten","Avvia uno scambio","Iniciar uma troca"));
  } else if(exchangeStage==1) {
    tile(100,302,266,27,exchangeSaveFailed?tr6("No se puede leer la microSD","Cannot read the microSD","Impossible de lire la microSD","microSD nicht lesbar","Impossibile leggere la microSD","Erro ao ler o microSD"):
         exchangeDex?dexName(exchangeDex):tr6("Ningun Pokemon disponible","No Pokemon available","Aucun Pokemon disponible","Kein Pokemon verfuegbar","Nessun Pokemon disponibile","Nenhum Pokemon disponivel"));
    tile(92,335,50,50,"<"); tile(324,335,50,50,">");
    tile(151,335,164,50,tr6("Elegir","Choose","Choisir","Waehlen","Scegli","Escolher"));
    if(localOffer.loaded) drawBattlePmd(localOffer,exchangeDex,147,244,72,true,false);
  } else {
    uint32_t elapsed=millis()-actionAt;
    if(!joined || !exchangeRetired) elapsed=0;
    int shrink=elapsed>650?int(min(500UL,(unsigned long)(elapsed-650))):0;
    int travel=elapsed>1150?int(min(1200UL,(unsigned long)(elapsed-1150))):0;
    int emerge=elapsed>2350?int(min(500UL,(unsigned long)(elapsed-2350))):0;
    if(elapsed<1150) {
      int size=72*(500-shrink)/500;
      if(localOffer.loaded && size>0) drawBattlePmd(localOffer,exchangeDex,147,244,size,true,false);
      if(joined && localOpponent.loaded && size>0) drawBattlePmd(localOpponent,peerDuel.dex,319,244,size,false,false);
      if(shrink>200) { drawBattleCaughtBall(147,232,22,23); drawBattleCaughtBall(319,232,22,23); }
    } else {
      int dx=172*travel/1200, lift=36*sin(3.141593f*travel/1200);
      if(emerge<500) {
        int size=22-16*emerge/500;
        drawBattleCaughtBall(147+dx,232-lift,size,size);
        drawBattleCaughtBall(319-dx,232+lift,size,size);
      }
      if(emerge>0) {
        int size=max(1,72*emerge/500);
        if(localOffer.loaded) drawBattlePmd(localOffer,exchangeDex,319,244,size,true,false);
        if(localOpponent.loaded) drawBattlePmd(localOpponent,peerDuel.dex,147,244,size,false,false);
      }
    }
    if(exchangeSaveFailed) tile(100,302,266,27,tr6("Error microSD - Pokemon conservado","microSD error - Pokemon kept","Echec microSD - envoi conserve","microSD-Fehler - Pokemon behalten","Errore microSD - Pokemon conservato","Erro microSD - Pokemon mantido"));
    else if(lost && !exchangeRetired) tile(100,302,266,27,own.receipt>=Stored?tr6("Copia recibida - Pokemon conservado","Copy received - Pokemon kept","Copie recue - envoi conserve","Kopie erhalten - Pokemon behalten","Copia ricevuta - Pokemon conservato","Copia recebida - Pokemon mantido"):tr6("Intercambio anulado - sin cambios","Trade cancelled - nothing changed","Echange annule - rien n'a change","Tausch abgebrochen - nichts geaendert","Scambio annullato - nulla e cambiato","Troca cancelada - nada mudou"));
    else if(!ready) tile(100,302,266,27,tr6("Radio no disponible","Radio unavailable","Radio indisponible","Funk nicht verfuegbar","Radio non disponibile","Radio indisponivel"));
    else if(joined) tile(100,302,266,27,!exchangeRetired?(own.receipt?tr6("Intercambiando - no apagar","Trading - do not turn off","Echange en cours - ne pas eteindre","Tausch laeuft - nicht ausschalten","Scambio in corso - non spegnere","Trocando - nao desligar"):tr6("Comprobando los Pokemon...","Checking the Pokemon...","Verification des Pokemon...","Pokemon werden geprueft...","Controllo dei Pokemon...","Verificando os Pokemon...")):
      elapsed>=2850?tr6("Intercambio terminado","Trade complete","Echange termine","Tausch abgeschlossen","Scambio completato","Troca concluida"):
      elapsed>=2350?tr6("Los Pokemon salen...","The Pokemon come out...","Les Pokemon ressortent...","Die Pokemon kommen heraus...","I Pokemon escono...","Os Pokemon saem..."):elapsed>=1150?tr6("Intercambiando Poke Balls...","Swapping Poke Balls...","Echange des Poke Balls...","Pokebaelle werden getauscht...","Scambio delle Poke Ball...","Trocando as Poke Balls..."):
      elapsed>=650?tr6("Vuelven a las Poke Balls...","Back into the Poke Balls...","Retour dans les Poke Balls...","Zurueck in die Pokebaelle...","Rientro nelle Poke Ball...","De volta as Poke Balls..."):tr6("Los dos jugadores estan listos","Both players are ready","Les deux joueurs sont prets","Beide Spieler sind bereit","I due giocatori sono pronti","Os dois jogadores prontos"));
    else {
      char peer[40];
      snprintf(peer,sizeof(peer),tr6("Con %s","With %s","Avec %s","Mit %s","Con %s","Com %s"),selectedPeerName());
      tile(100,302,266,27,exchangeChecking?tr6("Prueba de radio - 2 s","Radio check - 2 s","Verification radio - 2 s","Funktest - 2 s","Controllo radio - 2 s","Teste de radio - 2 s"):
           own.target?peer:tr6("Buscando un PokeTama...","Looking for a PokeTama...","Recherche d'un PokeTama...","Suche ein PokeTama...","Ricerca di un PokeTama...","Procurando um PokeTama..."));
      if(own.target && !exchangeChecking)
        tile(135,335,196,50,own.consent?tr6("Esperando su respuesta","Waiting for their answer","En attente de son accord","Warte auf Zustimmung","In attesa di risposta","Aguardando resposta"):tr6("Confirmar intercambio","Confirm the trade","Confirmer l'echange","Tausch bestaetigen","Conferma lo scambio","Confirmar a troca"));
    }
  }
  tile(173,398,120,36,exchangeSaveFailed || canLeave(millis())?tr6("Volver","Back","Retour","Zurueck","Indietro","Voltar"):tr6("Espera...","Wait...","Patiente...","Warten...","Attendi...","Aguarde..."));
}

static void renderLocalDuel() {
  using namespace LocalLink;
  bool art=drawArenaArt(gfx,"local",1);
  if(!art) {
    gfx->fillScreen(C565(18,40,78));
    gfx->fillRoundRect(302,184,106,26,13,C565(74,120,164));
    gfx->fillRoundRect(42,276,150,34,17,C565(74,120,164));
  }
  auto panelText=[](int x,int y,int w,int h,const char *label,uint16_t edge) {
    gfx->fillRoundRect(x,y,w,h,8,C565(12,24,44));
    gfx->drawRoundRect(x,y,w,h,8,edge);
    gfx->setTextSize(1); gfx->setTextColor(UI_WHITE);
    gfx->setCursor(x+(w-int(strlen(label))*6)/2,y+(h-8)/2); gfx->print(label);
  };
  const uint16_t cyan=C565(94,219,239);
  if(!drawBattleView(own.dex,own.shiny,false,STAGE_LOCAL_PLAYER) &&
     pmd.loaded && pet.speciesId==own.dex && pet.shiny==bool(own.shiny))
    drawBattlePmd(pmd,own.dex,110,302,104,true,false,&STAGE_LOCAL_PLAYER);
  if(own.target && !drawBattleView(peerDuel.dex,peerDuel.shiny,true,STAGE_LOCAL_ENEMY) && localOpponent.loaded)
    drawBattlePmd(localOpponent,peerDuel.dex,354,190,84,false,false,&STAGE_LOCAL_ENEMY);
  if(joined) {
    char stats[44];
    snprintf(stats,sizeof(stats),"%.14s  Nv.%u",dexName(peerDuel.dex),unsigned(peerDuel.level));
    panelText(64,68,176,21,stats,cyan);
    gfx->fillRoundRect(64,91,224,22,7,UI_WHITE);
    drawBattleHpInfo(71,98,theirHp,maxHp(peerDuel),UI_BAR_OK);
    snprintf(stats,sizeof(stats),"%.14s  Nv.%u",dexName(own.dex),unsigned(own.level));
    panelText(210,232,176,21,stats,cyan);
    gfx->fillRoundRect(210,255,224,22,7,UI_WHITE);
    drawBattleHpInfo(217,262,myHp,maxHp(own),UI_BAR_OK);
  }
  bool active=joined && myHp && theirHp && !lost;
  bool anim=active && turn>1 && millis()-actionAt<1050;
  char hit[44];
  if(anim && lastAction==Attack) {
    // Message court : qui a frappe, combien, et pourquoi le coup est fort ou faible.
    const char *why=lastCritical?tr6("Critico","Critical","Critique","Volltreffer","Critico","Critico"):
      lastTypePct>100?tr6("Super eficaz","Super effective","Super efficace","Sehr effektiv","Superefficace","Super eficaz"):
      lastTypePct<100?tr6("Poco eficaz","Not very effective","Peu efficace","Wenig effektiv","Poco efficace","Pouco eficaz"):
      lastMine?tr6("Tu ataque","Your attack","Ton attaque","Dein Angriff","Il tuo attacco","Seu ataque"):
               tr6("Ataque enemigo","Enemy attack","Attaque ennemie","Gegnerangriff","Attacco nemico","Ataque inimigo");
    snprintf(hit,sizeof(hit),"%s : -%u %s",why,unsigned(lastDamage),T(S_HP));
  }
  const char *status=!ready?tr6("Radio no disponible","Radio unavailable","Radio indisponible","Funk nicht verfuegbar","Radio non disponibile","Radio indisponivel"):lost?tr6("Conexion perdida","Connection lost","Connexion perdue","Verbindung verloren","Connessione persa","Conexao perdida"):
    !joined?(own.target?(own.consent?tr6("Esperando su respuesta","Waiting for their answer","En attente de son accord","Warte auf Zustimmung","In attesa di risposta","Aguardando resposta"):selectedPeerName()):tr6("Conectando...","Connecting...","Connexion au partenaire...","Verbinde...","Connessione...","Conectando...")):
    !myHp?tr6("Derrota","Defeat","Defaite","Niederlage","Sconfitta","Derrota"):!theirHp?tr6("Victoria","Victory","Victoire","Sieg","Vittoria","Vitoria"):
    anim?(lastAction==Heal?tr6("Curando...","Healing...","Soin en cours...","Heilung...","Cura in corso...","Curando..."):lastAction==Dodge?tr6("Esquiva preparada","Dodge ready","Esquive preparee","Ausweichen bereit","Schivata pronta","Esquiva pronta"):
           lastAction==Miss?tr6("Ataque esquivado","Attack dodged","Attaque esquivee","Angriff ausgewichen","Attacco schivato","Ataque esquivado"):hit):
    myTurn()&&myCounter?tr6("Tu turno - contraataque listo","Your turn - counter ready","A toi - contre-attaque prete","Du bist dran - Konter bereit","Tocca a te - contrattacco","Sua vez - contra-ataque"):
    myTurn()?tr6("Tu turno","Your turn","A toi de jouer","Du bist dran","Tocca a te","Sua vez"):tr6("Turno del rival","Opponent's turn","Tour de l'adversaire","Gegner ist dran","Turno dell'avversario","Vez do rival");
  panelText(99,joined?302:308,268,26,status,cyan);
  if(joined) {
    bool enabled=active && canAttack(millis());
    auto key=[&](int x,int y,const char *label,uint16_t color,bool on) {
      gfx->fillRoundRect(x,y,158,48,11,on?color:C565(52,63,82));
      gfx->setTextColor(on?uiContrastText(color):UI_WHITE);
      drawBattleButtonLabel(x,y+16,158,label);
    };
    char heal[18];
    snprintf(heal,sizeof(heal),tr6("CURA %u","HEAL %u","SOIN %u","HEILEN %u","CURA %u","CURA %u"),unsigned(myHeals));
    key(68,330,tr6("ATAQUE","ATTACK","ATTAQUE","ANGRIFF","ATTACCO","ATAQUE"),UI_BAR_BAD,enabled);
    key(240,330,tr6("ESQUIVA","DODGE","ESQUIVE","AUSWEICHEN","SCHIVATA","ESQUIVA"),C565(45,115,185),enabled&&!myDodge);
    key(68,383,heal,UI_BAR_WARN,enabled&&myHeals&&myHp<maxHp(own));
    key(240,383,tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"),UI_WHITE,true);
  } else {
    if(ready && own.target && !lost)
      panelText(135,343,196,46,own.consent?tr6("Confirmado","Confirmed","Confirme","Bestaetigt","Confermato","Confirmado"):tr6("Confirmar combate","Confirm the battle","Confirmer le combat","Kampf bestaetigen","Conferma la lotta","Confirmar a batalha"),!own.consent?cyan:C565(79,98,120));
    panelText(173,398,120,36,tr6("Volver","Back","Retour","Zurueck","Indietro","Voltar"),C565(176,192,209));
  }
}
#endif

uint8_t battleGroundStyleFor(uint8_t type1,uint8_t type2) {
  // Priorité stable pour les doubles types : l'élément du Pokémon garde son
  // décor (Dracaufeu=Feu, Léviator=Eau, Artikodin=Glace), puis Vol utilise
  // les nuages quand aucun élément de décor plus précis n'est présent.
  if(type1==TYPE_ICE||type2==TYPE_ICE) return 5;
  if(type1==TYPE_WATER||type2==TYPE_WATER) return 1;
  if(type1==TYPE_FIRE||type2==TYPE_FIRE) return 2;
  if(type1==TYPE_STEEL||type2==TYPE_STEEL) return 4;
  if(type1==TYPE_GROUND||type2==TYPE_GROUND) return 4;
  if(type1==TYPE_ROCK||type2==TYPE_ROCK) return 4;
  if(type1==TYPE_GRASS||type2==TYPE_GRASS||type1==TYPE_BUG||type2==TYPE_BUG) return 0;
  if(type1==TYPE_FLYING||type2==TYPE_FLYING) return 6;
  return 3;
}

uint8_t battleGroundStyleForDex(int16_t dex) {
  if(dex<1 || dex>DEX_COUNT) return 3;
  return pgm_read_byte(&BATTLE_GROUND_BY_DEX[dex]);
}

void drawBattlePlatform(int x, int y, int w, int h, uint8_t terrain);
void drawBattleBaseFor(uint8_t style,bool enemy) {
  // Ajustement visuel par terrain : chaque cote garde le sol de son Pokemon.
  static const uint8_t dropByStyle[7]={1,2,2,1,3,2,1};
  const int drop=style<7?dropByStyle[style]:1;
  constexpr uint16_t BATTLE_BASE_W=256;
  const SceneArt art=sceneArt(enemy?SceneFoe:SceneOwn,style<7?style:0);
  if(!art) {
    const uint8_t plain=style==1?2:(style==3||style==4)?1:0;
    drawBattlePlatform(enemy?242:0,enemy?126:258,enemy?224:284,56,plain);
    return;
  }
  const uint16_t *pal=art.pal;
  const uint8_t *rle=art.data;
  const uint32_t rleSize=art.size;
  // 256 px agrandis x2 puis centrés : 23 px sont rognés de chaque côté
  // par le cadrage 466 px, sans déformer les pixels ni les deux plateformes.
  uint32_t pixel=0;
  for(uint32_t i=0;i+1<rleSize;i+=2) {
    uint16_t left=pgm_read_byte(&rle[i]);
    uint8_t palette=pgm_read_byte(&rle[i+1]);
    uint16_t color=palette==255?0:pgm_read_word(&pal[palette]);
    while(left) {
      uint16_t sx=pixel%BATTLE_BASE_W;
      uint16_t sy=pixel/BATTLE_BASE_W;
      uint16_t rowLeft=BATTLE_BASE_W-sx;
      uint16_t take=left<rowLeft?left:rowLeft;
      if(palette!=255) {
        const int y=102+sy*2+drop;
        const int height=enemy?2:min(2,318-y);
        if(height>0) gfx->fillRect(-23+sx*2,y,take*2,height,color);
      }
      pixel+=take;
      left-=take;
    }
  }
}

void drawBattlePlatform(int x, int y, int w, int h, uint8_t terrain) {
  uint16_t dark = terrain==2 ? C565(0x1d,0x68,0xa4) : terrain==1 ? C565(0x6e,0x50,0x35) : C565(0x2d,0x75,0x36);
  uint16_t mid  = terrain==2 ? C565(0x35,0x9f,0xd2) : terrain==1 ? C565(0xa5,0x7a,0x4d) : C565(0x48,0xa8,0x48);
  uint16_t lite = terrain==2 ? C565(0x70,0xd4,0xea) : terrain==1 ? C565(0xd2,0xac,0x72) : C565(0x78,0xd0,0x5a);

  // Composition classique : butte adverse ouverte à droite et premier plan
  // du joueur ouvert à gauche. Les contours sont faits en marches de pixels.
  const bool enemy=(x>100);
  static const uint8_t inset[8]={64,43,27,14,5,0,8,25};
  int band=max(4,h/8);
  gfx->fillRect(x+(enemy?54:0),y+h-1,w-54,4,C565(0x91,0x98,0x8a));
  for(int row=0;row<8;row++) {
    int cut=inset[row];
    int px=enemy ? x+cut : x;
    int pw=max(2,w-cut);
    uint16_t col=(row==0||row>=6)?dark:(row<=2?lite:mid);
    gfx->fillRect(px,y+row*band,pw,band+1,col);
  }

  // Petits motifs carrés, sans anti-aliasing, propres à chaque biome.
  if (terrain==2) {
    for(int i=0;i<5;i++) {
      int px=x+28+i*34, py=y+14+(i&1)*17;
      gfx->fillRect(px,py,24,3,C565(0xdb,0xfa,0xff));
      gfx->fillRect(px+6,py+5,16,3,C565(0x25,0x82,0xbf));
    }
  } else if (terrain==1) {
    for(int i=0;i<7;i++) {
      int px=x+25+i*26,py=y+15+(i%3)*11;
      gfx->fillRect(px,py,10,7,C565(0x68,0x4a,0x32));
      gfx->fillRect(px+2,py,6,2,C565(0xee,0xca,0x8b));
      if(i&1) gfx->fillRect(px+8,py+5,5,4,C565(0x87,0x60,0x3d));
    }
  } else {
    // Liseré d'herbe irrégulier visible sur le bord, comme sur la référence.
    for(int i=0;i<18;i++) {
      int px=x+(enemy?48:0)+i*12, py=y+4+(i%4)*2;
      gfx->fillRect(px,py,4,9+(i%3)*3,C565(0x25,0x83,0x31));
      gfx->fillRect(px+4,py+5,5,4,C565(0x91,0xdc,0x63));
    }
  }
}

void drawBattleShinyEntrance(int cx,int cy) {
  if (!battleEnemyShiny || !battleShinyFxUntil || millis()>=battleShinyFxUntil) return;
  uint32_t elapsed=1800-(battleShinyFxUntil-millis());
  uint8_t phase=(uint8_t)((elapsed/90)&7);
  static const int8_t px[8]={-48,-31,0,35,51,31,-4,-38};
  static const int8_t py[8]={-10,-43,-55,-40,-4,31,42,26};
  for(uint8_t i=0;i<8;i++) {
    uint8_t pulse=(phase+i)&7;
    int x=cx+px[i]+(px[i]*pulse)/28;
    int y=cy+py[i]+(py[i]*pulse)/28;
    int r=2+(pulse<4?pulse:7-pulse);
    uint16_t color=(i&1)?C565(0xff,0xf2,0x68):C565(0x6e,0xe9,0xff);
    gfx->drawFastHLine(x-r,y,r*2+1,color);
    gfx->drawFastVLine(x,y-r,r*2+1,color);
    if(r>=4){ gfx->drawPixel(x-2,y-2,color); gfx->drawPixel(x+2,y+2,color); }
  }
}

void drawBattleCatchAnimation() {
  if (!battleCatchAnimPhase || battleCatchAnimPhase == 4) return;
  uint32_t elapsed=millis()-battleCatchAnimStart;
  // Centre visuel du socle adverse : la Ball reste au-dessus de sa bordure
  // basse et ne donne plus l'impression de tomber sous le terrain.
  constexpr int ballRestY=160;
  int x=354, y=ballRestY;
  if(battleCatchAnimPhase==1) {
    uint32_t t=min(elapsed,650UL);
    x=125+(int)(229UL*t/650UL);
    y=266-(int)((266-ballRestY)*t/650UL);
    // Arc simple en entiers : la Ball monte puis retombe sur le Pokemon.
    y-=(int)(70UL*4UL*t*(650UL-t)/(650UL*650UL));
  } else if(battleCatchAnimPhase==2) {
    static const int8_t wobble[4]={-6,0,6,0};
    x+=wobble[(elapsed/240UL)&3];
  }
  drawBonusBall(x,y,battleBallUsed,34,36);
}

bool captureBallPixelVisible(uint8_t ball, int pos) {
  const uint8_t *mask=ball?BONUS_BALL_MASK[ball-1]:BATTLE_BALL_MASK;
  return pgm_read_byte(&mask[pos>>3]) & (1U<<(pos&7));
}

void drawBonusBall(int x,int y,uint8_t ball,int w,int h) {
  if (ball>3) return;
  const int sw=ball?16:BATTLE_BALL_W, sh=ball?16:BATTLE_BALL_H;
  int left=sw,top=sh,right=-1,bottom=-1;
  for(int sy=0;sy<sh;sy++) for(int sx=0;sx<sw;sx++) {
    if(!captureBallPixelVisible(ball,sy*sw+sx)) continue;
    if(sx<left) left=sx;
    if(sx>right) right=sx;
    if(sy<top) top=sy;
    if(sy>bottom) bottom=sy;
  }
  if(right<left || bottom<top) return;
  const uint16_t *pixels=ball?BONUS_BALL_PIXELS[ball-1]:BATTLE_BALL_PIXELS;
  for(int dy=0;dy<h;dy++) for(int dx=0;dx<w;dx++) {
    int sx=left+dx*(right-left)/(w-1), sy=top+dy*(bottom-top)/(h-1);
    int pos=sy*sw+sx;
    if(captureBallPixelVisible(ball,pos))
      gfx->drawPixel(x-w/2+dx,y-h/2+dy,pgm_read_word(&pixels[pos]));
  }
}

void renderBattle() {
  if (battleBallPicker) {
    battleDirty=false;
    gfx->fillScreen(uiBg());
    gfx->setTextSize(2); gfx->setTextColor(uiInk());
    printCentered(battleMasterConfirm?"MASTER BALL":tr6("ELIGE UNA BALL","CHOOSE A BALL","BALL DE CAPTURE","BALL WAEHLEN","SCEGLI LA BALL","ESCOLHA A BALL"),CX,87,2);
    if (battleMasterConfirm) {
      drawBonusBall(233,182,3,34,36);
      printCentered(tr6("100%  -  USAR ?","100%  -  USE IT ?","100%  -  UTILISER ?","100%  -  NUTZEN ?","100%  -  USARE ?","100%  -  USAR ?"),CX,240,2);
    } else for(uint8_t i=0;i<4;i++) {
      int y=131+i*48;
      gfx->fillRoundRect(94,y,278,44,10,uiPanel());
      drawBonusBall(118,y+22,i,23,24);
      gfx->setTextColor(uiInk()); gfx->setCursor(140,y+8); gfx->print(CAPTURE_BALL_NAMES[i]);
      char detail[26];
      if(i) snprintf(detail,sizeof(detail),"%u%%   x%u",Pet::boostedCatchChance(battleCatchChance,i),pet.captureBalls[i-1]);
      else snprintf(detail,sizeof(detail),"%u%%",battleCatchChance);
      gfx->setTextSize(1); gfx->setCursor(140,y+29); gfx->print(detail); gfx->setTextSize(2);
    }
    gfx->fillRoundRect(101,342,129,46,9,uiPanel());
    printCentered(tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"),165,358,2);
    if(battleMasterConfirm) {
      gfx->fillRoundRect(236,342,129,46,9,UI_BAR_OK);
      gfx->setTextColor(uiContrastText(UI_BAR_OK)); printCentered(tr6("LANZAR","THROW","LANCER","WERFEN","LANCIA","LANCAR"),300,358,2);
    }
    gfx->flush();
    return;
  }
  battleDirty = false;
  int16_t playerDex = pet.speciesId;
  const DexEntry &mine = DEX_TBL[playerDex];
  const DexEntry &foe = DEX_TBL[battleDex];
  uint8_t biome=battleEnvironmentBiome>=0?(uint8_t)battleEnvironmentBiome:(mine.biome<6?mine.biome:0);
  // Le combat conserve exactement le decor plein cadran choisi au radar.
  // Les plateformes, sprites et barres de PV sont dessines ensuite par-dessus.
  drawBiomeCanvasBackground(biome);
  drawBattleBaseFor(battleGroundStyleForDex(battleDex),true);
  drawBattleBaseFor(battleGroundStyleForDex(playerDex),false);

  // Zone sûre du cercle : aucune pointe ni information ne touche les bords.
  uint8_t enemySex=battleSpeciesGenderless(battleDex)?2:battleEnemySex;
  uint8_t playerSex=battleSpeciesGenderless(playerDex)?2:battlePlayerSex;
  uint8_t phase=currentDayPhase();
  uint16_t nameColor=(phase==3||biome==2||biome==3)?UI_WHITE:UI_INK;
  char enemyName[28];
  snprintf(enemyName,sizeof(enemyName),"%s%s",battleEnemyShiny?"*":"",dexName(battleDex));
  drawBattleStatusBar(enemyName,battleLevel,enemySex,82,66,190,battleRun.enemyHp,battleRun.enemyMaxHp,
                      battleEnemyShiny?UI_BAR_WARN:nameColor);
  if(pet.isCaught(battleDex) && (battleCatchAnimPhase==0 || battleCatchAnimPhase>=3)) drawBattleCaughtBall(102,137);
  drawBattleStatusBar(pet.nick[0]?pet.nick:dexName(pet.speciesId),battlePlayer.level,playerSex,220,234,220,battleRun.playerHp,battleRun.playerMaxHp,nameColor);

  // Taille propre a chaque espece, bornee a la place libre sur les plateformes.
  bool hideEnemy = battleCatchAnimPhase==2 || battleCatchAnimPhase==3 ||
                   (battleCatchAnimPhase==1 && millis()-battleCatchAnimStart>420UL);
  if(!hideEnemy && !drawBattleView(battleDex,battleEnemyShiny,true,STAGE_ENEMY)) {
    if (wildPmd.loaded) drawBattlePmd(wildPmd, battleDex, 354, 190, 84, false, false, &STAGE_ENEMY);
    else {
      const uint8_t *th=thumbs.get(battleDex);
      if (th) drawBattleThumb(th,battleDex,354,190,84,false,false,&STAGE_ENEMY);
    }
  }
  drawBattleShinyEntrance(354,146);
  if (drawBattleView(playerDex,pet.shiny,false,STAGE_PLAYER)) {}
  else if (pmd.loaded) drawBattlePmd(pmd, playerDex, 110, 302, 104, true, false, &STAGE_PLAYER);
  else {
    const uint8_t *th=thumbs.get(playerDex);
    if (th) drawBattleThumb(th,playerDex,110,302,104,true,false,&STAGE_PLAYER);
  }
  drawBattleCatchAnimation();

  if (battleResolved) {
    // Carte de résultat compacte : plus de tours/dégâts empilés au centre.
    gfx->fillRoundRect(78, 326, 310, 122, 18, C565(0x12,0x1c,0x36));
    gfx->drawRoundRect(78, 326, 310, 122, 18,
                       battleTurn.playerWon ? UI_BAR_OK : UI_BAR_BAD);

    const char *res = battleTurn.playerWon ? T(S_WIN) : T(S_LOSS);
    gfx->setTextColor(battleTurn.playerWon ? UI_BAR_OK : UI_BAR_BAD);
    gfx->setTextSize(3);
    gfx->setCursor(CX - (int)strlen(res) * 9, 340);
    gfx->print(res);

    int infoY = 373;
    if (battleArena && battleTurn.playerWon && battleArenaBadgeWon) {
      static const char *const WON[LANG_COUNT]={"INSIGNIA GANADA","BADGE EARNED","BADGE OBTENU","ORDEN ERHALTEN","MEDAGLIA OTTENUTA","INSIGNIA OBTIDA"};
      const char *won=WON[gLang<LANG_COUNT?gLang:LANG_EN];
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setTextSize(2);
      gfx->setCursor(CX-(int)strlen(won)*6,infoY);
      gfx->print(won);
    } else if (battleTurn.playerWon) {
      char reward[20];
      battleRewardText(reward, sizeof(reward));
      if (reward[0]) {
        gfx->setTextColor(UI_BAR_WARN);
        gfx->setTextSize(2);
        gfx->setCursor(CX - (int)strlen(reward) * 6, infoY);
        gfx->print(reward);
      }
    } else if (battleRespectCatch && battleCatchOffered && !battleCatchDone) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setTextSize(1);
      gfx->setCursor(CX - (int)strlen(T(S_CLOSE_CHANCE)) * 3, infoY + 3);
      gfx->print(T(S_CLOSE_CHANCE));
    }

    if ((battleCatchAnimPhase==1 || battleCatchAnimPhase==2) && battleCatchTried) {
      gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
      const char *waitMsg=". . .";
      gfx->setCursor(CX-(int)strlen(waitMsg)*6,407); gfx->print(waitMsg);
    } else if (battleCatchOffered && !battleCatchDone) {
      gfx->fillRoundRect(88, 394, 138, 44, 13, UI_BAR_OK);
      gfx->fillRoundRect(240, 394, 138, 44, 13, UI_TRACK);
      gfx->setTextColor(uiContrastText(UI_BAR_OK));
      drawBattleButtonLabel(88, 408, 138, T(S_CATCH_WILD));
      gfx->setTextColor(uiContrastText(UI_TRACK));
      drawBattleButtonLabel(240, 408, 138, T(S_LEAVE_WILD));
    } else {
      if (battleCatchDone && battleCatchTried) {
        const char *catchMsg = battleCatchSuccess ? T(S_CAUGHT_OK) : T(S_ESCAPED);
        gfx->setTextColor(battleCatchSuccess ? UI_BAR_OK : UI_BAR_BAD);
        gfx->setTextSize(1);
        gfx->setCursor(CX - (int)strlen(catchMsg) * 3, 391);
        gfx->print(catchMsg);
      }
      gfx->fillRoundRect(118, 398, 230, 42, 13, UI_BAR_OK);
      gfx->setTextColor(uiContrastText(UI_BAR_OK));
      gfx->setTextSize(2);
      gfx->setCursor(CX - (int)strlen(T(S_OK)) * 6, 411);
      gfx->print(T(S_OK));
    }
  } else {
    // Bandeau continu jusqu'aux bords : l'ecran rond masque naturellement ses
    // extremites et evite l'effet de petite boite posee sur le combat.
    gfx->fillRect(0, 320, 466, 146, C565(0x8e,0xa6,0xb9));
    // Barre noire unique : séparation franche sans double liseré coloré.
    // Chevauche le décor et le bandeau pour qu'aucun filet clair ne puisse
    // apparaître entre les deux zones, même pendant un rafraîchissement.
    gfx->fillRect(0,318,466,9,UI_INK);

    // L'adversaire annonce son prochain geste : au joueur d'y repondre.
    if (battleRun.enemyPlan != ENEMY_ATTACK) {
      const EnemyPlan plan = battleRun.enemyPlan;
      const char *hint = plan == ENEMY_POWER ? tr6("GOLPE FUERTE","POWER HIT","GROS COUP !","STARKER HIEB","COLPO FORTE","GOLPE FORTE")
                       : plan == ENEMY_CHARGE ? tr6("SE CONCENTRA","FOCUSING","SE CONCENTRE","LAEDT AUF","SI CONCENTRA","CONCENTRANDO")
                       : plan == ENEMY_GUARD ? tr6("EN GUARDIA","GUARDING","EN GARDE","IN DECKUNG","IN GUARDIA","EM GUARDA")
                                             : tr6("SE CURA","HEALING","SE SOIGNE","HEILT SICH","SI CURA","SE CURA");
      const uint16_t tone = plan == ENEMY_POWER ? UI_BAR_BAD : plan == ENEMY_CHARGE ? UI_BAR_WARN
                          : plan == ENEMY_GUARD ? C565(0x2d,0x73,0xb9) : UI_BAR_OK;
      const int hintW = (int)strlen(hint) * 12 + 16;
      gfx->fillRoundRect(118, 126, hintW, 24, 8, tone);
      gfx->setTextColor(uiContrastText(tone));
      printCentered(hint, 118 + hintW / 2, 131, 2);
    }

    if (battleMsg[0]) {
      // Retour d'action au-dessus du bandeau : il ne recouvre plus Attaque,
      // Esquive ou Repos. L'ombre conserve le contraste sur tous les biomes.
      gfx->setTextSize(1);
      int msgW=(int)strlen(battleMsg)*6;
      // Aligne le retour d'action dans la moitié droite, loin du sol et du
      // sprite du Pokémon joueur. On conserve une marge sûre dans le rond.
      int msgX=396-msgW;
      if (msgX < 238) msgX=238;
      gfx->setTextColor(UI_INK);
      gfx->setCursor(msgX+1,307); gfx->print(battleMsg);
      gfx->setTextColor(UI_WHITE);
      gfx->setCursor(msgX,306); gfx->print(battleMsg);
    }

    if (battleAttackMenuUntil) {
      // Trois attaques fiables directement reliées au moteur existant.
      gfx->fillRoundRect(68, 346, 104, 60, 12, C565(0x1a,0x54,0x9a));
      gfx->fillRoundRect(181, 346, 104, 60, 12, UI_BAR_BAD);
      gfx->fillRoundRect(294, 346, 104, 60, 12, UI_BAR_WARN);

      gfx->setTextColor(uiContrastText(C565(0x1a,0x54,0x9a)));
      drawBattleButtonLabel(68,360,104,T(S_QUICK_ATTACK));
      gfx->setTextColor(uiContrastText(UI_BAR_BAD));
      drawBattleButtonLabel(181,360,104,T(S_NORMAL_ATTACK));
      gfx->setTextColor(uiContrastText(UI_BAR_WARN));
      drawBattleButtonLabel(294,360,104,T(S_HEAVY_ATTACK));

      gfx->setTextSize(1);
      gfx->setTextColor(UI_WHITE);
      gfx->setCursor(102,389); gfx->print("85%");
      gfx->setCursor(214,389); gfx->print("100%");
      gfx->setCursor(329,389); gfx->print("125%");
    } else {
      gfx->fillRoundRect(68,330,158,48,11,UI_BAR_BAD);
      gfx->fillRoundRect(240,330,158,48,11,C565(0x2d,0x73,0xb9));
      gfx->fillRoundRect(68,383,158,48,11,UI_BAR_WARN);
      gfx->fillRoundRect(240,383,158,48,11,UI_WHITE);

      gfx->setTextColor(uiContrastText(UI_BAR_BAD));
      drawBattleButtonLabel(68,346,158,T(S_ATTACK));
      gfx->setTextColor(uiContrastText(C565(0x2d,0x73,0xb9)));
      drawBattleButtonLabel(240,346,158,T(S_DODGE));
      char restLabel[18];
      snprintf(restLabel,sizeof(restLabel),"%s %u",T(S_REST),battleRun.restUsesLeft);
      gfx->setTextColor(uiContrastText(UI_BAR_WARN));
      drawBattleButtonLabel(68,399,158,restLabel);
      gfx->setTextColor(UI_INK);
      drawBattleButtonLabel(240,399,158,T(S_RUN_BATTLE));
    }
  }

  gfx->flush();
}

// ---------- ficha del bicho (deslizar vertical) ----------

void drawCardStat(int y, const char *label, uint16_t val, uint16_t maxBar, uint16_t color) {
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(96, y);
  gfx->print(label);
  char num[8];
  snprintf(num, sizeof(num), "%u", val);
  gfx->setCursor(330, y);
  gfx->print(num);
  int bw = 160;
  int fw = (int)val * bw / maxBar;
  if (fw > bw) fw = bw;
  gfx->fillRoundRect(150, y + 2, bw, 11, 3, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(150, y + 2, fw, 11, 3, color);
}

// ---------- ajuste de hora en pantalla (deslizar abajo) ----------
// El usuario pone su hora LOCAL a ojo; el firmware la usa tal cual, asi que
// no hay que gestionar zona horaria. Preserva el dia (no rompe racha/edad).

void openClock() {
  uint32_t e = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  clockH = (e / 3600) % 24;
  clockM = (e / 60) % 60;
  clockOpen = true;
  settingsPage = 0;
  clockDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void applyClock() {
  uint32_t base = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  uint32_t e = (base / 86400) * 86400 + (uint32_t)clockH * 3600 + (uint32_t)clockM * 60;
  rtcSetEpoch(e);
  pet.setClock(e);
  clockOpen = false;
  settingsPage = 0;
  markUiDirty();
  lockTouchBrief();
}

void drawClockBtn(int x, int y, const char *l) {
  gfx->fillRoundRect(x, y, 58, 58, 12, uiPanel());
  gfx->drawRoundRect(x, y, 58, 58, 12, uiInk());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(4);
  gfx->setCursor(x + 17, y + 15);
  gfx->print(l);
}

// pildoras de idioma centradas en y; rellena la activa
#define LANG_PILL_Y 296
#define LANG_PILL_H 30
#define LANG_PILL_X 336          // pildora de idioma (cicla los 6 al tocar)
#define LANG_PILL_W 96
#define SOUND_PILL_X 24
#define SOUND_PILL_W 116
#define PSAVE_PILL_X 150
#define PSAVE_PILL_W 176

const char *soundModeLabel() {
  switch (audioMode()) {
    case SOUND_FULL: return T(S_SND_FULL);
    case SOUND_MED: return T(S_SND_MED);
    case SOUND_LOW: return T(S_SND_LOW);
    default: return T(S_SND_OFF);
  }
}

uint8_t nextSoundMode() {
  switch (audioMode()) {
    case SOUND_FULL: return SOUND_MED;
    case SOUND_MED: return SOUND_LOW;
    case SOUND_LOW: return SOUND_OFF;
    default: return SOUND_FULL;
  }
}
static const char *const LANG_CODES[LANG_COUNT] = { "ES", "EN", "FR", "DE", "IT", "PT" };

const char *powerSaveLabel() {
  return powerSave ? T(S_PSAVE_ON) : T(S_PSAVE_OFF);
}

void drawStatusLine(int y, const char *label, const char *value, uint16_t valueColor) {
  gfx->setTextSize(1);
  gfx->setTextColor(uiSub());
  gfx->setCursor(94, y);
  gfx->print(label);
  gfx->setTextColor(valueColor);
  gfx->setCursor(172, y);
  gfx->print(value);
}

static const char *const HELP_WORD[LANG_COUNT] = { "AYUDA", "HELP", "AIDE", "HILFE", "AIUTO", "AJUDA" };
static const char *const HELP_OK[LANG_COUNT] = { "OK", "OK", "OK", "OK", "OK", "OK" };

static const char *const HELP_TITLES[LANG_COUNT][HELP_PAGE_COUNT] = {
  { "CUIDADOS", "SUENO", "MINIJUEGOS", "COMBATE", "POKEDEX", "EXPEDICION" },
  { "CARE", "SLEEP", "MINIGAMES", "BATTLE", "POKEDEX", "EXPEDITION" },
  { "SOINS", "SOMMEIL", "MINI-JEUX", "COMBAT", "POKEDEX", "EXPEDITION" },
  { "PFLEGE", "SCHLAF", "MINISPIELE", "KAMPF", "POKEDEX", "EXPEDITION" },
  { "CURA", "SONNO", "MINIGIOCHI", "LOTTA", "POKEDEX", "SPEDIZIONE" },
  { "CUIDADOS", "SONO", "MINIJOGOS", "BATALHA", "POKEDEX", "EXPEDICAO" },
};

static const char *const HELP_LINES[LANG_COUNT][HELP_PAGE_COUNT][HELP_LINE_COUNT] = {
  {
    { "Dale comida si tiene hambre.", "Bana al Pokemon si se ensucia.", "Jugar aumenta la alegria.", "Acariciarlo mejora el vinculo.", "Las bayas estan en Comida.", "Diario: cumple 3 metas." },
    { "Dormir devuelve energia.", "La luz controla el sueno.", "PWR corto apaga la pantalla.", "Ajusta el sonido en Sonido.", "Cambia el tema en Pantalla.", "Tu partida se guarda sola." },
    { "Bola: toca la bola.", "Atrapa: toca los iconos.", "Memo: repite los colores.", "Limpia: toca las manchas.", "Tipo: elige el tipo bueno.", "Juega para batir records." },
    { "Elige un ataque.", "Esquiva para evitar golpes.", "Descansar recupera PS.", "Los tipos cambian el dano.", "Puedes huir del combate.", "Tras ganar, puedes atrapar." },
    { "Desliza para cambiar pagina.", "Toca un Pokemon para verlo.", "La Pokeball indica obtenido.", "Una estrella indica Shiny.", "Uno obtenido puede seguirte.", "Marcos: Ajustes > Pantalla." },
    { "Elige 15, 30 o 60 min.", "Salir consume energia.", "Tu Pokemon sigue disponible.", "Vuelve a recoger el objeto.", "Hasta 3 de cada objeto.", "Abre la mochila para usarlo." },
  },
  {
    { "Feed it when it is hungry.", "Wash it when it gets dirty.", "Playing raises its joy.", "Petting builds your bond.", "Berries are under Food.", "Daily: complete 3 goals." },
    { "Sleep restores energy.", "The light controls sleep.", "Short PWR turns screen off.", "Set volume under Sound.", "Change theme under Display.", "Your game saves itself." },
    { "Ball: tap the ball.", "Catch: tap the icons.", "Memo: repeat the colors.", "Clean: tap the stains.", "Type: choose a good type.", "Play to beat your records." },
    { "Choose an attack.", "Dodge to avoid a hit.", "Rest restores HP.", "Types change damage.", "You can run from battle.", "After a win, you can catch." },
    { "Swipe to change pages.", "Tap a Pokemon to see it.", "A Pokeball means you own it.", "A star marks a Shiny.", "An owned one can join you.", "Frames: Settings > Display." },
    { "Choose 15, 30 or 60 min.", "Leaving uses energy.", "Your Pokemon stays usable.", "Return to claim an item.", "Up to 3 of each item.", "Open the bag to use items." },
  },
  {
    { "Nourris-le quand il a faim.", "Lave-le quand il est sale.", "Jouer augmente sa joie.", "Les caresses creent un lien.", "Les baies sont dans Nourrir.", "Quotidien : fais 3 objectifs." },
    { "Dormir rend de l'energie.", "La lumiere gere le sommeil.", "PWR court eteint l'ecran.", "Regle le volume dans Son.", "Change le theme: Affichage.", "Ta partie se sauvegarde." },
    { "Balle : touche la balle.", "Attrape : touche les icones.", "Memo : repete les couleurs.", "Nettoie : touche les taches.", "Type : choisis le bon type.", "Joue pour battre tes records." },
    { "Choisis une attaque.", "Esquive pour eviter un coup.", "Repos redonne des PV.", "Les types changent les degats.", "Tu peux fuir un combat.", "Apres victoire, capture-le." },
    { "Glisse pour changer de page.", "Touche un Pokemon: sa fiche.", "La Pokeball = deja obtenu.", "L'etoile indique un Shiny.", "Un obtenu peut te suivre.", "Cadres: Reglages > Affichage." },
    { "Choisis 15, 30 ou 60 min.", "Le depart coute de l'energie.", "Ton Pokemon reste disponible.", "Reviens chercher ton objet.", "Le sac garde 3 de chaque objet.", "Ouvre le sac pour les utiliser." },
  },
  {
    { "Fuettere es bei Hunger.", "Bei Schmutz: waschen.", "Spielen macht es froh.", "Streicheln staerkt Bindung.", "Beeren findest du bei Essen.", "Taeglich: 3 Ziele schaffen." },
    { "Schlaf gibt Energie.", "Das Licht steuert Schlaf.", "PWR kurz: Bildschirm aus.", "Lautstaerke unter Ton.", "Design unter Anzeige.", "Dein Spiel speichert selbst." },
    { "Ball: tippe den Ball an.", "Fangen: tippe die Symbole.", "Memo: Farben wiederholen.", "Putzen: Flecken antippen.", "Typ: guten Typ waehlen.", "Spiele fuer neue Rekorde." },
    { "Waehle einen Angriff.", "Ausweichen meidet Treffer.", "Ruhen gibt KP zurueck.", "Typen aendern den Schaden.", "Du kannst auch fliehen.", "Nach dem Sieg: fangen." },
    { "Wische fuer neue Seiten.", "Tippe ein Pokemon an.", "Pokeball: bereits erhalten.", "Ein Stern zeigt ein Shiny.", "Erhaltene koennen folgen.", "Rahmen: Anzeige im Menue." },
    { "Waehle 15, 30 oder 60 Min.", "Der Start kostet Energie.", "Dein Pokemon bleibt nutzbar.", "Hol danach einen Fund ab.", "Bis zu 3 je Gegenstand.", "Nutze Dinge aus der Tasche." },
  },
  {
    { "Dagli cibo quando ha fame.", "Lavalo quando e sporco.", "Giocare aumenta la gioia.", "Le carezze creano legame.", "Le bacche sono in Cibo.", "Ogni giorno: 3 obiettivi." },
    { "Dormire ridona energia.", "La luce regola il sonno.", "PWR breve spegne lo schermo.", "Volume nel menu Audio.", "Tema nel menu Schermo.", "Il gioco si salva da solo." },
    { "Palla: tocca la palla.", "Prendi: tocca le icone.", "Memo: ripeti i colori.", "Pulisci: tocca le macchie.", "Tipo: scegli il tipo giusto.", "Gioca per battere i record." },
    { "Scegli un attacco.", "Schiva per evitare colpi.", "Riposo ripristina i PS.", "I tipi cambiano i danni.", "Puoi fuggire dalla lotta.", "Dopo la vittoria, cattura." },
    { "Scorri per cambiare pagina.", "Tocca un Pokemon: la scheda.", "Pokeball: gia ottenuto.", "Una stella indica Shiny.", "Uno ottenuto puo seguirti.", "Cornici: menu Schermo." },
    { "Scegli 15, 30 o 60 min.", "Partire consuma energia.", "Il Pokemon resta disponibile.", "Torna a ritirare un oggetto.", "Fino a 3 per ogni oggetto.", "Usa gli oggetti dallo zaino." },
  },
  {
    { "Da comida se tiver fome.", "Da banho quando esta sujo.", "Jogar aumenta a alegria.", "Carinho reforca o laco.", "Bagas ficam em Comida.", "Diario: cumpre 3 metas." },
    { "Dormir recupera energia.", "A luz controla o sono.", "PWR curto apaga o ecra.", "Volume no menu Som.", "Tema no menu Tela.", "O jogo guarda-se sozinho." },
    { "Bola: toca na bola.", "Apanha: toca nos icones.", "Memo: repete as cores.", "Limpa: toca nas manchas.", "Tipo: escolhe o tipo certo.", "Joga para bater recordes." },
    { "Escolhe um ataque.", "Desvia para evitar golpes.", "Descanso recupera PS.", "Os tipos mudam o dano.", "Podes fugir do combate.", "Depois de vencer, apanha." },
    { "Desliza para mudar pagina.", "Toca num Pokemon: a ficha.", "Pokeball: ja foi obtido.", "A estrela indica Shiny.", "Um obtido pode seguir-te.", "Molduras: menu Tela." },
    { "Escolhe 15, 30 ou 60 min.", "Sair gasta energia.", "O Pokemon fica disponivel.", "Volta para recolher o item.", "Ate 3 de cada objeto.", "Usa os itens da mochila." },
  },
};

void renderHelp() {
  helpDirty = false;
  gfx->fillScreen(uiBg());
  uint8_t lang = (gLang < LANG_COUNT) ? (uint8_t)gLang : (uint8_t)LANG_EN;
  if (helpPage >= HELP_VISIBLE_COUNT) helpPage = 0;

  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  const char *h = HELP_WORD[lang];
  gfx->setCursor(CX - strlen(h) * 9, 36);
  gfx->print(h);

  gfx->setTextSize(2);
  gfx->setTextColor(UI_BAR_BAD);
  const bool testPage = helpPage >= HELP_PAGE_COUNT;
  const char *title = testPage ? "MOT DE PASSE" : HELP_TITLES[lang][helpPage];
  gfx->setCursor(CX - strlen(title) * 6, 76);
  gfx->print(title);

  gfx->setTextColor(uiInk());
  for (uint8_t i = 0; !testPage && i < HELP_LINE_COUNT; i++) {
    const char *line = HELP_LINES[lang][helpPage][i];
    gfx->setCursor(CX - strlen(line) * 6, 116 + i * 34);
    gfx->print(line);
  }

  char pg[12];
#ifdef POKETAMA_TEST_MENU
  if (testPage) {
    const char *labels[]={"OUVRIR LE CLAVIER","ENERGIE 100%","+3 SUPER BALL","+3 HYPER BALL","+1 MASTER BALL","FINIR EXPEDITION","TOUS LES POKEMON","TOUTES LES ARENES","QUITTER LE TEST"};
    for (int i=0; i<(pet.testSession?8:1); i++) {
      int y=101+i*29;
      const char *label=labels[pet.testSession?i+1:0];
      gfx->fillRoundRect(89,y,288,26,8,uiPanel());
      gfx->setCursor(CX-strlen(label)*6,y+5); gfx->print(label);
    }
    gfx->setTextSize(1);
    gfx->setCursor(143,335);
    gfx->print(pet.testSession?"OK POUR JOUER SANS SAUVER":testPasswordRejected?"MOT DE PASSE INCORRECT":"TEST-2 UNIQUEMENT");
    gfx->setTextSize(2);
  }
#endif
  snprintf(pg, sizeof(pg), "%u/%u", helpPage + 1, HELP_VISIBLE_COUNT);
  gfx->setTextColor(uiSub());
  gfx->setCursor(CX - strlen(pg) * 6, testPage?347:340);
  gfx->print(pg);

  if (helpPage > 0) {
    gfx->fillRoundRect(84, 370, 62, 42, 12, uiPanel());
    gfx->drawRoundRect(84, 370, 62, 42, 12, uiInk());
    gfx->setTextColor(uiInk());
    gfx->setTextSize(2);
    gfx->setCursor(103, 384);
    gfx->print("<<");
  }
  gfx->fillRoundRect(154, 370, 158, 42, 12, UI_BAR_OK);
  gfx->setTextColor(uiContrastText(UI_BAR_OK));
  gfx->setTextSize(2);
  const char *ok = HELP_OK[lang];
  gfx->setCursor(154 + (158 - (int)strlen(ok) * 12) / 2, 384);
  gfx->print(ok);
  if (helpPage + 1 < HELP_VISIBLE_COUNT) {
    gfx->fillRoundRect(320, 370, 62, 42, 12, uiPanel());
    gfx->drawRoundRect(320, 370, 62, 42, 12, uiInk());
    gfx->setTextColor(uiInk());
    gfx->setCursor(339, 384);
    gfx->print(">>");
  }
  gfx->flush();
}

void openHelp() {
  helpPage = 0;
  helpOpen = true;
  clockOpen = false;
  helpDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void helpTap(int16_t x, int16_t y) {
#ifdef POKETAMA_TEST_MENU
  if (helpPage==HELP_PAGE_COUNT) {
    if (x>=89 && x<=377 && y>=101 && y<333 && (y-101)%29<26) {
      uint8_t slot=(y-101)/29;
      if (!pet.testSession) {
        if (slot==0) {
          openKeyboard(); nameLen=0; nameBuf[0]=0;
          testPasswordInput=true; testPasswordRejected=false;
        }
      } else {
        if (slot==0) pet.energy=100;
        if (slot>=1 && slot<=3) {
          uint8_t &stock=pet.captureBalls[slot-1];
          int count=stock+(slot==3?1:3);
          stock=count>99?99:count;
        }
        if (slot==4 && pet.expeditionEndEpoch) pet.expeditionEndEpoch=expeditionNowEpoch();
        if (slot==5) {
          for(int dex=1; dex<=DEX_COUNT; ++dex) {
            uint8_t bit=1U<<((dex-1)&7);
            pet.dexCaught[(dex-1)>>3]|=bit;
            pet.dexReg[(dex-1)>>3]|=bit;
          }
          galleryDirty=cardDirty=true;
        }
        if (slot==6) testArenaUnlock=true;
        if (slot==7) { ESP.restart(); return; }
        helpDirty=true;
        sfxPlay(SFX_ITEM_USE);
      }
      lockTouchBrief();
      return;
    }
  }
#endif
  if (y >= 364 && y <= 420) {
    if (x >= 84 && x <= 146 && helpPage > 0) {
      helpPage--;
      helpDirty = true;
      sfxPlay(SFX_MENU);
      return;
    }
    if (x >= 320 && x <= 382 && helpPage + 1 < HELP_VISIBLE_COUNT) {
      helpPage++;
      helpDirty = true;
      sfxPlay(SFX_MENU);
      return;
    }
    if (x >= 154 && x <= 312) {
      helpOpen = false;
      clockOpen = true;
      clockDirty = true;
      lockTouchBrief();
      sfxPlay(SFX_TAP);
      return;
    }
  }
  if (x > CX && helpPage + 1 < HELP_VISIBLE_COUNT) { helpPage++; helpDirty = true; sfxPlay(SFX_MENU); return; }
  if (x < CX && helpPage > 0) { helpPage--; helpDirty = true; sfxPlay(SFX_MENU); return; }
}

const char *frameTemplateName(uint8_t frame) {
  static const StrId NAMES[] = {
    S_FRAME_NONE, S_FRAME_CLASSIC, S_FRAME_POKEBALL,
    S_FRAME_GOLD, S_FRAME_SILVER, S_FRAME_NEON
  };
  return frame < 6 ? T(NAMES[frame]) : T(S_FRAME_NONE);
}

void drawSettingsRow(int x, int y, int w, int h, const char *label, const char *value, bool selected=false) {
  uint16_t fill = selected ? C565(0x43,0x2f,0x75) : uiPanel();
  gfx->fillRoundRect(x,y,w,h,12,fill);
  gfx->drawRoundRect(x,y,w,h,12, selected ? C565(0xa8,0x7d,0xff) : uiLine());
  int valueLen=(value && value[0]) ? (int)strlen(value) : 1;
  uint8_t textScale=((int)strlen(label)*12 + valueLen*12 + 46 <= w) ? 2 : 1;
  int textY=y+(h-8*textScale)/2;
  gfx->setTextColor(selected ? UI_WHITE : uiInk());
  gfx->setTextSize(textScale);
  gfx->setCursor(x+14,textY);
  gfx->print(label);
  if (value && value[0]) {
    int vw=(int)strlen(value)*6*textScale;
    uint16_t valueInk=darkMode ? C565(0xd8,0xdf,0xf2) : C565(0x32,0x38,0x44);
    gfx->setTextColor(selected ? UI_WHITE : valueInk);
    gfx->setCursor(x+w-vw-14,textY);
    gfx->print(value);
  } else {
    uint16_t valueInk=darkMode ? C565(0xd8,0xdf,0xf2) : C565(0x32,0x38,0x44);
    gfx->setTextColor(selected ? UI_WHITE : valueInk);
    gfx->setCursor(x+w-18*textScale,textY);
    gfx->print(">");
  }
}

static const char *displayFrameLabel() {
  static const char *const L[LANG_COUNT]={"MARCO","FRAME","CADRE","RAHMEN","CORNICE","MOLDURA"};
  return L[gLang];
}

static const char *displayBoxLabel() {
  static const char *const L[LANG_COUNT]={"CAJA","BOX","BOITE","BOX","BOX","CAIXA"};
  return L[gLang];
}

static const char *displayArenaLabel() {
  static const char *const L[LANG_COUNT]={"ARENAS","GYMS","ARENES","ARENEN","PALESTRE","ARENAS"};
  return L[gLang<LANG_COUNT?gLang:LANG_EN];
}

void drawSettingsTitle(const char *title);

void drawBoxBackgroundAsset(uint8_t style,int x0,int y0,int scale) {
  if(style>=BOX_BG_COUNT) style=0;
  constexpr int BOX_BG_W=150, BOX_BG_H=108;
  const SceneArt asset=sceneArt(SceneBox,style);
  if(!asset) { gfx->fillRect(x0,y0,BOX_BG_W*scale,BOX_BG_H*scale,C565(0x8c,0xbe,0x78)); return; }
  uint32_t pixel=0;
  for(uint32_t i=0;i+1<asset.size;i+=2) {
    uint8_t count=pgm_read_byte(&asset.data[i]);
    uint16_t color=pgm_read_word(&asset.pal[pgm_read_byte(&asset.data[i+1])]);
    while(count--) {
      int x=(int)(pixel%BOX_BG_W), y=(int)(pixel/BOX_BG_W);
      gfx->fillRect(x0+x*scale,y0+y*scale,scale,scale,color);
      pixel++;
    }
  }
}

void renderFrameSettings() {
  clockDirty=false;
  gfx->fillScreen(uiBg());

  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  const char *title=displayFrameLabel();
  gfx->setCursor(CX-(int)strlen(title)*9,38);
  gfx->print(title);

  // MODE : rouge coordonné à la Poké Ball en thème sombre.
  uint16_t modeFill = darkMode ? C565(0x8f,0x0f,0x19) : uiPanel();
  uint16_t modeLine = darkMode ? C565(0xff,0x28,0x38) : uiLine();
  gfx->fillRoundRect(64,88,338,48,12,modeFill);
  gfx->drawRoundRect(64,88,338,48,12,modeLine);
  gfx->setTextColor(darkMode ? UI_WHITE : uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(78,100);
  gfx->print(T(S_MODE_LABEL));
  const char *modeTxt = darkMode ? T(S_DARK) : T(S_LIGHT);
  gfx->setCursor(388-(int)strlen(modeTxt)*12,100);
  gfx->print(modeTxt);

  // Grande prévisualisation réelle du cadre.
  gfx->fillRoundRect(76,154,314,196,20,uiPanel2());
  gfx->drawRoundRect(76,154,314,196,20,
                     darkMode ? C565(0xff,0x28,0x38) : uiLine());
  drawCollectionFrame(CX,244,76,pet.collectionFrame);

  // Poké Ball propre, sans débordement du blanc.
  drawCleanPokeball(CX,244,30);

  uint8_t unlocked=pet.unlockedCollectionFrameCount();
  const char *fn=frameTemplateName(pet.collectionFrame);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(CX-(int)strlen(fn)*6,310);
  gfx->print(fn);

  char count[18];
  snprintf(count,sizeof(count),"%u/%u",(unsigned)(pet.collectionFrame+1),(unsigned)unlocked);
  gfx->setTextColor(uiSub());
  gfx->setTextSize(1);
  gfx->setCursor(CX-(int)strlen(count)*3,334);
  gfx->print(count);

  // Flèches de choix.
  gfx->fillRoundRect(82,218,52,52,14,uiPanel());
  gfx->drawRoundRect(82,218,52,52,14,
                     darkMode ? C565(0xff,0x28,0x38) : uiLine());
  gfx->fillRoundRect(332,218,52,52,14,uiPanel());
  gfx->drawRoundRect(332,218,52,52,14,
                     darkMode ? C565(0xff,0x28,0x38) : uiLine());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(98,229); gfx->print("<");
  gfx->setCursor(348,229); gfx->print(">");

  char langVal[10];
  snprintf(langVal,sizeof(langVal),"%s",LANG_CODES[gLang]);
  drawSettingsRow(64,352,164,38,T(S_LANG_LABEL),langVal,false);
  drawSettingsRow(238,352,164,38,T(S_POWER_SAVE_LABEL),powerSave ? T(S_ON) : T(S_OFF),powerSave);

  gfx->fillRoundRect(128,398,210,40,14,UI_BAR_OK);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(2);
  gfx->setCursor(CX-12,410);
  gfx->print("OK");
  gfx->flush();
}

void renderDisplaySettings() {
  clockDirty=false; gfx->fillScreen(uiBg());
  drawSettingsTitle(T(S_DISPLAY_LABEL));
  drawSettingsRow(64,76,338,42,T(S_MODE_LABEL),darkMode?T(S_DARK):T(S_LIGHT),darkMode);
  drawSettingsRow(64,126,338,42,displayFrameLabel(),frameTemplateName(pet.collectionFrame),false);
  char boxVal[12]; snprintf(boxVal,sizeof(boxVal),"%u/16",(unsigned)(pet.boxBackground+1));
  drawSettingsRow(64,176,338,42,displayBoxLabel(),boxVal,false);
  drawSettingsRow(64,226,338,42,displayArenaLabel(),showHomeGym?T(S_ON):T(S_OFF),showHomeGym);
  char langVal[10]; snprintf(langVal,sizeof(langVal),"%s",LANG_CODES[gLang]);
  drawSettingsRow(64,276,164,38,T(S_LANG_LABEL),langVal,false);
  drawSettingsRow(238,276,164,38,T(S_POWER_SAVE_LABEL),powerSave?T(S_ON):T(S_OFF),powerSave);
  gfx->fillRoundRect(128,342,210,46,14,UI_BAR_OK);
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2); gfx->setCursor(CX-12,356); gfx->print("OK");
  gfx->flush();
}

void renderBoxBackgroundSettings() {
  clockDirty=false; gfx->fillScreen(uiBg());
  drawSettingsTitle(displayBoxLabel());
  gfx->fillRoundRect(72,82,322,270,18,uiPanel2());
  gfx->drawRoundRect(72,82,322,270,18,uiLine());
  drawBoxBackgroundAsset(boxBgPreview,83,104,2);
  gfx->fillRoundRect(82,188,52,52,14,uiPanel());
  gfx->fillRoundRect(332,188,52,52,14,uiPanel());
  gfx->setTextColor(uiInk()); gfx->setTextSize(3);
  gfx->setCursor(98,199); gfx->print("<"); gfx->setCursor(348,199); gfx->print(">");
  char count[12]; snprintf(count,sizeof(count),"%u/16",(unsigned)(boxBgPreview+1));
  gfx->fillRoundRect(180,314,106,28,9,uiPanel());
  gfx->setTextColor(uiInk()); gfx->setTextSize(1);
  gfx->setCursor(CX-(int)strlen(count)*3,324); gfx->print(count);
  gfx->fillRoundRect(128,374,210,46,14,UI_BAR_OK);
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
  const char *valid=T(S_VALIDATE); gfx->setCursor(CX-(int)strlen(valid)*6,388); gfx->print(valid);
  gfx->flush();
}

void drawSettingsTitle(const char *title) {
  gfx->setTextColor(uiInk()); gfx->setTextSize(3);
  gfx->setCursor(CX-(int)strlen(title)*9,38); gfx->print(title);
}

void renderTimeSettings() {
  clockDirty=false; gfx->fillScreen(uiBg());
  uint16_t timeInk=darkMode ? UI_WHITE : UI_INK;
  gfx->setTextColor(timeInk); gfx->setTextSize(3);
  gfx->setCursor(CX-(int)strlen(T(S_SET_TIME))*9,62); gfx->print(T(S_SET_TIME));
  char t[8]; snprintf(t,sizeof(t),"%02d:%02d",clockH,clockM);
  gfx->setTextColor(timeInk); gfx->setTextSize(5);
  gfx->setCursor(CX-75,120); gfx->print(t);
  gfx->setTextColor(timeInk); gfx->setTextSize(1);
  gfx->setCursor(116,196); gfx->print(T(S_HOUR));
  gfx->setCursor(290,196); gfx->print(T(S_MIN));
  drawClockBtn(90,216,"-"); drawClockBtn(158,216,"+");
  drawClockBtn(248,216,"-"); drawClockBtn(316,216,"+");
  gfx->fillRoundRect(108,342,250,50,14,UI_BAR_OK);
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
  gfx->setCursor(CX-(int)strlen(T(S_VALIDATE))*6,358); gfx->print(T(S_VALIDATE));
  gfx->flush();
}

void renderSoundSettings() {
  clockDirty=false; gfx->fillScreen(uiBg());
  drawSettingsTitle(T(S_SOUND_LABEL));
  static const char *const musicLabels[LANG_COUNT]={"MUSICA","MUSIC","MUSIQUE","MUSIK","MUSICA","MUSICA"};
  drawSettingsRow(64,76,338,48,musicLabels[gLang<LANG_COUNT?gLang:LANG_EN],
                  audioMusicEnabled()?T(S_ON):T(S_OFF),audioMusicEnabled());
  static const char *const volumeLabels[LANG_COUNT]={"VOLUMEN","VOLUME","VOLUME","LAUTSTARKE","VOLUME","VOLUME"};
  char volumeText[8]; snprintf(volumeText,sizeof(volumeText),"%u%%",(unsigned)audioVolume());
  gfx->setTextColor(uiInk()); gfx->setTextSize(2); gfx->setCursor(72,158); gfx->print(volumeLabels[gLang<LANG_COUNT?gLang:LANG_EN]);
  gfx->setCursor(350,158); gfx->print(volumeText);
  gfx->fillRoundRect(72,196,322,28,14,uiPanel());
  gfx->fillRoundRect(76,200,(int)(314UL*audioVolume()/100UL),20,10,UI_BAR_OK);
  gfx->drawRoundRect(72,196,322,28,14,uiLine());
  int knobX=76+(int)(314UL*audioVolume()/100UL);
  gfx->fillCircle(knobX,210,13,UI_WHITE); gfx->drawCircle(knobX,210,13,uiInk());
  gfx->setTextColor(uiSub()); gfx->setTextSize(1);
  gfx->setCursor(72,240); gfx->print("0"); gfx->setCursor(372,240); gfx->print("100");
  gfx->fillRoundRect(128,360,210,46,14,UI_BAR_OK);
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
  gfx->setCursor(CX-12,374); gfx->print("OK");
  gfx->flush();
}

void renderResetSettings() {
  clockDirty=false; gfx->fillScreen(uiBg());
  drawSettingsTitle(T(S_RESET));
  gfx->fillRoundRect(58,104,350,156,18,darkMode ? C565(0x42,0x0d,0x14) : C565(0xff,0xe6,0xe8));
  gfx->drawRoundRect(58,104,350,156,18,C565(0xff,0x35,0x45));
  gfx->setTextColor(darkMode ? UI_WHITE : C565(0x75,0x08,0x12));
  const char *warning=T(S_RESET_WARNING);
  uint8_t warnScale=strlen(warning)>28 ? 1 : 2;
  gfx->setTextSize(warnScale);
  gfx->setCursor(CX-(int)strlen(warning)*3*warnScale,136); gfx->print(warning);
  gfx->setTextSize(1); gfx->setTextColor(darkMode ? UI_WHITE : uiInk());
  gfx->setCursor(196,184); gfx->print("microSD OK");
  gfx->fillRoundRect(72,300,322,54,15,C565(0xd8,0x18,0x2b));
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
  const char *confirm=T(S_RESET_CONFIRM);
  gfx->setCursor(CX-(int)strlen(confirm)*6,318); gfx->print(confirm);
  gfx->fillRoundRect(128,374,210,44,14,uiPanel());
  gfx->drawRoundRect(128,374,210,44,14,uiLine());
  gfx->setTextColor(uiInk());
  gfx->setCursor(CX-(int)strlen(T(S_LAN_CANCEL))*6,388); gfx->print(T(S_LAN_CANCEL));
  gfx->flush();
}

void renderClock() {
  if (settingsPage==1) { renderDisplaySettings(); return; }
  if (settingsPage==2) { renderSoundSettings(); return; }
  if (settingsPage==3) { renderTimeSettings(); return; }
  if (settingsPage==4) { renderResetSettings(); return; }
  if (settingsPage==5) { renderFrameSettings(); return; }
  if (settingsPage==6) { renderBoxBackgroundSettings(); return; }

  clockDirty=false;
  gfx->fillScreen(uiBg());

  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  const char *title=T(S_SETTINGS);
  gfx->setCursor(CX-(int)strlen(title)*9,34);
  gfx->print(title);

  // Heure compacte.
  drawSettingsRow(58,88,350,50,T(S_SET_TIME),"",false);

  // Paramètres principaux sous forme de cartes propres.
  drawSettingsRow(58,148,350,50,T(S_DISPLAY_LABEL),"",false);
  drawSettingsRow(58,208,350,50,T(S_SOUND_LABEL),"",false);
  drawSettingsRow(58,268,350,50,T(S_RESET),"",false);

  gfx->fillRoundRect(58,342,154,46,14,uiPanel());
  gfx->drawRoundRect(58,342,154,46,14,uiLine());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  const char *hw=HELP_WORD[gLang];
  gfx->setCursor(58+(154-(int)strlen(hw)*12)/2,356);
  gfx->print(hw);

  gfx->fillRoundRect(226,342,182,46,14,UI_BAR_OK);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(3);
  gfx->setCursor(299,352);
  gfx->print("OK");
  gfx->flush();
}

void clockTap(int16_t x,int16_t y) {
  if (settingsPage==2) {
    if (y>=352 && y<=420) {
      settingsPage=0; clockDirty=true; sfxPlay(SFX_TAP); lockTouchBrief(); return;
    }
    if (x>=54 && x<=412 && y>=68 && y<=132) {
      audioSetMusicEnabled(!audioMusicEnabled());
      clockDirty=true;
      sfxPlay(SFX_LEVEL);
      return;
    }
    if (x>=58 && x<=408 && y>=174 && y<=250) {
      int value=(int32_t)(x-76)*100/314;
      audioSetVolume((uint8_t)constrain(value,0,100));
      clockDirty=true; if(audioEnabled()) sfxPlay(SFX_LEVEL); return;
    }
    return;
  }
  if (settingsPage==3) {
    if (y>=204 && y<=286) {
      if (x>=80 && x<154) clockH=(clockH+23)%24;
      else if (x>=154 && x<232) clockH=(clockH+1)%24;
      else if (x>=238 && x<312) clockM=(clockM+59)%60;
      else if (x>=312 && x<386) clockM=(clockM+1)%60;
      clockDirty=true; return;
    }
    if (x>=96 && x<=370 && y>=330 && y<=404) { applyClock(); return; }
    return;
  }
  if (settingsPage==4) {
    if (x>=116 && x<=350 && y>=364 && y<=430) {
      settingsPage=0; clockDirty=true; sfxPlay(SFX_TAP); lockTouchBrief(); return;
    }
    if (x>=60 && x<=406 && y>=286 && y<=366) {
      pet.factoryReset(); delay(120); ESP.restart(); return;
    }
    return;
  }
  if (settingsPage==6) {
    if (x>=112 && x<=354 && y>=362 && y<=432) {
      pet.setBoxBackground(boxBgPreview); settingsPage=1; clockDirty=true;
      sfxPlay(SFX_TAP); lockTouchBrief(); return;
    }
    if (y>=168 && y<=260) {
      if (x>=68 && x<=154) boxBgPreview=boxBgPreview==0?BOX_BG_COUNT-1:boxBgPreview-1;
      else if (x>=312 && x<=398) boxBgPreview=(uint8_t)((boxBgPreview+1)%BOX_BG_COUNT);
      else return;
      pet.boxBackground=boxBgPreview; // application immédiate, sans redémarrage
      cardDirty=true;
      clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
    }
    return;
  }
  if (settingsPage==5) {
    if (x>=118 && x<=348 && y>=388 && y<=448) {
      settingsPage=1; clockDirty=true; sfxPlay(SFX_TAP); lockTouchBrief(); return;
    }
    uint8_t count=pet.unlockedCollectionFrameCount();
    if (y>=204 && y<=282 && count>0) {
      if (x>=68 && x<=150) {
        uint8_t next=pet.collectionFrame==0 ? count-1 : pet.collectionFrame-1;
        pet.setCollectionFrame(next); clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
      }
      if (x>=316 && x<=398) {
        uint8_t next=(uint8_t)((pet.collectionFrame+1)%count);
        pet.setCollectionFrame(next); clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
      }
    }
    return;
  }
  if (settingsPage==1) {
    if (x>=118 && x<=348 && y>=330 && y<=410) {
      settingsPage=0; clockDirty=true; sfxPlay(SFX_TAP); lockTouchBrief(); return;
    }
    if (x>=54 && x<=412 && y>=68 && y<=122) {
      setDarkMode(!darkMode); clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
    }
    if (x>=54 && x<=412 && y>=122 && y<=172) {
      settingsPage=5; clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
    }
    if (x>=54 && x<=412 && y>=172 && y<=222) {
      boxBgPreview=pet.boxBackground; settingsPage=6; clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
    }
    if (x>=54 && x<=412 && y>=222 && y<=272) {
      setHomeGymVisible(!showHomeGym); clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
    }
    if (y>=272 && y<=326) {
      if (x>=54 && x<=232) setLang((Lang)((gLang+1)%LANG_COUNT));
      else if (x>=232 && x<=412) setPowerSave(!powerSave);
      clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief(); return;
    }
    return;
  }

  if (x>=48 && x<=418 && y>=78 && y<=142) { settingsPage=3; clockDirty=true; sfxPlay(SFX_MENU); return; }
  if (x>=48 && x<=418 && y>=142 && y<=202) { settingsPage=1; clockDirty=true; sfxPlay(SFX_MENU); return; }
  if (x>=48 && x<=418 && y>=202 && y<=262) { settingsPage=2; clockDirty=true; sfxPlay(SFX_MENU); return; }
  if (x>=48 && x<=418 && y>=262 && y<=326) { settingsPage=4; clockDirty=true; sfxPlay(SFX_MENU); return; }
  if (x>=48 && x<=220 && y>=332 && y<=400) { openHelp(); return; }
  if (x>=220 && x<=420 && y>=332 && y<=400) { clockOpen=false; settingsPage=0; markUiDirty(); lockTouchBrief(); return; }
}

// llama + numero de racha arriba a la izquierda
void drawStreakBadge() {
  if (pet.streak < 1) return;
  int x = 26, y = 16;
  gfx->fillTriangle(x + 8, y, x + 1, y + 17, x + 15, y + 17, UI_BAR_BAD);
  gfx->fillTriangle(x + 8, y + 7, x + 4, y + 17, x + 12, y + 17, UI_BAR_WARN);
  char s[6];
  snprintf(s, sizeof(s), "%u", pet.streak);
  gfx->setTextColor(inkColor());
  gfx->setTextSize(2);
  gfx->setCursor(x + 22, y + 2);
  gfx->print(s);
}

// banner temporal: medalla nueva o hito de racha
void drawCelebration() {
  const char *l1 = nullptr, *l2 = nullptr;
  char buf[20];
  if (pet.showMedal()) {
    for (int i = 0; i < MED_COUNT; i++)
      if (pet.newMedal & (1 << i)) { l2 = medalName(i); break; }
    l1 = T(S_MEDAL_BANNER);
  } else if (pet.showDexReward()) {
    l1 = T(S_NEW_FRAME);
    l2 = T((StrId)(S_RANK_TRAINER + pet.collectionRank()));
  } else if (pet.showMilestone()) {
    snprintf(buf, sizeof(buf), T(S_STREAK_DAYS_FMT), pet.streak);
    l1 = T(S_GREAT);
    l2 = buf;
  }
  if (!l1) return;
  gfx->fillRoundRect(73, 150, 320, 96, 16, UI_BAR_WARN);
  gfx->drawRoundRect(73, 150, 320, 96, 16, uiInk());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(l1) * 9, 176);
  gfx->print(l1);
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(l2) * 6, 212);
  gfx->print(l2);
}

uint16_t collectionFrameColor(uint8_t frame) {
  static const uint16_t COLORS[] = {
    UI_TRACK,
    C565(0x8c,0x65,0xd9), // classique violet
    C565(0xff,0x1e,0x2d), // pokeball rouge vif
    C565(0xf1,0xc2,0x45), // or
    C565(0xc4,0xcc,0xda), // argent
    C565(0x47,0xdc,0xff), // neon cyan
  };
  return COLORS[frame < 6 ? frame : 0];
}

void drawFrameMiniBall(int cx,int cy,int r) {
  uint16_t red   = C565(0xff,0x1e,0x2d);
  uint16_t black = C565(0x0b,0x0c,0x10);
  uint16_t white = C565(0xf8,0xf8,0xf6);
  uint16_t grey  = C565(0xd4,0xd8,0xe0);

  // Disque rouge complet.
  gfx->fillCircle(cx,cy,r,red);

  // Demi-disque blanc réellement contenu dans le cercle.
  // Pour chaque ligne Y du bas, on calcule la demi-largeur du cercle.
  for (int dy=0; dy<=r; dy++) {
    int yy = cy + dy;
    int xx = (int)sqrtf((float)(r*r - dy*dy));
    gfx->drawFastHLine(cx-xx, yy, xx*2+1, white);
  }

  // Ceinture noire parfaitement contenue entre les bords du cercle.
  int band = max(3, r/5);
  for (int dy=-band/2; dy<=band/2; dy++) {
    int yy = cy + dy;
    int rr = r*r - dy*dy;
    if (rr < 0) continue;
    int xx = (int)sqrtf((float)rr);
    gfx->drawFastHLine(cx-xx, yy, xx*2+1, black);
  }

  // Bouton central.
  int outer = max(4, r/3);
  int mid   = max(3, outer-2);
  int inner = max(1, r/7);
  gfx->fillCircle(cx,cy,outer,black);
  gfx->fillCircle(cx,cy,mid,white);
  gfx->fillCircle(cx,cy,inner,grey);

  // Contour final.
  gfx->drawCircle(cx,cy,r,black);
}

void drawCleanPokeball(int cx,int cy,int r) {
  uint16_t red   = C565(0xff,0x1e,0x2d);
  uint16_t black = C565(0x0b,0x0c,0x10);
  uint16_t white = C565(0xf8,0xf8,0xf6);
  uint16_t grey  = C565(0xd4,0xd8,0xe0);

  gfx->fillCircle(cx,cy,r,red);

  // Bas blanc sans aucun débordement hors du cercle.
  for (int dy=0; dy<=r; dy++) {
    int yy = cy + dy;
    int xx = (int)sqrtf((float)(r*r - dy*dy));
    gfx->drawFastHLine(cx-xx, yy, xx*2+1, white);
  }

  // Ceinture centrale noire contenue.
  int band = max(5, r/7);
  for (int dy=-band/2; dy<=band/2; dy++) {
    int yy = cy + dy;
    int rr = r*r - dy*dy;
    if (rr < 0) continue;
    int xx = (int)sqrtf((float)rr);
    gfx->drawFastHLine(cx-xx, yy, xx*2+1, black);
  }

  // Bouton central en trois niveaux.
  int outer = max(8, r/4);
  gfx->fillCircle(cx,cy,outer,black);
  gfx->fillCircle(cx,cy,max(5,outer-3),white);
  gfx->fillCircle(cx,cy,max(2,r/10),grey);

  // Contour externe noir.
  gfx->drawCircle(cx,cy,r,black);
  gfx->drawCircle(cx,cy,r-1,black);
}


void drawFrameSpark(int x,int y,uint16_t c) {
  gfx->drawFastHLine(x-4,y,9,c);
  gfx->drawFastVLine(x,y-4,9,c);
  gfx->fillCircle(x,y,1,UI_WHITE);
}

// Anneau segmenté : visuellement plus riche que le simple cercle violet,
// tout en restant extrêmement léger pour l'ESP32.
void drawSegmentedFrameRing(int cx,int cy,int radius,uint16_t c1,uint16_t c2) {
  const int SEG=24;
  for (int i=0;i<SEG;i++) {
    float a0=(2.0f*PI*i)/SEG;
    float a1=(2.0f*PI*(i+0.62f))/SEG;
    int x0=cx+(int)(cosf(a0)*radius);
    int y0=cy+(int)(sinf(a0)*radius);
    int x1=cx+(int)(cosf(a1)*radius);
    int y1=cy+(int)(sinf(a1)*radius);
    gfx->drawLine(x0,y0,x1,y1,(i&1)?c2:c1);
  }
}

// Cadres conçus pour la vraie zone du Pokémon visible sur l'écran rond.
void drawCollectionFrame(int cx,int cy,int radius,uint8_t frame) {
  if (frame==0) return;

  if (frame==1) { // CLASSIQUE : segments violet/bleu + points lumineux
    uint16_t violet=C565(0x8c,0x65,0xd9);
    uint16_t blue=C565(0x5d,0x8f,0xff);
    drawSegmentedFrameRing(cx,cy,radius,violet,blue);
    gfx->drawCircle(cx,cy,radius-6,lerp565(violet,uiBg(),2,5));
    for (int i=0;i<4;i++) {
      float a=i*(PI/2.0f)+PI/4.0f;
      int px=cx+(int)(cosf(a)*radius);
      int py=cy+(int)(sinf(a)*radius);
      gfx->fillCircle(px,py,4,violet);
      gfx->fillCircle(px,py,2,UI_WHITE);
    }
  } else if (frame==2) { // POKEBALL : rouge / blanc / noir propre
    uint16_t red   = C565(0xff,0x1e,0x2d);
    uint16_t white = C565(0xf8,0xf8,0xf6);
    uint16_t black = C565(0x0b,0x0c,0x10);

    // Anneau rouge principal avec segments blancs contrôlés.
    drawSegmentedFrameRing(cx,cy,radius,red,white);
    gfx->drawCircle(cx,cy,radius-4,black);
    gfx->drawCircle(cx,cy,radius-8,red);

    // 4 Poké Balls propres autour de l'anneau.
    drawFrameMiniBall(cx,cy-radius,8);
    drawFrameMiniBall(cx+radius,cy,8);
    drawFrameMiniBall(cx,cy+radius,8);
    drawFrameMiniBall(cx-radius,cy,8);
  } else if (frame==3) { // OR
    uint16_t gold=C565(0xf1,0xc2,0x45);
    uint16_t amber=C565(0xc7,0x80,0x18);
    drawSegmentedFrameRing(cx,cy,radius,gold,amber);
    gfx->drawCircle(cx,cy,radius-6,amber);
    for (int i=0;i<8;i++) {
      float a=i*(PI/4.0f);
      drawFrameSpark(cx+(int)(cosf(a)*radius),
                     cy+(int)(sinf(a)*radius),gold);
    }
  } else if (frame==4) { // ARGENT
    uint16_t silver=C565(0xc4,0xcc,0xda);
    uint16_t steel=C565(0x68,0x76,0x8d);
    drawSegmentedFrameRing(cx,cy,radius,silver,steel);
    gfx->drawCircle(cx,cy,radius-5,steel);
    gfx->drawCircle(cx,cy,radius-9,silver);
    for (int i=0;i<4;i++) {
      float a=i*(PI/2.0f)+PI/4.0f;
      int px=cx+(int)(cosf(a)*(radius-2));
      int py=cy+(int)(sinf(a)*(radius-2));
      gfx->fillCircle(px,py,4,steel);
      gfx->fillCircle(px,py,2,UI_WHITE);
    }
  } else { // NEON
    uint16_t cyan=C565(0x47,0xdc,0xff);
    uint16_t purple=C565(0xb2,0x63,0xff);
    drawSegmentedFrameRing(cx,cy,radius+2,cyan,purple);
    gfx->drawCircle(cx,cy,radius-3,cyan);
    gfx->drawCircle(cx,cy,radius-7,purple);
    for (int i=0;i<8;i++) {
      float a=i*(PI/4.0f);
      gfx->fillCircle(cx+(int)(cosf(a)*(radius+2)),
                      cy+(int)(sinf(a)*(radius+2)),2,(i&1)?purple:cyan);
    }
  }
}

// medallas en la ficha: badge con etiqueta, color si conseguida
void drawMedalBadge(int x, int y, int i) {
  bool got = pet.hasMedal(1 << i);
  gfx->fillRoundRect(x, y, 100, 24, 6, got ? UI_BAR_OK : UI_TRACK);
  if (!got) gfx->drawRoundRect(x, y, 100, 24, 6, UI_TRACK);
  gfx->setTextColor(got ? UI_BG_DAY : 0x9492);
  gfx->setTextSize(2);
  gfx->setCursor(x + (100 - (int)strlen(medalLabel(i)) * 12) / 2, y + 5);
  gfx->print(medalLabel(i));
}

// Page 0 : fiche principale compacte, portrait a gauche et informations a droite.
void renderCardProfile() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  int nameLen=strlen(nm);
  int nameSize=nameLen<=12?3:2;
  gfx->setTextColor(d.accent);
  gfx->setTextSize(nameSize);
  gfx->setCursor(CX-nameLen*(nameSize==3?9:6),30);
  if(pet.shiny) gfx->print("*");
  gfx->print(nm);

  const char *speciesName=dexName(pet.speciesId);
  gfx->setTextColor(uiSub()); gfx->setTextSize(1);
  gfx->setCursor(CX-(int)strlen(speciesName)*3,62); gfx->print(speciesName);
  gfx->setCursor(CX-(int)strlen(T(S_RENAME_HINT))*3,76); gfx->print(T(S_RENAME_HINT));

  // Portrait isole dans une carte : le sprite ne se melange plus aux valeurs.
  gfx->fillRoundRect(54,94,220,166,18,uiPanel());
  gfx->drawRoundRect(54,94,220,166,18,uiLine());
  drawCollectionFrame(164,174,72,pet.collectionFrame);
  if(pmd.loaded) drawPmdAct(PMD_IDLE,164,232,millis(),true,false,3);

  // Niveau.
  gfx->fillRoundRect(286,94,126,48,12,lerp565(d.accent,uiPanel(),2,5));
  gfx->setTextColor(uiContrastText(lerp565(d.accent,uiPanel(),2,5))); gfx->setTextSize(1);
  gfx->setCursor(300,104); gfx->print(T(S_PROGRESS));
  char levelText[16]; snprintf(levelText,sizeof(levelText),T(S_LVL_FMT),pet.level());
  gfx->setTextSize(2); gfx->setCursor(300,120); gfx->print(levelText);

  // Lien.
  gfx->fillRoundRect(286,150,126,48,12,uiPanel());
  gfx->drawRoundRect(286,150,126,48,12,C565(0xd4,0x52,0x7e));
  gfx->setTextColor(uiSub()); gfx->setTextSize(1); gfx->setCursor(300,160); gfx->print(T(S_VIN));
  char bondText[12]; snprintf(bondText,sizeof(bondText),"%u/100",pet.bond);
  gfx->setTextColor(uiInk()); gfx->setTextSize(2); gfx->setCursor(300,176); gfx->print(bondText);

  // Serie actuelle et meilleur score de combat.
  gfx->fillRoundRect(286,206,126,54,12,uiPanel());
  gfx->drawRoundRect(286,206,126,54,12,UI_BAR_WARN);
  gfx->setTextColor(uiSub()); gfx->setTextSize(1); gfx->setCursor(300,216); gfx->print("SERIE / MAX");
  char streakText[14]; snprintf(streakText,sizeof(streakText),"%u / %u",pet.streak,pet.bestStreak);
  gfx->setTextColor(uiInk()); gfx->setTextSize(2); gfx->setCursor(300,234); gfx->print(streakText);

  const char *berry = !pet.berryKnown ? T(S_BERRY_UNK)
                      : pet.lovesBerry(0) ? T(S_BERRY_RED)
                      : pet.lovesBerry(1) ? T(S_BERRY_BLUE)
                                          : T(S_BERRY_GREEN);
  gfx->fillRoundRect(82,274,302,58,14,uiPanel());
  gfx->drawRoundRect(82,274,302,58,14,uiLine());
  static const char *const berryLabel[LANG_COUNT]={"BAYA","BERRY","BAIE","BEERE","BACCA","BAGA"};
  gfx->setTextColor(uiSub()); gfx->setTextSize(1);
  gfx->setCursor(98,286); gfx->print(berryLabel[gLang<LANG_COUNT?gLang:LANG_EN]);
  gfx->setTextColor(uiInk()); gfx->setTextSize(2);
  gfx->setCursor(98,304); gfx->print(berry);
  char ageText[24]; snprintf(ageText,sizeof(ageText),T(S_AGE_DAYS_FMT),(unsigned long)(pet.ageMinutes/1440));
  gfx->setTextColor(uiSub()); gfx->setTextSize(1);
  gfx->setCursor(278,286); gfx->print(ageText);
}

StrId personalityNameId(PetPersonality p) {
  switch (p) {
    case PERS_PLAYFUL: return S_PERS_PLAYFUL;
    case PERS_BRAVE: return S_PERS_BRAVE;
    case PERS_CALM: return S_PERS_CALM;
    case PERS_LAZY: return S_PERS_LAZY;
    default: return S_PERS_BALANCED;
  }
}

StrId personalityHintId(PetPersonality p) {
  switch (p) {
    case PERS_PLAYFUL: return S_PERS_PLAYFUL_HINT;
    case PERS_BRAVE: return S_PERS_BRAVE_HINT;
    case PERS_CALM: return S_PERS_CALM_HINT;
    case PERS_LAZY: return S_PERS_LAZY_HINT;
    default: return S_PERS_BALANCED_HINT;
  }
}

uint16_t personalityColor(PetPersonality p) {
  switch (p) {
    case PERS_PLAYFUL: return UI_BAR_WARN;
    case PERS_BRAVE: return UI_BAR_BAD;
    case PERS_CALM: return 0x4C98;
    case PERS_LAZY: return 0xB3C8;
    default: return UI_BAR_OK;
  }
}

static constexpr uint8_t REC_BALL   = 0;
static constexpr uint8_t REC_CATCH  = 1;
static constexpr uint8_t REC_MEMO   = 2;
static constexpr uint8_t REC_CLEAN  = 3;
static constexpr uint8_t REC_TYPE   = 4;
static constexpr uint8_t REC_BATTLE = 5;

// Petits sprites pixel-art 16x16 intégrés au firmware.
// '.' = transparent, K=noir, R=rouge, W=blanc, B=bleu,
// Y=jaune, G=vert, P=violet, O=orange, S=gris.
static const char *const REC_SPRITES[6][16] = {
  { // Poké Ball
    ".....KKKKKK.....",
    "...KKRRRRRRKK...",
    "..KRRRRRRRRRRK..",
    ".KRRRRRRRRRRRRK.",
    ".KRRRRRRRRRRRRK.",
    "KRRRRRRRRRRRRRRK",
    "KRRRRRKKKKRRRRRK",
    "KKKKKKKWWKKKKKKK",
    "KWWWWWKWWKWWWWWK",
    "KWWWWWWKKWWWWWWK",
    "KWWWWWWWWWWWWWWK",
    ".KWWWWWWWWWWWWK.",
    ".KWWWWWWWWWWWWK.",
    "..KWWWWWWWWWWK..",
    "...KKWWWWWWKK...",
    ".....KKKKKK....."
  },
  { // Capture / cible
    "......YYYY......",
    "....YYKKKKYY....",
    "...YKKWWWWKKY...",
    "..YKWBBBBBBWKY..",
    ".YKWBBYYYYBBWKY.",
    ".YKWBYYKKYYBWKY.",
    "YKWBYYKWWKYYBWKY",
    "YKWBYKWRRWKYBWKY",
    "YKWBYKWRRWKYBWKY",
    "YKWBYYKWWKYYBWKY",
    ".YKWBYYKKYYBWKY.",
    ".YKWBBYYYYBBWKY.",
    "..YKWBBBBBBWKY..",
    "...YKKWWWWKKY...",
    "....YYKKKKYY....",
    "......YYYY......"
  },
  { // Mémo / carnet
    "...BBBBBBBBBB...",
    "..BKKKKKKKKKKB..",
    "..BWWWWWWWWWWB..",
    "..BWBKKKKKKKWB..",
    "..BWWWWWWWWWWB..",
    "..BWBKKKKKKKWB..",
    "..BWWWWWWWWWWB..",
    "..BWBKKKKKKKWB..",
    "..BWWWWWWWWWWB..",
    "..BWBKKKKKKKWB..",
    "..BWWWWWWWWWWB..",
    "..BWBKKKKKKKWB..",
    "..BWWWWWWWWWWB..",
    "..BKKKKKKKKKKB..",
    "...BBBBBBBBBB...",
    "................"
  },
  { // Nettoyage / étincelles
    ".......Y........",
    ".......Y........",
    ".....YYYYY......",
    ".......Y........",
    ".......Y.....W..",
    "..W..........W..",
    "..W........WWW..",
    "WWWWW.........W.",
    "..W.............",
    "..W....Y........",
    ".......Y........",
    ".....YYYYY......",
    ".......Y........",
    ".......Y........",
    "................",
    "................"
  },
  { // Type / bouclier
    "....PPPPPPPP....",
    "...PKKKKKKKKP...",
    "..PKBBBBBBBBKP..",
    "..PKBBBBBBBBKP..",
    "..PKBBBWWBBBK...",
    "..PKBBBWWBBBK...",
    "..PKBBBWWBBBK...",
    "...KBBBWWBBBK...",
    "...KBBBWWBBBK...",
    "...KBBBWWBBK....",
    "....KBBWWBBK....",
    "....KBBWWBK.....",
    ".....KBWWK......",
    "......KWWK......",
    ".......KK.......",
    "................"
  },
  { // Combat / épées croisées
    "KK..........KK..",
    ".KK........KK...",
    "..KK......KK....",
    "...KK....KK.....",
    "....KK..KK......",
    ".....KKKK.......",
    "......KK........",
    ".....KKKK.......",
    "....KK..KK......",
    "...KK....KK.....",
    "..KK......KK....",
    ".OK........KO...",
    "OO..........OO..",
    ".O..........O...",
    "................",
    "................"
  }
};

uint16_t recordSpriteColor(char c) {
  switch (c) {
    case 'K': return UI_INK;
    case 'R': return UI_BAR_BAD;
    case 'W': return UI_WHITE;
    case 'B': return C565(0x42, 0x86, 0xd8);
    case 'Y': return UI_BAR_WARN;
    case 'G': return UI_BAR_OK;
    case 'P': return C565(0xa8, 0x55, 0xc9);
    case 'O': return C565(0xe0, 0x87, 0x2a);
    case 'S': return UI_TRACK;
    default:  return UI_WHITE;
  }
}

// Dessin par segments horizontaux : bien moins d'appels graphiques qu'un pixel
// après l'autre, et rendu net "sprite" à l'échelle 1.
void drawRecordSprite(int x, int y, uint8_t icon, uint8_t scale = 1) {
  if (icon > REC_BATTLE || scale == 0) return;
  for (int row = 0; row < 16; row++) {
    const char *line = REC_SPRITES[icon][row];
    int col = 0;
    while (col < 16) {
      char c = line[col];
      if (c == '.') { col++; continue; }
      int run = 1;
      while (col + run < 16 && line[col + run] == c) run++;
      gfx->fillRect(x + col * scale, y + row * scale, run * scale, scale, recordSpriteColor(c));
      col += run;
    }
  }
}

void drawPersonalityRecord(int x,int y,const char *label,uint16_t val,uint16_t color,uint8_t icon) {
  const int w=160,h=48;
  gfx->fillRoundRect(x,y,w,h,8,uiPanel());
  gfx->drawRoundRect(x,y,w,h,8,color);

  // Fond clair derrière le sprite : aspect "badge" propre.
  gfx->fillRoundRect(x+8,y+12,24,24,6,lerp565(color, uiPanel(), 1, 5));
  drawRecordSprite(x+12,y+16,icon);

  gfx->setTextColor(color);
  gfx->setTextSize(1);
  gfx->setCursor(x+40,y+7);
  gfx->print(label);

  char num[8];
  snprintf(num,sizeof(num),"%u",val);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(x+40,y+23);
  gfx->print(num);
}

// Page Caractere : uniquement la personnalite et ses deux indicateurs.
void renderCardPersonality() {
  PetPersonality pers=pet.personality(); const char *title=T(S_PERSONALITY); const char *name=T(personalityNameId(pers)); const char *hint=T(personalityHintId(pers)); uint16_t col=personalityColor(pers);
  gfx->setTextColor(uiInk()); gfx->setTextSize(3); gfx->setCursor(CX-strlen(title)*9,38); gfx->print(title);
  gfx->fillRoundRect(62,78,342,70,16,col); gfx->setTextColor(uiContrastText(col)); int nts=(strlen(name)<=10)?3:2; gfx->setTextSize(nts); gfx->setCursor(CX-strlen(name)*(nts==3?9:6),nts==3?96:103); gfx->print(name); gfx->setTextSize(2); gfx->setCursor(CX-strlen(hint)*6,128); gfx->print(hint);
  drawCardStat(180,T(S_VIN),pet.bond,100,C565(0xd4,0x52,0x7e));
  drawCardStat(226,T(S_BAR_JOY),pet.joy,100,UI_BAR_WARN);
}

// Page dediee aux records : six cases larges dans la zone sure du cercle.
void renderCardRecords() {
  const char *title=T(S_RECORDS);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX-(int)strlen(title)*9,44);
  gfx->print(title);
  drawPersonalityRecord(68,94,T(S_GAME_BALL),pet.gameHi,UI_BAR_OK,REC_BALL);
  drawPersonalityRecord(238,94,T(S_GAME_CATCH),pet.catchHi,UI_BAR_WARN,REC_CATCH);
  drawPersonalityRecord(68,154,T(S_GAME_MEMO),pet.memoHi,0x4C98,REC_MEMO);
  drawPersonalityRecord(238,154,T(S_GAME_CLEAN),pet.cleanHi,UI_BAR_OK,REC_CLEAN);
  drawPersonalityRecord(68,214,T(S_GAME_TYPE),pet.typeHi,0xF3B7,REC_TYPE);
  drawPersonalityRecord(238,214,T(S_BATTLE),pet.bestBattleStreak,UI_BAR_BAD,REC_BATTLE);
}

StrId dailyGoalLabelId(uint8_t goalType) {
  switch (goalType) {
    case DAILY_GOAL_CARE: return S_GOAL_CARE;
    case DAILY_GOAL_PLAY: return S_GOAL_PLAY;
    case DAILY_GOAL_BATTLE: return S_BATTLE;
    case DAILY_GOAL_CATCH: return S_GOAL_CATCH;
    case DAILY_GOAL_MEMO: return S_GOAL_MEMO;
    case DAILY_GOAL_FEED: return S_ITEM_SNACK;
    case DAILY_GOAL_CLEAN: return S_GAME_CLEAN;
    default: return S_GOAL_CARE;
  }
}

uint16_t dailyGoalColor(uint8_t goalType) {
  switch (goalType) {
    case DAILY_GOAL_CARE: return C565(0xd4, 0x52, 0x7e);
    case DAILY_GOAL_PLAY: return UI_BAR_WARN;
    case DAILY_GOAL_BATTLE: return UI_BAR_BAD;
    case DAILY_GOAL_CATCH: return UI_BAR_OK;
    case DAILY_GOAL_MEMO: return 0x4C98;
    case DAILY_GOAL_FEED: return C565(0xf0, 0x8a, 0x45);
    case DAILY_GOAL_CLEAN: return C565(0x48, 0xc7, 0xe8);
    default: return UI_INK;
  }
}

uint16_t dailyTextColor() {
  return darkMode ? UI_WHITE : UI_INK;
}

StrId dailyRewardLabelId(ExpeditionItem item) {
  switch (item) {
    case EXP_ITEM_SNACK: return S_ITEM_SNACK;
    case EXP_ITEM_ENERGY: return S_ITEM_ENERGY;
    case EXP_ITEM_CARE: return S_ITEM_CARE;
    case EXP_ITEM_TRAIN: return S_ITEM_TRAIN;
    default: return S_REWARD;
  }
}

void drawDailyGoalRow(int y, uint8_t idx) {
  uint8_t type = pet.dailyGoalType[idx];
  uint8_t target = pet.dailyGoalTarget(type);
  uint8_t progress = pet.dailyGoalProgress[idx] > target ? target : pet.dailyGoalProgress[idx];
  bool done = pet.dailyGoalComplete(idx);
  uint16_t col = dailyGoalColor(type);
  gfx->fillRoundRect(48, y, 370, 58, 14, done ? col : uiPanel());
  gfx->drawRoundRect(48, y, 370, 58, 14, col);
  gfx->setTextSize(2);
  gfx->setTextColor(dailyTextColor());
  gfx->setCursor(68, y + 11);
  gfx->print(T(dailyGoalLabelId(type)));

  char prog[12];
  snprintf(prog, sizeof(prog), "%u/%u", progress, target);
  const char *rightText = done ? T(S_DONE) : prog;
  gfx->setCursor(397 - strlen(rightText) * 12, y + 11);
  gfx->print(rightText);
  gfx->fillRoundRect(68, y + 38, 326, 7, 3, uiLine());
  int fill = target ? (326 * progress) / target : 0;
  if (fill > 0) gfx->fillRoundRect(68, y + 38, fill, 7, 3, col);
}

// pagina 2: objetivos diarios
void renderCardDaily() {
  pet.ensureDailyGoals();
  gfx->setTextColor(dailyTextColor());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_DAILY)) * 9, 32);
  gfx->print(T(S_DAILY));
  const char *phase = T(dayPhaseTextId(currentDayPhase()));
  gfx->setTextColor(dailyTextColor());
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(phase) * 6, 61);
  gfx->print(phase);

  ExpeditionItem reward = pet.dailyRewardItem();
  gfx->fillRoundRect(48, 82, 370, 40, 12, uiPanel());
  gfx->drawRoundRect(48, 82, 370, 40, 12, UI_BAR_WARN);
  gfx->setTextColor(UI_BAR_WARN);
  gfx->setTextSize(2);
  gfx->setCursor(68, 94);
  gfx->print(T(S_REWARD));
  gfx->setTextColor(dailyTextColor());
  gfx->setCursor(174, 94);
  gfx->print(T(dailyRewardLabelId(reward)));
  gfx->setCursor(372, 94);
  gfx->print("+1");

  for (uint8_t i = 0; i < DAILY_GOAL_COUNT; i++) {
    drawDailyGoalRow(136 + i * 66, i);
  }
}

#define BOX_ROWS 8

bool boxComesBefore(int16_t a, int16_t b) {
  if (boxSort == 1) {
    const DexEntry &da = DEX_TBL[a];
    const DexEntry &db = DEX_TBL[b];
    if (da.type1 != db.type1) return da.type1 < db.type1;
    if (da.type2 != db.type2) return da.type2 < db.type2;
  } else if (boxSort == 2) {
    bool ra = pet.isRegistered(a);
    bool rb = pet.isRegistered(b);
    if (ra != rb) return ra;
  }
  return a < b;
}

uint16_t boxBuildList(int16_t *out) {
  uint16_t n = 0;
#if SPRITE_AUDIT_BUILD
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) out[n++] = dex;
#else
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++)
    if (pet.isCaught(dex) && !pet.legacyCaptureWasSent(dex) &&
        pet.isShinyRegistered(dex)==(boxFavoriteView==3)) out[n++] = dex;
#endif
  for (uint16_t i = 1; i < n; i++) {
    int16_t v = out[i];
    int j = i - 1;
    while (j >= 0 && boxComesBefore(v, out[j])) {
      out[j + 1] = out[j];
      j--;
    }
    out[j + 1] = v;
  }
  return n;
}

// Additional identities are kept separate from the legacy care profiles.
static constexpr uint16_t BOX_CAPTURE_LIMIT=1024;
static BoxEntry boxCaptures[BOX_CAPTURE_LIMIT];
static uint16_t boxCaptureCount=0;
static uint32_t boxCaptureRevision=UINT32_MAX;
static bool boxCaptureSd=false;
static void refreshBoxCaptures() {
  if(boxCaptureRevision==CaptureIdentity::revision && boxCaptureSd==sdReady) return;
  boxCaptureRevision=CaptureIdentity::revision;
  boxCaptureSd=sdReady;
  boxCaptureCount=0;
  if(!sdReady) return;
  File dir=SD_MMC.open("/save/captures");
  if(!dir || !dir.isDirectory()) return;
  while(boxCaptureCount<BOX_CAPTURE_LIMIT) {
    File f=dir.openNextFile();
    if(!f) break;
    uint8_t bytes[CaptureIdentity::Size];
    uint64_t id; uint16_t dex; bool shiny;
    if(f.isDirectory() || f.size()!=sizeof(bytes) || f.read(bytes,sizeof(bytes))!=sizeof(bytes) ||
       !CaptureIdentity::decode(bytes,id,dex,shiny)) continue;
    f.close();
    bool sent=pet.captureWasSent(id);
    int16_t current=pet.captureSpecies(id);
    if(current) dex=current;
    bool duplicate=false;
    for(uint16_t i=0;i<boxCaptureCount;i++) if(boxCaptures[i].id==id) { duplicate=true; break; }
    if(!duplicate) boxCaptures[boxCaptureCount++]={int16_t(dex),shiny,id,current!=0,sent};
  }
}
static bool boxExtra(const BoxEntry &entry,uint16_t index) {
  if(entry.sent || entry.shiny!=(boxFavoriteView==3)) return false;
  if(entry.hasProfile) return true;
  if(!pet.isCaught(entry.dex)) return false;
  if(pet.legacyCaptureWasSent(entry.dex)) return true;
  if(entry.shiny!=pet.isShinyRegistered(entry.dex)) return true;
  for(uint16_t i=0;i<index;i++)
    if(boxCaptures[i].dex==entry.dex && boxCaptures[i].shiny==entry.shiny) return true;
  return false; // first matching capture is already represented by the legacy tile
}
static uint16_t boxEntryCount() {
  refreshBoxCaptures();
  int16_t legacy[DEX_COUNT];
  uint16_t count=boxBuildList(legacy);
  for(uint16_t i=0;i<boxCaptureCount;i++) if(boxExtra(boxCaptures[i],i)) ++count;
  return count;
}
uint16_t boxPageCount() {
  uint16_t pages=(boxEntryCount()+BOX_ROWS-1)/BOX_ROWS;
  return pages?pages:1;
}
static BoxEntry boxDisplayedEntryAt(uint16_t index) {
  if(boxFavoriteView==1 || boxFavoriteView==2) {
    int16_t dex=index<8?pet.boxFavoriteAt(boxFavoriteView-1,index):0;
    if(pet.legacyCaptureWasSent(dex)) return {};
    return {dex,dex>0&&pet.isShinyRegistered(dex),0};
  }
  refreshBoxCaptures();
  int16_t list[DEX_COUNT];
  uint16_t n=boxBuildList(list);
  if(index<n) return {list[index],pet.isShinyRegistered(list[index]),0};
  index-=n;
  for(uint16_t i=0;i<boxCaptureCount;i++)
    if(boxExtra(boxCaptures[i],i) && index--==0) return boxCaptures[i];
  return {};
}

const char *boxSortLabel() {
  if (boxSort == 1) return T(S_SORT_TYPE);
  if (boxSort == 2) return T(S_SORT_RAISED);
  return T(S_SORT_DEX);
}

void renderCardBox() {
  bool favorites=boxFavoriteView==1 || boxFavoriteView==2;
  uint16_t pages = favorites ? 1 : boxPageCount();
  if (boxPage >= pages) boxPage = pages - 1;

  gfx->fillRoundRect(108,24,250,72,15,uiPanel());
  gfx->drawRoundRect(108,24,250,72,15,uiLine());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  const char *boxTitle=boxFavoriteView==3?"BOITE SHINY":T(S_BOX);
  gfx->setCursor(CX - strlen(boxTitle) * 9, 36);
  gfx->print(boxTitle);

  char caught[24];
  unsigned boxCount=pet.caughtCount();
  if (!favorites) {
    boxCount=boxEntryCount();
  }
  snprintf(caught, sizeof(caught), T(S_CAUGHT_COUNT_FMT), boxCount);
  gfx->setTextSize(2);
  gfx->setTextColor(uiInk());
  gfx->setCursor(CX-(int)strlen(caught)*6, 76);
  gfx->print(caught);

  if (false) {
    gfx->fillRoundRect(82, 178, 302, 72, 16, uiPanel());
    gfx->drawRoundRect(82, 178, 302, 72, 16, UI_TRACK);
    gfx->setTextColor(uiSub());
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(T(S_NO_CATCHES)) * 6, 207);
    gfx->print(T(S_NO_CATCHES));
    return;
  }

  // Le décor personnalisé de la Boîte s'arrête à la séparation. La navigation
  // générale reprend ensuite le fond standard, clair ou sombre selon le thème.
  gfx->fillRect(0,355,466,111,uiBg());
  gfx->fillRect(0,350,466,5,UI_INK);

  // Grille 4x2 de mini-sprites captures, adaptee au cercle 1,75 pouce.
  for (uint8_t i = 0; i < BOX_ROWS; i++) {
    BoxEntry entry=boxDisplayedEntryAt(boxPage*BOX_ROWS+i);
    int16_t dex=entry.dex;
    if (dex <= 0) continue;
    const DexEntry &d = DEX_TBL[dex];
    int col = i % 4, row = i / 4;
    int x = 81 + col * 78, y = 109 + row * 74;
    gfx->fillRoundRect(x, y, 70, 70, 10, uiPanel());
    gfx->drawRoundRect(x, y, 70, 70, 10, d.accent);
    const bool shinyEntry=entry.shiny;
    const uint8_t *thumb = (shinyEntry ? shinyThumbs : thumbs).get(dex);
    if (!thumb && shinyEntry) {
      PmdMon preview;
      if (preview.load(dex,true)) drawBattlePmd(preview,dex,x+35,y+60,48,false,false);
      else thumb=thumbs.get(dex);
      preview.unload();
    }
    if (thumb) drawMiniature(thumb, x + 35, y + 35, 66, 2, false);
    if (shinyEntry) {
      gfx->setTextColor(UI_BAR_WARN);
      gfx->setTextSize(1);
      gfx->setCursor(x + 57, y + 5);
      gfx->print("*");
    }
  }

  // Deux équipes favorites de huit Pokémon. Un second appui sur l'équipe
  // active revient à la Boîte complète ; l'ajout se fait depuis la popup.
  uint16_t fav1Bg = boxFavoriteView == 1 ? UI_BAR_WARN : uiPanel();
  uint16_t fav2Bg = boxFavoriteView == 2 ? UI_BAR_WARN : uiPanel();
  gfx->fillRoundRect(82,258,94,40,11,fav1Bg);
  gfx->fillRoundRect(186,258,94,40,11,fav2Bg);
  gfx->drawRoundRect(82,258,94,40,11,boxFavoriteView==1?UI_BAR_WARN:uiLine());
  gfx->drawRoundRect(186,258,94,40,11,boxFavoriteView==2?UI_BAR_WARN:uiLine());
  const uint16_t shinyBg=boxFavoriteView==3?UI_BAR_WARN:uiPanel();
  gfx->fillRoundRect(290,258,94,40,11,shinyBg);
  gfx->drawRoundRect(290,258,94,40,11,uiLine());
  char fav1[20],fav2[20];
  snprintf(fav1,sizeof(fav1),tr6("EQUIPO 1 %u/8","TEAM 1 %u/8","FAVORI 1 %u/8","TEAM 1 %u/8","TEAM 1 %u/8","EQUIPE 1 %u/8"),pet.boxFavoriteCount(0));
  snprintf(fav2,sizeof(fav2),tr6("EQUIPO 2 %u/8","TEAM 2 %u/8","FAVORI 2 %u/8","TEAM 2 %u/8","TEAM 2 %u/8","EQUIPE 2 %u/8"),pet.boxFavoriteCount(1));
  gfx->setTextSize(1);
  gfx->setTextColor(uiContrastText(fav1Bg));
  gfx->setCursor(129-(int)strlen(fav1)*3,274); gfx->print(fav1);
  gfx->setTextColor(uiContrastText(fav2Bg));
  gfx->setCursor(233-(int)strlen(fav2)*3,274); gfx->print(fav2);
  gfx->setTextColor(uiContrastText(shinyBg));
  const char *shinyTab=boxFavoriteView==3?"NORMAL":"* SHINY";
  gfx->setCursor(337-(int)strlen(shinyTab)*3,274); gfx->print(shinyTab);

  uint16_t prevBg = !favorites && boxPage > 0 ? UI_TRACK : C565(0xe4, 0xe8, 0xee);
  uint16_t nextBg = !favorites && boxPage + 1 < pages ? UI_TRACK : C565(0xe4, 0xe8, 0xee);
  gfx->fillRoundRect(76, 306, 94, 38, 11, prevBg);
  gfx->fillRoundRect(296, 306, 94, 38, 11, nextBg);
  gfx->setTextSize(3);
  gfx->setTextColor(uiContrastText(prevBg));
  gfx->setCursor(111, 315);
  gfx->print("<");
  gfx->setTextColor(uiContrastText(nextBg));
  gfx->setCursor(331, 315);
  gfx->print(">");
  char pg[16];
  if (favorites) snprintf(pg,sizeof(pg),tr6("EQUIPO %u","TEAM %u","FAVORI %u","TEAM %u","TEAM %u","EQUIPE %u"),boxFavoriteView);
  else snprintf(pg, sizeof(pg), T(S_PAGE_FMT), boxPage + 1, pages);
  gfx->setTextColor(uiSub());
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(pg) * 6, 318);
  gfx->print(pg);

  if(boxSelectionDex>0) {
    gfx->fillRoundRect(62,76,342,286,20,C565(0x16,0x22,0x35));
    gfx->drawRoundRect(62,76,342,286,20,DEX_TBL[boxSelectionDex].accent);
    const char *name=dexName(boxSelectionDex);
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(3);
    gfx->setCursor(CX-(int)strlen(name)*9,94); gfx->print(name);
    if(galleryPmd.loaded) drawPmdActM(galleryPmd,PMD_IDLE,CX,247,0,true,false,3,boxSelectionDex);
    else {
      const uint8_t *thumb=(boxSelectionShiny?shinyThumbs:thumbs).get(boxSelectionDex);
      if (!thumb) thumb=thumbs.get(boxSelectionDex);
      if(thumb) drawBoxSelectionThumbCentered(thumb,boxSelectionDex,CX,247);
    }

    if(boxSelectionId) {
      char detail[24];
      StoredPetProfile profile{};
      pet.readCaptureProfile(boxSelectionId,boxSelectionDex,profile);
      unsigned level=min(uint32_t(MAX_LEVEL),1u+profile.ageMinutes/MINUTES_PER_LEVEL);
      snprintf(detail,sizeof(detail),"Nv.%u",level);
      gfx->setTextSize(1); gfx->setTextColor(UI_WHITE);
      if(profile.nick[0]) { profile.nick[sizeof(profile.nick)-1]=0; gfx->setCursor(CX-int(strlen(profile.nick))*3,248); gfx->print(profile.nick); }
      gfx->setCursor(CX-int(strlen(detail))*3,265); gfx->print(detail);
      gfx->fillRoundRect(82,302,144,44,12,UI_TRACK);
      printCentered(tr6("VOLVER","BACK","RETOUR","ZURUECK","INDIETRO","VOLTAR"),154,318,1);
      gfx->fillRoundRect(240,302,144,44,12,UI_BAR_OK);
      gfx->setTextColor(uiContrastText(UI_BAR_OK)); gfx->setCursor(282,318); gfx->print(T(S_CARE_ACTION));
      return;
    }
    uint16_t f1=pet.isBoxFavorite(0,boxSelectionDex)?UI_BAR_WARN:UI_TRACK;
    uint16_t f2=pet.isBoxFavorite(1,boxSelectionDex)?UI_BAR_WARN:UI_TRACK;
    gfx->fillRoundRect(82,254,144,40,11,f1);
    gfx->fillRoundRect(240,254,144,40,11,f2);
    gfx->setTextSize(1);
    gfx->setTextColor(uiContrastText(f1));
    printCentered(tr6("EQUIPO 1","TEAM 1","FAVORI 1","TEAM 1","TEAM 1","EQUIPE 1"),154,270,1);
    gfx->setTextColor(uiContrastText(f2));
    printCentered(tr6("EQUIPO 2","TEAM 2","FAVORI 2","TEAM 2","TEAM 2","EQUIPE 2"),312,270,1);

    gfx->fillRoundRect(82,302,144,44,12,UI_TRACK);
    gfx->fillRoundRect(240,302,144,44,12,UI_BAR_OK);
    gfx->setTextSize(1);
    const char *back=T(S_LAN_BACK);
    gfx->setTextColor(uiContrastText(UI_TRACK));
    gfx->setCursor(154-(int)strlen(back)*3,318); gfx->print(back);
    const char *care=T(S_CARE_ACTION);
    gfx->setTextColor(uiContrastText(UI_BAR_OK));
    gfx->setCursor(312-(int)strlen(care)*3,318); gfx->print(care);
  }
}

// pagina 3: combate (4 barras + botones)
void renderCardStats() {
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_BATTLE)) * 9, 48);
  gfx->print(T(S_BATTLE));

  drawCardStat(102, T(S_STAT_ATK), pet.atkStat(), 260, UI_BAR_BAD);
  drawCardStat(142, T(S_STAT_DEF), pet.defStat(), 260, 0x4C98);
  drawCardStat(182, T(S_STAT_SPE), pet.speStat(), 260, UI_BAR_WARN);

  char wl[20], bs[18], bb[16];
  snprintf(wl, sizeof(wl), T(S_WL_FMT), pet.battleWins, pet.battleLosses);
  snprintf(bs, sizeof(bs), T(S_BSTREAK_FMT), pet.battleStreak);
  snprintf(bb, sizeof(bb), T(S_BBEST_FMT), pet.bestBattleStreak);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(74, 226);
  gfx->print(wl);
  gfx->setCursor(210, 226);
  gfx->print(bs);
  gfx->setCursor(334, 226);
  gfx->print(bb);

  gfx->fillRoundRect(96, 264, 274, 40, 11, 0x4C98);
  gfx->setTextColor(uiContrastText(0x4C98));
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_WILD_BATTLE)) * 6, 277);
  gfx->print(T(S_WILD_BATTLE));

  // boton: saco de entrenamiento de fuerza
  gfx->fillRoundRect(96, 312, 274, 40, 11, UI_BAR_BAD);
  gfx->setTextColor(uiContrastText(UI_BAR_BAD));
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_TRAIN_STR)) * 6, 325);
  gfx->print(T(S_TRAIN_STR));
}

// pagina 2: medallas con etiqueta descriptiva
void renderCardMedals() {
  int got = 0;
  for (int i = 0; i < MED_COUNT; i++)
    if (pet.hasMedal(1 << i)) got++;
  char head[20];
  snprintf(head, sizeof(head), T(S_MEDALS_FMT), got, MED_COUNT);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(head) * 9, 48);
  gfx->print(head);

  for (int i = 0; i < MED_COUNT; i++) {
    int x = 42 + (i % 2) * 196, y = 104 + (i / 2) * 54;
    bool g = pet.hasMedal(1 << i);
    gfx->fillRoundRect(x, y, 186, 44, 10, g ? UI_BAR_OK : UI_TRACK);
    gfx->setTextColor(g ? UI_BG_DAY : 0x8410);
    gfx->setTextSize(2);
    const char *desc = medalDesc(i);
    gfx->setCursor(x + (186 - (int)strlen(desc) * 12) / 2, y + 14);
    gfx->print(desc);
  }
}

// pagina 3: progreso (nivel, evolucion, descuidos) — saca a la luz mecanicas
// que antes eran invisibles (cuanto falta para subir/evolucionar y por que)
void renderCardProgress() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_PROGRESS)) * 9, 44);
  gfx->print(T(S_PROGRESS));

  // nivel grande
  char lv[10];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), pet.level());
  gfx->setTextSize(5);
  gfx->setCursor(CX - strlen(lv) * 15, 86);
  gfx->print(lv);

  // barra de progreso al siguiente nivel (1 nivel = 60 min de juego)
  bool maxLevel = pet.level() >= MAX_LEVEL;
  uint8_t into = maxLevel ? MINUTES_PER_LEVEL : pet.ageMinutes % MINUTES_PER_LEVEL;
  int bx = 93, bw = 280, by = 158, bh = 22;
  gfx->fillRoundRect(bx, by, bw, bh, 6, UI_TRACK);
  int fw = (bw - 4) * into / MINUTES_PER_LEVEL;
  if (fw > 0) gfx->fillRoundRect(bx + 2, by + 2, fw, bh - 4, 5, UI_BAR_OK);
  char nx[26];
  if (maxLevel) snprintf(nx, sizeof(nx), "MAX");
  else snprintf(nx, sizeof(nx), T(S_NEXT_LVL_FMT), MINUTES_PER_LEVEL - into, pet.level() + 1);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(nx) * 6, by + 32);
  gfx->print(nx);

  // estado de evolucion
  gfx->setTextColor(uiSub());
  gfx->setCursor(CX - strlen(T(S_EVO_LABEL)) * 6, 230);
  gfx->print(T(S_EVO_LABEL));
  char evoBuf[28];
  const char *evo;
  uint16_t evoCol = darkMode ? UI_WHITE : UI_INK;
  if (d.evolvesTo == 0) {
    evo = T(S_FINAL_FORM);
  } else {
    int needed = d.evolveLevel;
    if (pet.level() >= needed) {
      evo = T(S_EVO_READY);
      evoCol = UI_BAR_OK;
    } else {
      snprintf(evoBuf, sizeof(evoBuf), T(S_EVO_IN_FMT), needed - pet.level());
      evo = evoBuf;
    }
  }
  gfx->setTextColor(evoCol);
  gfx->setCursor(CX - strlen(evo) * 6, 256);
  gfx->print(evo);

}

StrId expeditionItemText(ExpeditionItem item) {
  switch (item) {
    case EXP_ITEM_SNACK: return S_ITEM_SNACK;
    case EXP_ITEM_ENERGY: return S_ITEM_ENERGY;
    case EXP_ITEM_CARE: return S_ITEM_CARE;
    case EXP_ITEM_TRAIN: return S_ITEM_TRAIN;
    default: return S_WAIT;
  }
}

uint16_t expeditionItemColor(ExpeditionItem item) {
  switch (item) {
    case EXP_ITEM_SNACK: return UI_BAR_WARN;
    case EXP_ITEM_ENERGY: return 0x4C98;
    case EXP_ITEM_CARE: return UI_BAR_OK;
    case EXP_ITEM_TRAIN: return UI_BAR_BAD;
    default: return UI_TRACK;
  }
}

uint32_t expeditionNowEpoch() {
  uint32_t nowEpoch = rtcEpoch();
  return nowEpoch ? nowEpoch : pet.lastSeenEpoch;
}

void drawExpeditionItem(int x, int y, ExpeditionItem item) {
  const int w = 172, h = 54;
  uint8_t count = pet.itemCounts[item];
  uint16_t col = expeditionItemColor(item);
  uint16_t cardBg = count ? uiPanel() : C565(0xe4, 0xe8, 0xee);
  uint16_t itemInk = uiContrastText(cardBg);
  gfx->fillRoundRect(x, y, w, h, 9, cardBg);
  gfx->drawRoundRect(x, y, w, h, 9, count ? col : UI_TRACK);
  gfx->fillCircle(x + 22, y + 27, 12, count ? col : UI_TRACK);
  if (item == EXP_ITEM_ENERGY) gfx->fillRect(x + 20, y + 17, 5, 20, UI_WHITE);
  else if (item == EXP_ITEM_CARE) gfx->fillCircle(x + 22, y + 22, 4, UI_WHITE);
  else if (item == EXP_ITEM_TRAIN) gfx->fillRect(x + 16, y + 25, 12, 4, UI_WHITE);

  const char *label = T(expeditionItemText(item));
  gfx->setTextSize(1);
  gfx->setTextColor(itemInk);
  gfx->setCursor(x + 42, y + 16);
  gfx->print(label);
  char amount[6];
  snprintf(amount, sizeof(amount), "x%u", count);
  gfx->setTextSize(2);
  gfx->setCursor(x + 136, y + 29);
  gfx->print(amount);
}

void renderExpeditionTrainChoice() {
  gfx->fillRoundRect(58, 118, 350, 190, 14, uiPanel());
  gfx->drawRoundRect(58, 118, 350, 190, 14, uiInk());
  const char *title = T(S_ITEM_TRAIN);
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(title) * 6, 136);
  gfx->print(title);

  const StrId labels[3] = { S_TRAIN_ATK, S_TRAIN_DEF, S_TRAIN_SPE };
  const uint8_t values[3] = { pet.trAtk, pet.trDef, pet.trSpe };
  const uint16_t cols[3] = { UI_BAR_BAD, 0x4C98, UI_BAR_WARN };
  for (uint8_t i = 0; i < 3; i++) {
    int x = 74 + i * 108;
    bool usable = values[i] < 100;
    uint16_t trainBg = usable ? cols[i] : UI_TRACK;
    gfx->fillRoundRect(x, 172, 102, 66, 9, trainBg);
    gfx->setTextColor(uiContrastText(trainBg));
    gfx->setTextSize(2);
    const char *label = T(labels[i]);
    gfx->setCursor(x + (102 - (int)strlen(label) * 12) / 2, 184);
    gfx->print(label);
    if (usable) {
      gfx->setTextSize(1);
      gfx->setCursor(x + 37, 210);
      gfx->print("+2");
    } else {
      const char *maxed = T(S_ITEM_MAXED);
      gfx->setTextSize(1);
      gfx->setCursor(x + (102 - (int)strlen(maxed) * 6) / 2, 210);
      gfx->print(maxed);
    }
  }
  gfx->setTextColor(uiSub());
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_BACK)) * 6, 268);
  gfx->print(T(S_BACK));
}

void renderCardExpedition() {
  uint32_t nowEpoch = expeditionNowEpoch();
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(CX - strlen(T(S_EXPEDITION)) * 9, 42);
  gfx->print(T(S_EXPEDITION));

  if (pet.expeditionReady(nowEpoch)) {
    char found[34];
    snprintf(found, sizeof(found), T(S_FOUND_ITEM_FMT), T(expeditionItemText((ExpeditionItem)pet.expeditionRewardItem)));
    gfx->setTextColor(UI_BAR_OK);
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(found) * 6, 78);
    gfx->print(found);
    gfx->fillRoundRect(98, 98, 270, 48, 11, UI_BAR_OK);
    gfx->setTextColor(uiContrastText(UI_BAR_OK));
    gfx->setTextSize(2);
    gfx->setCursor(CX - strlen(T(S_EXP_CLAIM)) * 6, 111);
    gfx->print(T(S_EXP_CLAIM));
  } else if (pet.expeditionActive(nowEpoch)) {
    uint32_t left = (pet.expeditionEndEpoch - nowEpoch + 59UL) / 60UL;
    char back[28];
    snprintf(back, sizeof(back), T(S_EXP_IN_FMT), (unsigned)left);
    gfx->setTextColor(darkMode ? UI_WHITE : 0x4C98);
    gfx->setTextSize(3);
    gfx->setCursor(CX - strlen(back) * 9, 86);
    gfx->print(back);
    gfx->setTextColor(uiSub());
    gfx->setTextSize(1);
    gfx->setCursor(CX - 90, 116);
    gfx->print(T(S_WAIT));
  } else {
    const uint8_t minutes[3] = { 15, 30, 60 };
    const StrId labels[3] = { S_EXP_15, S_EXP_30, S_EXP_60 };
    const int xs[3] = { 50, 180, 310 };
    for (uint8_t i = 0; i < 3; i++) {
      uint8_t cost = Pet::expeditionEnergyCost(minutes[i]);
      bool available = pet.canStartExpedition(minutes[i], nowEpoch);
      uint16_t col = i == 0 ? UI_BAR_OK : i == 1 ? 0x4C98 : UI_BAR_BAD;
      uint16_t expBg = available ? col : UI_TRACK;
      gfx->fillRoundRect(xs[i], 94, 106, 54, 9, expBg);
      gfx->setTextColor(uiContrastText(expBg));
      gfx->setTextSize(2);
      const char *label = T(labels[i]);
      gfx->setCursor(xs[i] + (106 - (int)strlen(label) * 12) / 2, 104);
      gfx->print(label);
      char costText[12];
      snprintf(costText, sizeof(costText), "-%u ENE", cost);
      gfx->setTextSize(1);
      gfx->setCursor(xs[i] + (106 - (int)strlen(costText) * 6) / 2, 130);
      gfx->print(costText);
    }
    if (pet.expeditionInventoryFull()) {
      gfx->setTextColor(UI_BAR_BAD);
      gfx->setTextSize(1);
      gfx->setCursor(CX - strlen(T(S_INV_FULL)) * 3, 76);
      gfx->print(T(S_INV_FULL));
    } else if (pet.energy < 12) {
      char need[24];
      snprintf(need, sizeof(need), T(S_NEED_ENE_FMT), 12);
      gfx->setTextColor(UI_BAR_BAD);
      gfx->setTextSize(1);
      gfx->setCursor(CX - strlen(need) * 3, 76);
      gfx->print(need);
    }
  }

  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(CX - strlen(T(S_INVENTORY)) * 6, 174);
  gfx->print(T(S_INVENTORY));
  drawExpeditionItem(50, 190, EXP_ITEM_SNACK);
  drawExpeditionItem(244, 190, EXP_ITEM_ENERGY);
  drawExpeditionItem(50, 254, EXP_ITEM_CARE);
  drawExpeditionItem(244, 254, EXP_ITEM_TRAIN);
  for(uint8_t i=0;i<3;i++) {
    int x=125+i*90;
    drawBonusBall(x,329,i+1,23,24);
    gfx->setTextSize(1); gfx->setTextColor(uiInk());
    gfx->setCursor(x+13,325); gfx->print("x"); gfx->print(pet.captureBalls[i]);
  }
  if(pet.expeditionReady(nowEpoch) && pet.expeditionBonusBall>=1 && pet.expeditionBonusBall<=3) {
    gfx->setTextSize(1); gfx->setTextColor(uiInk()); gfx->setCursor(162,151);
    gfx->print("+ "); gfx->print(CAPTURE_BALL_NAMES[pet.expeditionBonusBall]);
  }
  if (expeditionTrainChoiceOpen) renderExpeditionTrainChoice();
}

int8_t expeditionItemAt(int16_t x, int16_t y) {
  if ((y < 190 || y > 244) && (y < 254 || y > 308)) return -1;
  bool left = x >= 50 && x <= 222;
  bool right = x >= 244 && x <= 416;
  if (!left && !right) return -1;
  uint8_t row = y >= 254 ? 1 : 0;
  return row * 2 + (right ? 1 : 0);
}

void expeditionCardTap(int16_t x, int16_t y) {
  if (expeditionTrainChoiceOpen) {
    if (y >= 172 && y <= 238 && x >= 74 && x <= 398) {
      int8_t stat = (x - 74) / 108;
      if (stat > TRAIN_STAT_SPE || !pet.useExpeditionItem(EXP_ITEM_TRAIN, stat)) sfxPlay(SFX_DENY);
      else sfxPlay(SFX_ITEM_USE);
      expeditionTrainChoiceOpen = false;
      cardDirty = true;
      lockTouchBrief();
      return;
    }
    expeditionTrainChoiceOpen = false;
    cardDirty = true;
    sfxPlay(SFX_TAP);
    return;
  }
  if (y >= 396) {
    cardOpen = false;
    markUiDirty();
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }

  uint32_t nowEpoch = expeditionNowEpoch();
  if (pet.expeditionReady(nowEpoch)) {
    if (x >= 98 && x <= 368 && y >= 98 && y <= 146) {
      ExpeditionItem item = pet.claimExpedition(nowEpoch);
      if (item != EXP_ITEM_NONE) sfxPlay(SFX_EXPEDITION_CLAIM);
      else sfxPlay(SFX_DENY);
      cardDirty = true;
      lockTouchBrief();
    }
    return;
  }
  if (!pet.expeditionActive(nowEpoch) && y >= 94 && y <= 148) {
    const uint8_t minutes[3] = { 15, 30, 60 };
    int idx = x >= 50 && x <= 156 ? 0 : x >= 180 && x <= 286 ? 1 : x >= 310 && x <= 416 ? 2 : -1;
    if (idx >= 0 && pet.startExpedition(minutes[idx], nowEpoch, (uint8_t)random(100), (uint8_t)random(3))) {
      sfxPlay(SFX_EXPEDITION_START);
      cardDirty = true;
      lockTouchBrief();
    } else {
      sfxPlay(SFX_DENY);
    }
    return;
  }

  int8_t item = expeditionItemAt(x, y);
  if (item < 0) return;
  ExpeditionItem selected = (ExpeditionItem)item;
  if (pet.itemCounts[selected] == 0) {
    sfxPlay(SFX_DENY);
    return;
  }
  if (selected == EXP_ITEM_TRAIN) {
    expeditionTrainChoiceOpen = true;
    cardDirty = true;
    sfxPlay(SFX_MENU);
  } else if (pet.useExpeditionItem(selected)) {
    cardDirty = true;
    sfxPlay(SFX_ITEM_USE);
    lockTouchBrief();
  }
}

static const char *const KANTO_LEADER_NAMES[LANG_COUNT][8] = {
  { "BROCK", "MISTY", "LT. SURGE", "ERIKA", "KOGA", "SABRINA", "BLAINE", "GIOVANNI" },
  { "BROCK", "MISTY", "LT. SURGE", "ERIKA", "KOGA", "SABRINA", "BLAINE", "GIOVANNI" },
  { "PIERRE", "ONDINE", "MAJOR BOB", "ERIKA", "KOGA", "MORGANE", "AUGUSTE", "GIOVANNI" },
  { "ROCKO", "MISTY", "MAJOR BOB", "ERIKA", "KOGA", "SABRINA", "PYRO", "GIOVANNI" },
  { "BROCK", "MISTY", "LT. SURGE", "ERIKA", "KOGA", "SABRINA", "BLAINE", "GIOVANNI" },
  { "BROCK", "MISTY", "LT. SURGE", "ERIKA", "KOGA", "SABRINA", "BLAINE", "GIOVANNI" }
};

const char *kantoLeaderName(uint8_t index) {
  uint8_t lang = gLang < LANG_COUNT ? (uint8_t)gLang : (uint8_t)LANG_EN;
  return index < 8 ? KANTO_LEADER_NAMES[lang][index] : "?";
}

const char *kantoArenaTitle() {
  static const char *const L[LANG_COUNT] = { "LIGAS KANTO", "KANTO GYMS", "ARENES KANTO", "KANTO-ARENEN", "PALESTRE KANTO", "GINASIOS KANTO" };
  return L[gLang < LANG_COUNT ? gLang : LANG_EN];
}

const char *kantoFightText() {
  static const char *const L[LANG_COUNT] = { "COMBATIR?", "BATTLE?", "COMBATTRE ?", "KAMPFEN?", "LOTTARE?", "LUTAR?" };
  return L[gLang < LANG_COUNT ? gLang : LANG_EN];
}

static const char *const JOHTO_LEADER_NAMES[LANG_COUNT][8] = {
  { "PEGASO", "ANTON", "BLANCA", "MORTI", "ANIBAL", "YASMINA", "FREDO", "CLAIR" },
  { "FALKNER", "BUGSY", "WHITNEY", "MORTY", "CHUCK", "JASMINE", "PRYCE", "CLAIR" },
  { "ALBERT", "HECTOR", "BLANCHE", "MORTIMER", "CHUCK", "JASMINE", "FREDO", "SANDRA" },
  { "FALK", "KAI", "BIANKA", "JENS", "HARTWIG", "JASMIN", "NORbert", "SANDRA" },
  { "VALERIO", "Raffaello", "CHIARA", "ANGELO", "FURIO", "JASMINE", "ALFREDO", "SANDRA" },
  { "FALKNER", "BUGSY", "WHITNEY", "MORTY", "CHUCK", "JASMINE", "PRYCE", "CLAIR" }
};

const char *johtoLeaderName(uint8_t index) {
  uint8_t lang = gLang < LANG_COUNT ? (uint8_t)gLang : (uint8_t)LANG_EN;
  return index < 8 ? JOHTO_LEADER_NAMES[lang][index] : "?";
}

const char *johtoArenaTitle() {
  static const char *const L[LANG_COUNT] = { "LIGAS JOHTO", "JOHTO GYMS", "ARENES JOHTO", "JOHTO-ARENEN", "PALESTRE JOHTO", "GINASIOS JOHTO" };
  return L[gLang < LANG_COUNT ? gLang : LANG_EN];
}
static bool drawArenaSprite(const char *region, const char *kind, uint8_t index,
                            int x, int y, bool badge, bool earned) {
  if (!sdReady || index>=8) return false;
  char path[64];
  snprintf(path,sizeof(path),"/backgrounds/arena_%s_%s_%u.art",region,kind,unsigned(index));
  File f=SD_MMC.open(path,FILE_READ);
  uint8_t header[6];
  if (!f || f.read(header,sizeof(header))!=sizeof(header) || memcmp(header,"PTS1",4)) return false;
  int w=header[4], h=header[5];
  if (!w || !h || w>128 || h>128 || f.size()!=6+2*w*h) return false;
  x-=w/2; y-=badge?h/2:h;
  uint16_t row[128];
  for (int py=0;py<h;py++) {
    if (f.read(reinterpret_cast<uint8_t*>(row),2*w)!=2*w) return false;
    for (int px=0;px<w;px++) {
      uint16_t c=row[px];
      if (!c) continue;
      if (!earned) {
        int gray=(((c>>11)&31)*24+((c>>5)&63)*24+(c&31)*8)/20;
        c=C565(gray,gray,gray);
      }
      gfx->drawPixel(x+px,y+py,c);
    }
  }
  return true;
}

void drawJohtoBadge(int cx,int cy,uint8_t index,bool earned,bool large) {
  if (!drawArenaSprite("johto",large?"badge64":"badge32",index,cx,cy,true,earned))
    gfx->drawCircle(cx,cy,large?24:12,earned?UI_WHITE:uiLine());
}
void drawKantoBadge(int cx,int cy,uint8_t index,bool earned,bool large) {
  if (!drawArenaSprite("kanto",large?"badge64":"badge32",index,cx,cy,true,earned))
    gfx->drawCircle(cx,cy,large?24:12,earned?UI_WHITE:uiLine());
}
void drawJohtoLeaderSprite(int x,int y,uint8_t index) {
  drawArenaSprite("johto","leader",index,x,y,false,true);
}
void drawKantoLeaderSprite(int x,int y,uint8_t index) {
  drawArenaSprite("kanto","leader",index,x,y,false,true);
}

uint8_t kantoBadgeCount() {
  uint8_t n=0;
  for(uint8_t i=0;i<8;i++) if(pet.hasKantoBadge(i)) n++;
  return n;
}

uint8_t kantoCaughtCount() {
  uint8_t count=0;
  for(int16_t dex=1;dex<=151;dex++) if(pet.isCaught(dex)) count++;
  return count;
}

uint8_t johtoBadgeCount() {
  uint8_t n=0;
  for(uint8_t i=0;i<8;i++) if(pet.hasJohtoBadge(i)) n++;
  return n;
}

uint8_t johtoCaughtCount() {
  uint8_t count=0;
  for(int16_t dex=152;dex<=251;dex++) if(pet.isCaught(dex)) count++;
  return count;
}

void drawKantoArenaBackground(uint8_t index) {
  static const uint16_t sky[8]={
    C565(0x92,0x9a,0xa3), C565(0x4a,0xb9,0xe8), C565(0xf0,0xd3,0x3d), C565(0x79,0xc8,0x68),
    C565(0x86,0x55,0xa8), C565(0xc0,0x69,0xc8), C565(0xef,0x72,0x35), C565(0xa5,0x75,0x45)
  };
  static const uint16_t wall[8]={
    C565(0x66,0x6d,0x76), C565(0x18,0x78,0xb0), C565(0xb8,0x8d,0x18), C565(0x35,0x82,0x49),
    C565(0x4f,0x2f,0x6d), C565(0x78,0x38,0x91), C565(0xa9,0x35,0x22), C565(0x69,0x48,0x2f)
  };
  static const uint16_t floorCol[8]={
    C565(0x3e,0x46,0x50), C565(0x0b,0x55,0x86), C565(0x72,0x5b,0x14), C565(0x20,0x5b,0x38),
    C565(0x35,0x24,0x4c), C565(0x4e,0x28,0x67), C565(0x72,0x28,0x1d), C565(0x48,0x35,0x28)
  };
  index%=8;
  if (!drawArenaArt(gfx,"kanto",index)) {
    gfx->fillScreen(floorCol[index]);
  }
  // Socles et cartouches repris de la fiche Kanto d'origine.
  /*
  for(uint8_t n=0;n<9;n++) {
    int x=34+n*52, y=96+(n%3)*48;
    if(index==0) { gfx->drawRect(x,y,38,30,C565(0xb8,0xbe,0xc5)); gfx->drawFastHLine(x,y+15,38,C565(0x4b,0x52,0x5b)); }
    else if(index==1) { gfx->drawFastHLine(x,y+8,36,UI_WHITE); gfx->drawFastHLine(x+8,y+14,28,C565(0x79,0xdb,0xf4)); }
    else if(index==2) { gfx->fillTriangle(x+12,y,x+28,y,x+17,y+15,UI_WHITE); gfx->fillTriangle(x+17,y+14,x+25,y+14,x+8,y+31,UI_WHITE); }
    else if(index==3) { gfx->fillCircle(x+12,y+12,8,C565(0xa5,0xe0,0x77)); gfx->fillCircle(x+27,y+20,7,C565(0x57,0xa9,0x58)); }
    else if(index==4) { gfx->drawCircle(x+14,y+14,8,C565(0xd1,0x87,0xe3)); gfx->drawCircle(x+29,y+25,5,C565(0xa9,0x6d,0xc7)); }
    else if(index==5) { gfx->drawRect(x+8,y+5,20,20,C565(0xef,0xb2,0xf5)); gfx->drawLine(x+8,y+5,x+28,y+25,UI_WHITE); gfx->drawLine(x+28,y+5,x+8,y+25,UI_WHITE); }
    else if(index==6) { gfx->fillTriangle(x+7,y+28,x+18,y+4,x+25,y+28,C565(0xff,0xc1,0x36)); gfx->fillTriangle(x+17,y+28,x+28,y+11,x+35,y+28,C565(0xff,0x50,0x28)); }
    else { gfx->drawFastHLine(x,y+10,34,C565(0xd0,0xa0,0x62)); gfx->drawLine(x+8,y+10,x+18,y+27,C565(0x3e,0x2d,0x22)); }
  }

  */
  uint16_t panel=floorCol[index];
  gfx->fillRoundRect(42,72,164,32,10,panel);
  gfx->fillRoundRect(254,72,166,66,10,panel);
}

void drawJohtoArenaBackground(uint8_t index) {
  static const uint16_t sky[8]={
    C565(0x87,0xc8,0xea), C565(0x68,0xb7,0x68), C565(0xf1,0xa7,0xc2), C565(0x72,0x61,0x92),
    C565(0x39,0xa6,0xc3), C565(0xc5,0xd1,0xda), C565(0x91,0xd6,0xe8), C565(0x4c,0x60,0xa3)
  };
  static const uint16_t wall[8]={
    C565(0x43,0x75,0xa2), C565(0x2d,0x71,0x3c), C565(0xb7,0x57,0x7d), C565(0x3d,0x31,0x59),
    C565(0x1d,0x6f,0x85), C565(0x75,0x86,0x91), C565(0x55,0x9a,0xb2), C565(0x28,0x3c,0x7b)
  };
  static const uint16_t floorCol[8]={
    C565(0x2d,0x4e,0x70), C565(0x20,0x50,0x2b), C565(0x77,0x38,0x56), C565(0x29,0x21,0x3c),
    C565(0x16,0x50,0x61), C565(0x4c,0x5b,0x65), C565(0x38,0x72,0x87), C565(0x1d,0x2c,0x5c)
  };
  index%=8;
  gfx->fillScreen(sky[index]);
  gfx->fillRect(0,72,466,224,wall[index]);
  if (!drawArenaArt(gfx,"johto",index)) {
    gfx->fillScreen(sky[index]);
    gfx->fillRect(0,72,466,224,wall[index]);
  }
  uint16_t panel=floorCol[index];
  gfx->fillRoundRect(42,72,164,32,10,panel);
  gfx->fillRoundRect(254,72,166,66,10,panel);
}

void renderCardKantoGyms() {
  bool johto = arenaRegion == 1;
  uint8_t unlocked = johto ? johtoBadgeCount() : kantoBadgeCount();

  if (arenaRequirementInfo >= 0) {
    uint8_t i=(uint8_t)arenaRequirementInfo;
    uint8_t requiredLevel=johto?JOHTO_REQUIRED_LEVEL[i]:KANTO_REQUIRED_LEVEL[i];
    uint8_t requiredCaught=johto?JOHTO_REQUIRED_CAUGHT[i]:KANTO_REQUIRED_CAUGHT[i];
    uint8_t caught=johto?johtoCaughtCount():kantoCaughtCount();
    bool levelOk=pet.level()>=requiredLevel;
    bool caughtOk=caught>=requiredCaught;
    bool previousOk=i==0 ? (!johto || kantoBadgeCount()==8) :
      (johto?pet.hasJohtoBadge(i-1):pet.hasKantoBadge(i-1));
    static const char *const LOCKED[LANG_COUNT]={"GIMNASIO BLOQUEADO","GYM LOCKED","ARENE VERROUILLEE","ARENA GESPERRT","PALESTRA BLOCCATA","GINASIO BLOQUEADO"};
    static const char *const LEVEL[LANG_COUNT]={"NIVEL","LEVEL","NIVEAU","LEVEL","LIVELLO","NIVEL"};
    static const char *const CAPTURE_KANTO[LANG_COUNT]={"CAPTURAS KANTO","KANTO CAUGHT","CAPTURES KANTO","KANTO FANG","CATTURE KANTO","CAPTURAS KANTO"};
    static const char *const CAPTURE_JOHTO[LANG_COUNT]={"CAPTURAS JOHTO","JOHTO CAUGHT","CAPTURES JOHTO","JOHTO FANG","CATTURE JOHTO","CAPTURAS JOHTO"};
    static const char *const PREVIOUS[LANG_COUNT]={"INSIGNIA ANTERIOR","PREVIOUS BADGE","BADGE PRECEDENT","VORHERIGER ORDEN","MEDAGLIA PRIMA","INSIGNIA ANTERIOR"};
    static const char *const KANTO_LEAGUE[LANG_COUNT]={"INSIGNIAS KANTO","KANTO BADGES","BADGES KANTO","KANTO ORDEN","MEDAGLIE KANTO","INSIGNIAS KANTO"};
    static const char *const OBJECTIVES[LANG_COUNT]={"COMPLETA LOS OBJETIVOS","COMPLETE THE GOALS","REMPLIS LES OBJECTIFS","ZIELE ABSCHLIESSEN","COMPLETA GLI OBIETTIVI","CUMPRE OS OBJETIVOS"};
    uint8_t lang=gLang<LANG_COUNT?gLang:LANG_EN;
    gfx->setTextColor(uiInk()); gfx->setTextSize(3);
    const char *locked=LOCKED[lang];
    int titleSize = strlen(locked) <= 20 ? 2 : 1;
    gfx->setTextSize(titleSize);
    gfx->setCursor(CX-(int)strlen(locked)*3*titleSize,54); gfx->print(locked);
    if(johto) drawJohtoBadge(CX,94,i,false,false); else drawKantoBadge(CX,94,i,false,false);
    gfx->setTextSize(2); gfx->setTextColor(uiInk());
    const char *leader=johto?johtoLeaderName(i):kantoLeaderName(i);
    gfx->setCursor(CX-(int)strlen(leader)*6,122); gfx->print(leader);
    gfx->fillRoundRect(62,150,342,132,16,uiPanel());
    gfx->drawRoundRect(62,150,342,132,16,uiLine());
    char line[40];
    gfx->setTextSize(2);
    snprintf(line,sizeof(line),"%s %u/%u",LEVEL[lang],pet.level(),requiredLevel);
    gfx->setTextColor(levelOk?UI_BAR_OK:uiInk()); gfx->setCursor(88,168); gfx->print(levelOk?"[OK] ":"[ ]  "); gfx->print(line);
    snprintf(line,sizeof(line),"%s %u/%u",johto?CAPTURE_JOHTO[lang]:CAPTURE_KANTO[lang],caught,requiredCaught);
    gfx->setTextColor(caughtOk?UI_BAR_OK:uiInk()); gfx->setCursor(88,204); gfx->print(caughtOk?"[OK] ":"[ ]  "); gfx->print(line);
    gfx->setTextColor(previousOk?UI_BAR_OK:uiInk()); gfx->setCursor(88,240); gfx->print(previousOk?"[OK] ":"[ ]  ");
    if (johto && i==0) {
      snprintf(line,sizeof(line),"%s %u/8",KANTO_LEAGUE[lang],kantoBadgeCount());
      gfx->print(line);
    } else gfx->print(PREVIOUS[lang]);
    gfx->setTextSize(1); gfx->setTextColor(uiSub());
    const char *goals=OBJECTIVES[lang]; gfx->setCursor(CX-(int)strlen(goals)*3,286); gfx->print(goals);
    gfx->fillRoundRect(136,302,194,46,12,UI_BAR_OK);
    gfx->setTextColor(uiContrastText(UI_BAR_OK)); gfx->setTextSize(2); gfx->setCursor(CX-12,316); gfx->print("OK");
    return;
  }

  if (kantoArenaDetail >= 0) {
    uint8_t i=(uint8_t)kantoArenaDetail;
    if(johto) drawJohtoArenaBackground(i); else drawKantoArenaBackground(i);
    if(johto) {
      drawJohtoLeaderSprite(78,ARENA_FEET_Y,i);
    } else drawKantoLeaderSprite(96,ARENA_FEET_Y,i);
    bool earnedBadge=johto?pet.hasJohtoBadge(i):pet.hasKantoBadge(i);
    if(johto) drawJohtoBadge(CX,233,i,earnedBadge,true); else drawKantoBadge(CX,233,i,earnedBadge,true);
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(3);
    const char *leader=johto?johtoLeaderName(i):kantoLeaderName(i);
    gfx->setCursor(124-(int)strlen(leader)*9,80);
    gfx->print(leader);
    gfx->setTextSize(2); gfx->setTextColor(UI_WHITE);
    int16_t leaderDex=johto?JOHTO_LEADER_DEX[i]:KANTO_LEADER_DEX[i];
    uint8_t leaderLevel=johto?JOHTO_LEADER_LEVEL[i]:KANTO_LEADER_LEVEL[i];
    const char *mon=dexName(leaderDex);
    gfx->setCursor(334-(int)strlen(mon)*6,88); gfx->print(mon);
    char lv[12]; snprintf(lv,sizeof(lv),tr6("NV. %u","LV. %u","NIV. %u","LV. %u","LV. %u","NV. %u"),leaderLevel);
    gfx->setCursor(334-(int)strlen(lv)*6,112); gfx->print(lv);
    if(galleryPmd.loaded) {
      drawBattlePmd(galleryPmd,leaderDex,johto?388:371,ARENA_FEET_Y,92,false,false);
    }
    else {
      const uint8_t *th=thumbs.get(leaderDex);
      if(th) drawBattleThumb(th,leaderDex,johto?388:371,ARENA_FEET_Y,86,false,false);
    }
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
    const char *question=kantoFightText();
    gfx->fillRoundRect(ARENA_FIGHT_X,ARENA_FIGHT_Y,ARENA_FIGHT_W,ARENA_FIGHT_H,12,UI_BAR_BAD);
    gfx->setTextColor(uiContrastText(UI_BAR_BAD));
    const int size=strlen(question)*12<=ARENA_FIGHT_W-8?2:1;
    gfx->setTextSize(size);
    gfx->setCursor(CX-(int)strlen(question)*3*size,ARENA_FIGHT_Y+(ARENA_FIGHT_H-8*size)/2);
    gfx->print(question);
    return;
  }

  // Le titre reste sur la liste des arenes, mais disparait de la fiche du
  // champion afin de laisser toute la hauteur aux deux grands sprites.
  gfx->setTextColor(uiInk());
  gfx->setTextSize(3);
  const char *title=johto?johtoArenaTitle():kantoArenaTitle();
  gfx->setCursor(CX-(int)strlen(title)*9,38); gfx->print(title);
  char count[18]; snprintf(count,sizeof(count),tr6("MEDALLAS %u/8","BADGES %u/8","BADGES %u/8","ORDEN %u/8","MEDAGLIE %u/8","INSIGNIAS %u/8"),unlocked);
  gfx->setTextColor(uiSub()); gfx->setTextSize(2);
  gfx->setCursor(CX-(int)strlen(count)*6,64); gfx->print(count);
  for(uint8_t i=0;i<8;i++) {
    int x=(i&1)?242:54, y=94+(i/2)*52;
    bool earned=johto?pet.hasJohtoBadge(i):pet.hasKantoBadge(i);
    uint8_t requiredLevel=johto?JOHTO_REQUIRED_LEVEL[i]:KANTO_REQUIRED_LEVEL[i];
    uint8_t requiredCaught=johto?JOHTO_REQUIRED_CAUGHT[i]:KANTO_REQUIRED_CAUGHT[i];
    bool requirementsMet=(!johto || kantoBadgeCount()==8) && pet.level()>=requiredLevel &&
      (johto?johtoCaughtCount():kantoCaughtCount())>=requiredCaught;
    bool available=earned || (i==unlocked && requirementsMet) || testArenasAvailable();
    bool nextLocked=!earned && i==unlocked && !requirementsMet;
    uint16_t bg=earned?C565(0x19,0x4e,0x45):(available?uiPanel():UI_TRACK);
    gfx->fillRoundRect(x,y,170,46,11,bg);
    gfx->drawRoundRect(x,y,170,46,11,earned?UI_BAR_OK:(available?uiInk():uiSub()));
    if(johto) drawJohtoBadge(x+27,y+23,i,earned,false); else drawKantoBadge(x+27,y+23,i,earned,false);
    gfx->setTextColor(available?uiContrastText(bg):uiSub()); gfx->setTextSize(1);
    const char *name=(available||nextLocked)?(johto?johtoLeaderName(i):kantoLeaderName(i)):tr6("BLOQUEADO","LOCKED","VERROUILLE","GESPERRT","BLOCCATO","BLOQUEADO");
    gfx->setCursor(x+52,y+11); gfx->print(name);
    char requirement[22];
    snprintf(requirement,sizeof(requirement),"N%u CAP%u",requiredLevel,requiredCaught);
    gfx->setCursor(x+52,y+28);
    gfx->print(earned?"OK":(available?dexName(johto?JOHTO_LEADER_DEX[i]:KANTO_LEADER_DEX[i]):(nextLocked?requirement:"---")));
  }
  // Selection de region, visible en permanence. Johto garde son mystere tant
  // que Kanto n'est pas termine.
  bool johtoUnlocked=kantoBadgeCount()==8;
  gfx->fillRoundRect(82,302,145,42,11,johto?uiPanel():UI_BAR_OK);
  gfx->fillRoundRect(239,302,145,42,11,johto?(johtoUnlocked?UI_BAR_OK:UI_TRACK):uiPanel());
  gfx->setTextSize(2);
  gfx->setTextColor(johto?uiInk():uiContrastText(UI_BAR_OK)); gfx->setCursor(122,316); gfx->print("KANTO");
  gfx->setTextColor(johto?uiContrastText(johtoUnlocked?UI_BAR_OK:UI_TRACK):(johtoUnlocked?uiInk():uiSub())); gfx->setCursor(276,316);
  gfx->print("JOHTO");
}

void renderCard() {
  cardDirty = false;
  if(cardPage!=1) boxSelectionDex=0;
  gfx->fillScreen(uiBg());
  // Mode cover : 600x432, centré et rogné par l'écran rond. Le décor déborde
  // volontairement à gauche, à droite et en haut pour ne laisser aucune marge.
  if (cardPage == 1) drawBoxBackgroundAsset(pet.boxBackground,-67,-20,4);
  if (cardPage == 0) renderCardProfile();
  else if (cardPage == 1) renderCardBox();
  else if (cardPage == 2) renderCardStats();
  else if (cardPage == 3) renderCardKantoGyms();
  else if (cardPage == 4) renderCardPersonality();
  else if (cardPage == 5) renderCardDaily();
  else if (cardPage == 6) renderCardMedals();
  else if (cardPage == 7) renderCardProgress();
  else renderCardExpedition();

  // Pages remontées + vrai bouton RETOUR.
  int navY = 360;
  uint16_t navInk = cardPage == 5 ? dailyTextColor() : uiInk();
  uint16_t navSub = cardPage == 5 ? dailyTextColor() : uiSub();
  uint16_t prevCol = navInk;
  uint16_t nextCol = navInk;
  gfx->fillRoundRect(76, navY, 56, 42, 12, uiPanel());
  gfx->drawRoundRect(76, navY, 56, 42, 12, prevCol);
  gfx->fillRoundRect(334, navY, 56, 42, 12, uiPanel());
  gfx->drawRoundRect(334, navY, 56, 42, 12, nextCol);
  gfx->setTextSize(3);
  gfx->setTextColor(prevCol);
  gfx->setCursor(96, navY + 11); gfx->print("<");
  gfx->setTextColor(nextCol);
  gfx->setCursor(354, navY + 11); gfx->print(">");

  gfx->fillRoundRect(136, navY, 194, 42, 12, uiPanel());
  gfx->drawRoundRect(136, navY, 194, 42, 12, uiLine());
  gfx->setTextColor(navInk);
  gfx->setTextSize(2);
  const char *cardBack=T(S_LAN_BACK);
  gfx->setCursor(CX-(int)strlen(cardBack)*6,navY + 14);
  gfx->print(cardBack);
  gfx->flush();
}

// ---------- teclado para renombrar ----------

static const char KB_KEYS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.-";  // 28 + DEL + OK = 30
#define KB_COLS 6
#define KB_X 40
#define KB_Y 150
#define KB_W 64
#define KB_H 52

void openKeyboard() {
  kbOpen = true;
  keyboardDirty = true;
  lockTouchBrief();
  strncpy(nameBuf, pet.nick, sizeof(nameBuf) - 1);
  nameBuf[sizeof(nameBuf) - 1] = 0;
  nameLen = strlen(nameBuf);
  sfxPlay(SFX_MENU);
}

void renderKeyboard() {
  keyboardDirty = false;
  gfx->fillScreen(uiBg());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  const char *keyboardTitle=T(S_NAME);
#ifdef POKETAMA_TEST_MENU
  if (testPasswordInput) keyboardTitle="MOT DE PASSE";
#endif
  gfx->setCursor(CX - strlen(keyboardTitle) * 6, 56);
  gfx->print(keyboardTitle);
  // buffer actual
  gfx->fillRoundRect(83, 84, 300, 40, 8, uiPanel());
  gfx->drawRoundRect(83, 84, 300, 40, 8, uiInk());
  gfx->setTextSize(3);
  gfx->setCursor(95, 94);
#ifdef POKETAMA_TEST_MENU
  if (testPasswordInput && nameLen) { for(uint8_t i=0;i<nameLen;i++) gfx->print('*'); }
  else
#endif
  gfx->print(nameLen ? nameBuf : "_");

  for (int i = 0; i < 30; i++) {
    int x = KB_X + (i % KB_COLS) * KB_W, y = KB_Y + (i / KB_COLS) * KB_H;
    bool special = (i >= 28);
    gfx->fillRoundRect(x, y, KB_W - 6, KB_H - 6, 6, special ? UI_BAR_WARN : uiPanel());
    gfx->drawRoundRect(x, y, KB_W - 6, KB_H - 6, 6, uiInk());
    gfx->setTextColor(uiInk());
    gfx->setTextSize(2);
    if (i < 28) {
      gfx->setCursor(x + KB_W / 2 - 9, y + KB_H / 2 - 10);
      gfx->print(KB_KEYS[i]);
    } else {
      const char *lab = (i == 28) ? "<-" : "OK";
      gfx->setCursor(x + KB_W / 2 - 15, y + KB_H / 2 - 10);
      gfx->print(lab);
    }
  }
  gfx->flush();
}

void keyboardTap(int16_t x, int16_t y) {
  int col = (x - KB_X) / KB_W, row = (y - KB_Y) / KB_H;
  if (col < 0 || col >= KB_COLS || row < 0 || row >= 5) return;
  int i = row * KB_COLS + col;
  if (i >= 30) return;
  sfxPlay(SFX_TAP);
  if (i == 28) {  // borrar
    if (nameLen) nameBuf[--nameLen] = 0;
    keyboardDirty = true;
  } else if (i == 29) {  // OK
#ifdef POKETAMA_TEST_MENU
    if (testPasswordInput) {
      testPasswordRejected=strcmp(nameBuf,"MOMO")!=0;
      if (!testPasswordRejected) pet.testSession=true;
      testPasswordInput=false;
      kbOpen=false;
      helpDirty=true;
      lockTouchBrief();
      return;
    }
#endif
    pet.rename(nameBuf);
    kbOpen = false;
    cardDirty = true;
    lockTouchBrief();
  } else if (nameLen < sizeof(nameBuf) - 1) {
    nameBuf[nameLen++] = KB_KEYS[i];
    nameBuf[nameLen] = 0;
    keyboardDirty = true;
  }
}

// ---------- galeria pokedex ----------

#define GAL_X 89
#define GAL_Y 82
#define GAL_CELL 72
#define GAL_COLS 4
#define GAL_ROWS 3
#define GAL_PAGE_SIZE (GAL_COLS * GAL_ROWS)

int galleryPageCount() {
  return (DEX_COUNT + GAL_PAGE_SIZE - 1) / GAL_PAGE_SIZE;
}

int16_t galleryDexAt(uint16_t index) {
  return index < DEX_COUNT ? (int16_t)(index + 1) : 0;
}

// Miniature centree sur (cx,cy). Zoom entier et net tant qu'elle tient dans
// `room` pixels ; seuls les plus grands dessins sont ajustes en douceur.
void drawMiniature(const uint8_t *b, int cx, int cy, int room, int maxZoom, bool sil) {
  if (!b) return;
  const int stride = b[0], n = b[2];
  const uint8_t *data = b + 3 + n * 2;
  // Les microSD plus anciennes ont des images avec des marges vides.
  int minX = stride, minY = b[1], maxX = -1, maxY = -1;
  for (int r = 0; r < b[1]; r++) for (int c = 0; c < stride; c++) {
    if (data[r * stride + c] == 0xFF) continue;
    minX = min(minX, c); minY = min(minY, r); maxX = max(maxX, c); maxY = max(maxY, r);
  }
  if (maxX < minX) return;
  const int w = maxX - minX + 1, h = maxY - minY + 1, side = max(w, h);
  uint16_t colors[256];
  memcpy(colors, b + 3, n * 2);
  int factor = min(maxZoom, room / side);
  const bool sharp = factor >= 2;
  const int zoom = sharp ? factor * 256 : min(512, room * 256 / side);
  const int x = cx - w * zoom / 512, y = cy - h * zoom / 512;
  uint16_t *fb = gfx->getFramebuffer();
  const uint16_t ink = gNight ? C565(0x4c,0x60,0x7a) : INK_K;  // silhouette lisible en sombre
  if (sharp) drawSpriteZoom(fb, LCD_WIDTH, LCD_HEIGHT, data, stride, {minX, minY, w, h}, colors, x, y, zoom, sil, ink);
  else drawSpriteSmooth(fb, LCD_WIDTH, LCD_HEIGHT, data, stride, {minX, minY, w, h}, colors, x, y, zoom, sil, ink);
}

// Habillage inspire d'un Pokedex classique, adapte a l'ecran rond.
// Les zones tactiles et les sprites restent ceux de l'interface existante.
void drawPokedexShell(bool detail) {
  const uint16_t red = C565(0xc9,0x12,0x44);
  const uint16_t darkRed = C565(0x71,0x0b,0x2a);
  const uint16_t cyan = C565(0x38,0xd7,0xeb);
  const uint16_t screen = gNight ? C565(0x14,0x23,0x35) : C565(0xec,0xf6,0xf4);
  gfx->fillScreen(red);
  gfx->drawRoundRect(38,12,390,442,38,darkRed);
  gfx->drawRoundRect(43,17,380,432,34,C565(0xf8,0x61,0x82));
  gfx->fillCircle(91,43,18,UI_WHITE);
  gfx->fillCircle(91,43,13,cyan);
  gfx->fillCircle(86,38,4,UI_WHITE);
  gfx->fillCircle(128,37,5,C565(0xf5,0x3e,0x55));
  gfx->fillCircle(145,37,5,C565(0xf2,0xd5,0x54));
  gfx->fillCircle(162,37,5,C565(0x7b,0xe0,0x70));
  gfx->fillRoundRect(75,detail?112:80,316,detail?220:304,17,screen);
  gfx->drawRoundRect(75,detail?112:80,316,detail?220:304,17,darkRed);
  gfx->fillRoundRect(189,441,88,4,2,darkRed);
}

const char *pokedexInfoLabel() {
  static const char *const L[LANG_COUNT]={"INFORMACION","INFORMATION","INFORMATIONS","INFORMATION","INFORMAZIONI","INFORMACOES"};
  return L[gLang<LANG_COUNT?gLang:LANG_EN];
}

const char *pokedexSeenLabel() {
  static const char *const L[LANG_COUNT]={"VISTOS","SEEN","VUS","GESEHEN","VISTI","VISTOS"};
  return L[gLang<LANG_COUNT?gLang:LANG_EN];
}

const char *pokedexHabitatLabel() {
  static const char *const L[LANG_COUNT]={"HABITAT","HABITAT","HABITAT","LEBENSRAUM","HABITAT","HABITAT"};
  return L[gLang<LANG_COUNT?gLang:LANG_EN];
}

const char *pokedexHabitatName(uint8_t biome) {
  static const char *const L[LANG_COUNT][6]={
    {"PRADERA","PLAYA","BOSQUE","VOLCAN","MONTANA","NIEVE"},
    {"GRASS","BEACH","FOREST","VOLCANO","MOUNTAIN","SNOW"},
    {"PRAIRIE","PLAGE","FORET","VOLCAN","MONTAGNE","NEIGE"},
    {"WIESE","STRAND","WALD","VULKAN","BERG","SCHNEE"},
    {"PRATO","SPIAGGIA","BOSCO","VULCANO","MONTAGNA","NEVE"},
    {"CAMPO","PRAIA","FLORESTA","VULCAO","MONTANHA","NEVE"}
  };
  uint8_t lang=gLang<LANG_COUNT?gLang:LANG_EN;
  return L[lang][biome<6?biome:0];
}

void drawPokedexInfoPopup(int16_t dex) {
  const DexEntry &d=DEX_TBL[dex];
  gfx->fillRoundRect(66,104,334,264,18,C565(0x16,0x22,0x35));
  gfx->drawRoundRect(66,104,334,264,18,C565(0x52,0xd5,0xe8));
  gfx->setTextColor(UI_WHITE); gfx->setTextSize(2);
  const char *title=pokedexInfoLabel();
  gfx->setCursor(CX-(int)strlen(title)*6,120); gfx->print(title);
  gfx->drawFastHLine(94,148,278,C565(0x52,0xd5,0xe8));
  char line[40];
  snprintf(line,sizeof(line),"N.%03u  %s",displayedDexNumber(dex),dexName(dex));
  gfx->setCursor(92,162); gfx->print(line);
  char types[24]; typeText(types,sizeof(types),d);
  snprintf(line,sizeof(line),"TYPE: %s",types);
  gfx->setCursor(92,188); gfx->print(line);
  snprintf(line,sizeof(line),"%s: %s",pokedexHabitatLabel(),pokedexHabitatName(d.biome));
  gfx->setCursor(92,214); gfx->print(line);
  snprintf(line,sizeof(line),"PV %u  ATK %u",d.bHp,d.bAtk);
  gfx->setCursor(92,240); gfx->print(line);
  snprintf(line,sizeof(line),"DEF %u  VIT %u",d.bDef,d.bSpe);
  gfx->setCursor(92,266); gfx->print(line);
  if(dex==DEX_EEVEE) snprintf(line,sizeof(line),tr6("EVOL: 5 FORMAS N.%u","EVOL: 5 FORMS N.%u","EVOL: 5 FORMES N.%u","EVOL: 5 FORMEN N.%u","EVOL: 5 FORME N.%u","EVOL: 5 FORMAS N.%u"),d.evolveLevel);
  else if(d.evolvesTo) snprintf(line,sizeof(line),"EVOL: %s N.%u",dexName(d.evolvesTo),d.evolveLevel);
  else snprintf(line,sizeof(line),"EVOL: --");
  gfx->setCursor(92,292); gfx->print(line);
  gfx->fillRoundRect(136,320,194,38,11,UI_BAR_BAD);
  gfx->setTextColor(UI_WHITE);
  const char *closeText=T(S_LAN_BACK);
  gfx->setCursor(CX-(int)strlen(closeText)*6,332); gfx->print(closeText);
}

void renderGallery() {
  if (galleryDetail) {  // vista detalle: se redibuja siempre (animada)
    drawPokedexShell(true);
    const DexEntry &d = DEX_TBL[galleryDetail];
    bool reg = pet.isRegistered(galleryDetail);
    bool caught = pet.isCaught(galleryDetail);
    bool known = shinyDexMode ? pet.hasSeenShiny(galleryDetail) : (reg || caught);
    char head[24];
    snprintf(head, sizeof(head), "N.%03u %s", displayedDexNumber(galleryDetail), known ? dexName(galleryDetail) : "???");
    gfx->setTextColor(UI_WHITE);
    int glen = strlen(head);
    int gts = (glen <= 13) ? 3 : 2;  // auto-encoge nombres largos (no caben a t3)
    gfx->setTextSize(gts);
    gfx->setCursor(CX - glen * (gts == 3 ? 9 : 6), gts == 3 ? 56 : 60);
    gfx->print(head);
    if (known) {
      char types[24];
      typeText(types, sizeof(types), d);
      gfx->setTextColor(UI_WHITE);
      gfx->setTextSize(2);
      gfx->setCursor(CX - strlen(types) * 6, 94);
      gfx->print(types);
    }
    if (galleryPmd.loaded) {
      // animado y a color si se conoce; silueta estatica si no (estilo "?")
      drawPmdActM(galleryPmd, PMD_IDLE, CX, 300, known ? millis() : 0, true, !known, 6, galleryDetail);
    } else {
      const uint8_t *t = (shinyDexMode ? shinyThumbs : thumbs).get(galleryDetail);
      if (t) drawMiniature(t, CX, 220, 180, 5, !known);
    }
    // Bouton RETOUR vers la grille Pokédex.
    gfx->fillRoundRect(22, 20, 54, 34, 10, uiPanel());
    gfx->drawRoundRect(22, 20, 54, 34, 10, uiInk());
    gfx->setTextColor(uiInk());
    gfx->setTextSize(2);
    gfx->setCursor(42, 28);
    gfx->print("<");

    // Version spéciale : forme normale/Shiny et lancement d'un combat de contrôle.
#if SPRITE_AUDIT_BUILD
    {
      gfx->fillRoundRect(46, 386, 112, 42, 13, spriteAuditShiny ? UI_TRACK : UI_BAR_OK);
      gfx->fillRoundRect(177, 386, 112, 42, 13, spriteAuditShiny ? UI_BAR_WARN : UI_TRACK);
      gfx->fillRoundRect(308, 386, 112, 42, 13, C565(0x36,0x78,0xd9));
      gfx->setTextColor(UI_WHITE);
      gfx->setTextSize(1);
      gfx->setCursor(81, 402);
      gfx->print("NORMAL");
      gfx->setCursor(216, 402);
      gfx->print("SHINY");
      gfx->setCursor(340, 402);
      gfx->print(tr6("COMBATE","BATTLE","COMBAT","KAMPF","LOTTA","BATALHA"));
    }
#else
    if(known && !galleryInfoOpen) {
      const char *info=pokedexInfoLabel();
      gfx->fillRoundRect(128,386,210,42,13,C565(0x36,0x78,0xd9));
      gfx->setTextColor(UI_WHITE); gfx->setTextSize(1);
      gfx->setCursor(CX-(int)strlen(info)*3,402); gfx->print(info);
    }
#endif
    if(galleryInfoOpen && known) drawPokedexInfoPopup(galleryDetail);
    gfx->flush();
    return;
  }

  if (!galleryDirty) return;  // la rejilla es estatica
  galleryDirty = false;

  drawPokedexShell(false);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(3);
  const char *dexTitle=shinyDexMode ? "SHINYDEX" : "POKEDEX";
  gfx->setCursor(CX - (int)strlen(dexTitle) * 9, 28);
  gfx->print(dexTitle);

  for (int r = 0; r < GAL_ROWS; r++) {
    for (int c = 0; c < GAL_COLS; c++) {
      int16_t dex = galleryDexAt(galleryPage * GAL_PAGE_SIZE + r * GAL_COLS + c);
      if (dex <= 0) continue;
      int x = GAL_X + c * GAL_CELL, y = GAL_Y + r * GAL_CELL;
      bool shinyKnown=shinyDexMode && pet.hasSeenShiny(dex);
      const uint8_t *t = (shinyDexMode ? shinyThumbs : thumbs).get(dex);
      bool shinyPreviewMissing=shinyDexMode && !t;
      if(shinyPreviewMissing) t=thumbs.get(dex);
      if (t) {
        bool reg = pet.isRegistered(dex);
        bool caught = pet.isCaught(dex);
        bool known = shinyDexMode ? (shinyKnown && !shinyPreviewMissing) : (reg || caught);
        drawMiniature(t, x + GAL_CELL / 2, y + GAL_CELL / 2, 70, 2, !known);
      } else if(!shinyDexMode) {
        char num[6];
        snprintf(num, sizeof(num), "%d", dex);
        gfx->setTextColor(uiSub());
        gfx->setTextSize(2);
        gfx->setCursor(x + 24, y + 32);
        gfx->print(num);
      }
    }
  }

  // Compteur Pokédex : espèces vues, jamais le nombre possédé dans la Boîte.
  // knownDexCount additionne les rencontres enregistrées et les captures sans
  // confondre ce total avec caughtCount().
  char seenText[28];
  unsigned dexTotal=pet.knownDexCount();
  if(shinyDexMode) { dexTotal=0; for(int16_t d=1;d<=DEX_COUNT;d++) if(pet.hasSeenShiny(d)) dexTotal++; }
  snprintf(seenText,sizeof(seenText),"%s %u/%u",shinyDexMode?"SHINY":pokedexSeenLabel(),dexTotal,(unsigned)DEX_COUNT);
  gfx->fillRoundRect(142,314,182,34,11,uiPanel());
  gfx->drawRoundRect(142,314,182,34,11,uiLine());
  gfx->setTextColor(uiInk()); gfx->setTextSize(2);
  gfx->setCursor(CX-(int)strlen(seenText)*6,325); gfx->print(seenText);

  // Navigation latérale : aucune rangée de petites billes.
  int pages = galleryPageCount();
  if (galleryPage > 0) {
    gfx->fillRoundRect(18, 214, 48, 52, 12, uiPanel());
    gfx->drawRoundRect(18, 214, 48, 52, 12, uiLine());
    gfx->setTextColor(uiInk());
    gfx->setTextSize(3);
    gfx->setCursor(34, 228);
    gfx->print("<");
  }
  if (galleryPage + 1 < pages) {
    gfx->fillRoundRect(400, 214, 48, 52, 12, uiPanel());
    gfx->drawRoundRect(400, 214, 48, 52, 12, uiLine());
    gfx->setTextColor(uiInk());
    gfx->setTextSize(3);
    gfx->setCursor(416, 228);
    gfx->print(">");
  }

  // Retour remonté pour rester dans la zone utile du rond 1,75".
  gfx->fillRoundRect(136, 398, 194, 40, 12, uiPanel());
  gfx->drawRoundRect(136, 398, 194, 40, 12, uiLine());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  const char *dexBack=T(S_LAN_BACK);
  gfx->setCursor(CX-(int)strlen(dexBack)*6,411);
  gfx->print(dexBack);

  gfx->flush();
}

void galleryTap(int16_t x, int16_t y) {
  if (galleryDetail) {
    bool known=shinyDexMode ? pet.hasSeenShiny(galleryDetail) : (pet.isRegistered(galleryDetail)||pet.isCaught(galleryDetail));
    if(galleryInfoOpen) {
      if(x>=120 && x<=346 && y>=306 && y<=370) {
        galleryInfoOpen=false;
        lockTouchBrief();
        sfxPlay(SFX_TAP);
      }
      return;
    }
    // RETOUR explicite vers la grille.
    if (x >= 12 && x <= 88 && y >= 10 && y <= 66) {
      galleryDetail = 0;
      galleryInfoOpen = false;
      galleryPmd.unload();
      galleryDirty = true;
      lockTouchBrief();
      sfxPlay(SFX_TAP);
      return;
    }

    // Audit complet : même taille partout, choix Normal/Shiny, combat immédiat.
#if SPRITE_AUDIT_BUILD
    if (y >= 378 && y <= 438 && x >= 36 && x <= 168) {
      spriteAuditShiny = false;
      galleryPmd.unload();
      galleryPmd.load(galleryDetail, false);
      lockTouchBrief();
      sfxPlay(SFX_TAP);
      return;
    }
    if (y >= 378 && y <= 438 && x >= 169 && x <= 299) {
      spriteAuditShiny = true;
      galleryPmd.unload();
      galleryPmd.load(galleryDetail, true);
      lockTouchBrief();
      sfxPlay(SFX_EVENT_SPARKLE);
      return;
    }
    if (y >= 378 && y <= 438 && x >= 300 && x <= 430) {
      int16_t testDex = galleryDetail;
      bool testShiny = spriteAuditShiny;
      galleryOpen = false;
      galleryDetail = 0;
      galleryPmd.unload();
      markUiDirty();
      lockTouchBrief();
      startBattleWith(testDex, max((uint8_t)5, pet.level()), testShiny ? 1 : 0);
      return;
    }
#else
    if(known && y>=378 && y<=438 && x>=112 && x<=354) {
      galleryInfoOpen=true;
      lockTouchBrief();
      sfxPlay(SFX_MENU);
      return;
    }
#endif
    // Toucher ailleurs revient à la grille.
    galleryDetail = 0;
    galleryInfoOpen = false;
    galleryPmd.unload();
    galleryDirty = true;
    sfxPlay(SFX_TAP);
    return;
  }
  // RETOUR de la grille Pokédex : grande zone tactile en bas.
  if (x >= 120 && x <= 346 && y >= 390 && y <= 448) {
    galleryOpen=false;
    galleryPmd.unload();
    markUiDirty();
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }

  // Flèches latérales centrées dans le rond.
  if (y >= 202 && y <= 278) {
    int pages = galleryPageCount();
    if (x <= 76 && galleryPage > 0) {
      galleryPage--;
      galleryDirty=true;
      sfxPlay(SFX_MENU);
      lockTouchBrief();
      return;
    }
    if (x >= 390 && galleryPage + 1 < pages) {
      galleryPage++;
      galleryDirty=true;
      sfxPlay(SFX_MENU);
      lockTouchBrief();
      return;
    }
  }

  if (x < GAL_X || y < GAL_Y) return;
  int c = (x - GAL_X) / GAL_CELL, r = (y - GAL_Y) / GAL_CELL;
  if (c < 0 || c >= GAL_COLS || r < 0 || r >= GAL_ROWS) return;
  int16_t dex = galleryDexAt(galleryPage * GAL_PAGE_SIZE + r * GAL_COLS + c);
  if (dex <= 0) return;
  galleryDetail = dex;
  galleryInfoOpen = false;
  spriteAuditShiny = false;
  galleryPmd.load(dex, shinyDexMode);
  sfxPlay(SFX_MENU);
  if (shinyDexMode ? pet.hasSeenShiny(dex) : (pet.isRegistered(dex) || pet.isCaught(dex))) speciesChirpPlay(dex);
}

void drawBattery() {
  int pc = batPercent();
  if (pc < 0) return;  // sin bateria conectada
  int x = CX - 14, y = 12, w = 24, h = 11;
  bool charging = batCharging();
  uint16_t col = charging ? UI_BAR_OK
                 : (pc >= 40) ? inkColor()
                 : (pc >= 15) ? UI_BAR_WARN
                              : UI_BAR_BAD;
  gfx->drawRoundRect(x, y, w, h, 2, col);
  gfx->fillRect(x + w, y + 3, 3, 5, col);  // borne
  if (charging) {
    // rayo de carga (zigzag) en vez de la barra de nivel
    uint16_t bolt = C565(0xff, 0xd9, 0x4a);
    int bx = x + w / 2;
    gfx->fillTriangle(bx + 3, y + 1, bx - 4, y + 6, bx + 1, y + 6, bolt);
    gfx->fillTriangle(bx - 1, y + 5, bx + 4, y + 5, bx - 3, y + 10, bolt);
  } else {
    int fw = (w - 4) * pc / 100;
    if (fw > 0) gfx->fillRect(x + 2, y + 2, fw, h - 4, col);
  }
}

void drawHeader(const char *name, uint16_t nameColor, const char *msg) {
  drawBattery();

  // Nom seul en haut, centré. Réduction automatique pour les noms longs.
  int nlen = (int)strlen(name);
  uint8_t ns = (nlen <= 12) ? 3 : 2;
  gfx->setTextColor(nameColor);
  gfx->setTextSize(ns);
  gfx->setCursor(CX - nlen * (ns == 3 ? 9 : 6), 40);
  gfx->print(name);

  // État simple du Pokémon, sans commentaire ambigu sur le poids.
  if (msg && msg[0]) {
    int mlen=(int)strlen(msg);
    uint8_t ms = mlen <= 18 ? 2 : 1;
    gfx->setTextColor(inkColor());
    gfx->setTextSize(ms);
    gfx->setCursor(CX - mlen * (ms == 2 ? 6 : 3), 94);
    gfx->print(msg);
  }
}

void drawHomeIdentity(const char *name, uint8_t level, uint16_t nameColor, const char *msg) {
  drawBattery();
  int nlen=(int)strlen(name);
  uint8_t ns=(nlen<=12)?3:2;
  gfx->setTextColor(nameColor);
  gfx->setTextSize(ns);
  gfx->setCursor(CX-nlen*(ns==3?9:6),36);
  gfx->print(name);

  char lv[16];
  snprintf(lv,sizeof(lv),T(S_LVL_FMT),(unsigned)level);
  gfx->setTextColor(C565(0xff,0xd7,0x48));
  gfx->setTextSize(2);
  gfx->setCursor(CX-(int)strlen(lv)*6,70);
  gfx->print(lv);

  if (msg && msg[0]) {
    int mlen=(int)strlen(msg);
    gfx->setTextColor(inkColor());
    gfx->setTextSize(1);
    gfx->setCursor(CX-mlen*3,100);
    gfx->print(msg);
  }
}

// animacion de la ceremonia (10s): despedida = reverencia con corazones y se
// aleja caminando; escapada = se asusta y sale corriendo. Sustituye al idle.
void drawCeremony() {
  if (!pmd.loaded) { drawPet(); return; }  // respaldo si no hay sprite PMD
  uint32_t now = millis();
  float t = pet.ceremonyT();               // 0..1 a lo largo de los 10s
  bool panic = (pet.ceremony == CER_RUNAWAY);
  int x = CX, y = PET_GROUND;
  uint8_t act = PMD_IDLE;

  if (panic) {
    // final triste: penumbra azulada + lluvia
    for (int i = 0; i < 46; i++) {
      int rx = (i * 47 + now / 3) % 466;
      int ry = (i * 91 + now / 2) % 470;
      gfx->drawLine(rx, ry, rx - 3, ry + 12, C565(0x6a, 0x84, 0xb0));
    }
    bool fade = false;
    if (t < 0.30f) {                       // cabizbajo, temblando
      act = pmd.has(PMD_HURT) ? PMD_HURT : PMD_IDLE;
      x = CX + (int)(4 * sinf(now * 0.04f));
    } else {                               // se aleja despacio y se desvanece
      act = pmd.has(PMD_WALKL) ? PMD_WALKL : PMD_IDLE;
      x = CX - (int)(((t - 0.30f) / 0.70f) * (CX + 120));
      fade = (t > 0.6f) && ((now / 160) % 2 == 0);  // parpadea hacia la silueta
    }
    drawPmdAct(act, x, y, now, true, fade, 5);  // fade=silueta: se difumina al irse
    // lagrima cayendo del bicho
    if (t < 0.55f) {
      int ty = y - 150 + (int)((now / 6) % 40);
      gfx->fillRect(x + 6, ty, 3, 6, C565(0x9a, 0xc4, 0xe8));
    }
    return;
  }

  // despedida epica: halo dorado pulsante + chispas y corazones que ascienden
  int gcy = PET_GROUND - 96;
  for (int k = 0; k < 4; k++) {
    int r = 60 + k * 34 + (int)(10 * sinf(now * 0.02f));
    gfx->drawCircle(CX, gcy, r, C565(0xff, 0xdf, 0x8a));
  }
  for (int i = 0; i < 16; i++) {
    int px = (i * 71 + 28) % 466;
    int py = 410 - (int)((now / 8 + i * 70) % 360);   // suben y reaparecen abajo
    if (py < 30) continue;
    if (i % 4 == 0) drawMap(SPR_HEART, 32, px - 8, py - 8, 1, false);  // corazoncito
    else gfx->fillRect(px, py, 4, 4, (i % 2) ? C565(0xff, 0xe7, 0x9f) : C565(0xff, 0x9a, 0xc0));
  }

  if (t < 0.45f) {                         // reverencia / pose de despedida
    act = pmd.has(PMD_POSE) ? PMD_POSE : (pmd.has(PMD_NOD) ? PMD_NOD : PMD_IDLE);
  } else {                                 // se aleja por la derecha
    act = pmd.has(PMD_WALKR) ? PMD_WALKR : PMD_IDLE;
    x = CX + (int)(((t - 0.45f) / 0.55f) * (CX + 140));
  }
  drawPmdAct(act, x, y, now, true, false, 5);
  if (pet.showHeart())                     // corazon grande siguiendo al bicho
    drawMap(SPR_HEART, 32, x + 50, y - 190, 2, false);
}

// Dialogue d'evolution uniquement.
void drawChoiceDialog() {
  const char *q = T(S_EVO_Q), *o1 = T(S_EVO_TAP), *o2 = T(S_EVO_KEEP);
  uint16_t c1 = UI_BAR_BAD, c2 = UI_TRACK, t1 = UI_WHITE, t2 = UI_INK;
  gfx->fillRoundRect(73, 156, 320, 188, 16, uiPanel());
  gfx->drawRoundRect(73, 156, 320, 188, 16, uiInk());
  gfx->setTextColor(uiInk());
  gfx->setTextSize(2);
  gfx->setCursor(CX - (int)strlen(q) * 6, 176);
  gfx->print(q);
  gfx->fillRoundRect(93, 206, 280, 52, 12, c1);     // boton accion
  gfx->setTextColor(t1);
  gfx->setCursor(CX - (int)strlen(o1) * 6, 224);
  gfx->print(o1);
  gfx->fillRoundRect(93, 268, 280, 52, 12, c2);     // boton mantener/quedaros
  gfx->setTextColor(t2);
  gfx->setCursor(CX - (int)strlen(o2) * 6, 286);
  gfx->print(o2);
}

// Evoli : cinq formes cote a cote. Une petite Ball signale celles deja en Boite.
void drawEeveeChoice() {
  gfx->fillRoundRect(43, 108, 380, 246, 18, uiPanel());
  gfx->drawRoundRect(43, 108, 380, 246, 18, uiInk());
  gfx->setTextColor(uiInk());
  printCentered(tr6("ELIGE SU FORMA","CHOOSE ITS FORM","CHOISIS SA FORME","WAEHLE DIE FORM","SCEGLI LA FORMA","ESCOLHE A FORMA"), CX, 122, 2);
  for (uint8_t i = 0; i < 5; i++) {
    const int16_t dex = EEVEE_FORMS[i];
    const int x = 53 + i * 72;
    if (i == eeveePick) {
      gfx->fillRoundRect(x + 1, 148, 70, 78, 10, UI_TRACK);
      for (uint8_t k = 0; k < 3; k++) gfx->drawRoundRect(x + 1 + k, 148 + k, 70 - 2 * k, 78 - 2 * k, 10 - k, DEX_TBL[dex].accent);
    }
    const uint8_t *t = (pet.shiny ? shinyThumbs : thumbs).get(dex);
    if (t) drawMiniature(t, x + 36, 187, 64, 2, false);
    else printCentered(dexName(dex), x + 36, 183, 1);
    if (pet.isCaught(dex)) drawBattleCaughtBall(x + 59, 160, 14, 15);
  }
  const DexEntry &d = DEX_TBL[EEVEE_FORMS[eeveePick]];
  char line[40];
  snprintf(line, sizeof(line), "%s - %s", dexName(EEVEE_FORMS[eeveePick]), battleTypeName(d.type1));
  gfx->setTextColor(uiInk());
  printCentered(line, CX, 238, 2);
  snprintf(line, sizeof(line), "%s %u  ATK %u  DEF %u  VIT %u", T(S_HP), d.bHp, d.bAtk, d.bDef, d.bSpe);
  gfx->setTextColor(uiSub());
  printCentered(line, CX, 264, 1);
  gfx->fillRoundRect(63, 288, 164, 52, 12, UI_BAR_BAD);
  gfx->setTextColor(UI_WHITE);
  printCentered(T(S_EVO_TAP), 145, 306, 2);
  gfx->fillRoundRect(239, 288, 164, 52, 12, UI_TRACK);
  gfx->setTextColor(UI_INK);
  printCentered(tr6("MAS TARDE","LATER","PLUS TARD","SPAETER","PIU TARDI","DEPOIS"), 321, 306, 2);
}

// boton-CTA rojo y grande para evolucionar (pulsa para llamar la atencion)
void drawEvolveButton() {
  uint32_t now = millis();
  int p = (int)(5 * sinf(now * 0.006f));  // late: -5..5
  int x = EVO_BTN_X - p, y = EVO_BTN_Y - p, w = EVO_BTN_W + 2 * p, h = EVO_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 18, UI_BAR_BAD);
  gfx->drawRoundRect(x, y, w, h, 18, UI_WHITE);
  gfx->drawRoundRect(x + 2, y + 2, w - 4, h - 4, 16, UI_WHITE);
  gfx->setTextColor(UI_WHITE);
  gfx->setTextSize(3);
  const char *t = T(S_EVO_TAP);
  gfx->setCursor(CX - (int)strlen(t) * 9, y + h / 2 - 11);
  gfx->print(t);
}

// animacion epica de evolucion: halo radial + rayos giratorios + parpadeo del
// sprite acelerando + chispas que salen disparadas + fogonazo final
void drawEvolveFX(uint32_t now) {
  float t = pet.evolveT();          // 0..1
  int cx = CX, cy = PET_GROUND - 96;

  // halo radial que crece y pulsa
  int halo = 36 + (int)(t * 150) + (int)(8 * sinf(now * 0.02f));
  for (int k = 0; k < 4; k++) {
    int r = halo - k * 7;
    if (r > 0) gfx->drawCircle(cx, cy, r, UI_WHITE);
  }
  // rayos giratorios desde el centro del bicho
  float base = now * 0.004f;
  for (int i = 0; i < 12; i++) {
    float a = base + i * (float)(PI / 6);
    int len = 90 + (int)(70 * (0.5f + 0.5f * sinf(now * 0.012f + i)));
    gfx->drawLine(cx, cy, cx + (int)(cosf(a) * len), cy + (int)(sinf(a) * len), UI_WHITE);
  }
  // parpadeo entre la forma ANTERIOR y la NUEVA (siluetas), acelerando; al
  // final (t>0.9) se queda fija en la nueva para el fogonazo de revelado
  int period = 60 + (int)(220 * (1.0f - t));
  bool showOld = t < 0.9f && evoPmd.loaded && ((now / period) % 2) == 0;
  if (showOld) drawPmdActM(evoPmd, PMD_IDLE, cx, PET_GROUND, 0, true, true, 5, pet.prevSpeciesId);
  else drawPmdAct(PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
  // chispas que salen disparadas
  for (int i = 0; i < 10; i++) {
    float a = i * (float)(PI / 5) + t * 4.0f;
    int d = (int)((now / 14 + i * 33) % 200);
    int sx = cx + (int)(cosf(a) * d), sy = cy + (int)(sinf(a) * d);
    gfx->fillRect(sx - 2, sy - 2, 5, 5, (i & 1) ? C565(0xff, 0xe0, 0x70) : UI_WHITE);
  }
  // fogonazo final antes de revelar la forma nueva
  if (t > 0.9f) gfx->fillCircle(cx, cy, (int)(300 * (t - 0.9f) / 0.1f), UI_WHITE);
}

void drawPet() {
  if (pmd.loaded) {
    drawPetPMD();
    return;
  }
  if (mon.loaded) {
    drawPetSD();
    return;
  }
  int fi = flashIdxForDex(pet.speciesId);
  if (fi < 0) {
    // sin SD y sin sprite de flash: aviso claro de que faltan sprites
    gfx->setTextColor(inkColor());
    gfx->setTextSize(6);
    gfx->setCursor(CX - 18, PET_CY - 80);
    gfx->print("?");
    gfx->setTextSize(2);
    const char *l1 = T(S_NO_SPRITES);
    gfx->setCursor(CX - (int)strlen(l1) * 6, PET_CY - 4);
    gfx->print(l1);
    const char *l2 = T(S_LOAD_SPRITES);
    gfx->setCursor(CX - (int)strlen(l2) * 6, PET_CY + 20);
    gfx->print(l2);
    return;
  }
  const Species &sp = SPECIES[fi];
  int s = sp.scale;
  int x = CX - 16 * s;
  int y = PET_CY - 16 * s;

  // animacion de evolucion: alterna la silueta de la forma anterior y la nueva
  if (pet.evolving()) {
    bool flash = (millis() / 300) % 2;
    int16_t showDex = (flash && pet.prevSpeciesId >= 0) ? pet.prevSpeciesId : pet.speciesId;
    int sfi = flashIdxForDex(showDex);
    if (sfi >= 0) {
      const Species &show = SPECIES[sfi];
      drawMap(show.sprite, SPRITE_H, CX - 16 * show.scale, PET_CY - 16 * show.scale, show.scale, flash);
    }
    return;
  }

  PetMood m = pet.mood();
  if (m == MOOD_HAPPY && (millis() / 500) % 2) y -= 6;  // saltito

  drawMap(sp.sprite, SPRITE_H, x, y, s, false);

  // expresiones superpuestas usando las anclas de la especie
  bool blink = (millis() % 3500 < 300);
  if (m == MOOD_SLEEPING || blink) {
    overlayEye(sp, x, y, s, sp.eyeColL);
    overlayEye(sp, x, y, s, sp.eyeColR);
  }
  if (m == MOOD_EATING) overlayMouth(sp, x, y, s, true);
  else if (m == MOOD_SAD) overlayMouth(sp, x, y, s, false);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + 20 * s, y - 2 * s, 2, false);
}

// ---------- escena de bano ----------

void startBath() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || bathUntil) return;
  bathUntil = millis() + 3000;
  bathPending = true;
  sfxPlay(SFX_EVENT_SPARKLE);
  int cx = (int)beh.x;
  for (auto &b : bubbles) {
    b.x = cx - 70 + random(140);
    b.y = PET_GROUND - random(150);
    b.r = 8 + random(16);
    b.ph = random(64);
  }
}

void drawBath() {
  uint32_t now = millis();
  if (now > bathUntil) {
    bathUntil = 0;
    if (bathPending) {
      bathPending = false;
      pet.clean();
      // pose de alegria al quedar limpio
      if (pmd.has(PMD_POSE)) {
        beh.mode = 2;
        beh.act = PMD_POSE;
        beh.t0 = now;
        beh.until = now + pmdActTotalMs(pmd.acts[PMD_POSE]) * 2;
      }
    }
    return;
  }
  uint32_t left = bathUntil - now;
  if (left > 800) {
    // espuma: pompas meciendose y subiendo poco a poco
    float t = now / 220.0f;
    for (auto &b : bubbles) {
      int bx = b.x + (int)(sinf(t + b.ph) * 6);
      int by = b.y - (int)((3000 - left) / 90);
      gfx->fillCircle(bx, by, b.r, UI_WHITE);
      gfx->drawCircle(bx, by, b.r, 0x7E3D);
      gfx->fillCircle(bx - b.r / 3, by - b.r / 3, b.r / 4, UI_BG_DAY);
    }
  } else {
    // las pompas revientan: destellos
    for (int i = 0; i < 8; i++) {
      auto &b = bubbles[i];
      int sx = b.x + (i % 3) * 6 - 6, sy = b.y - 18;
      uint16_t col = (i % 2) ? UI_BAR_WARN : UI_WHITE;
      gfx->fillRect(sx - 6, sy - 1, 13, 3, col);
      gfx->fillRect(sx - 1, sy - 6, 3, 13, col);
    }
  }
}

// ---------- mascota PMD: comportamiento ----------

uint32_t pmdActTotalMs(const PmdAct &a) {
  uint32_t t = 0;
  for (uint8_t i = 0; i < a.frames; i++) t += a.ms[i];
  return t ? t : 100;
}

uint8_t pmdFrameAt(const PmdAct &a, uint32_t t, bool loop) {
  uint32_t total = pmdActTotalMs(a);
  if (!loop && t >= total) return a.frames - 1;
  t %= total;
  uint8_t i = 0;
  while (t >= a.ms[i]) {
    t -= a.ms[i];
    i = (i + 1) % a.frames;
  }
  return i;
}

// dibuja una accion anclada por la base (centro-x, suelo) y devuelve su escala
// dibuja una accion de un PmdMon concreto (m); drawPmdAct usa el global pmd
void drawPmdActM(PmdMon &m, uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS, int16_t dex) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames) return;
  const PmdAct &idle=m.acts[PMD_IDLE];
  int minC=idle.w, maxC=-1, minR=idle.h, maxR=-1;
  if (idle.frames) {
    const uint8_t *idleFrame=idle.data;
    for (int r=0;r<idle.h;r++) for (int c=0;c<idle.w;c++)
      if (idleFrame[r*idle.w+c] != 0xFF) {
        minC=min(minC,c); maxC=max(maxC,c);
        minR=min(minR,r); maxR=max(maxR,r);
      }
  }
  int visibleW=maxC>=minC ? maxC-minC+1 : idle.w;
  int visibleH=maxR>=minR ? maxR-minR+1 : idle.h;
  // Taille unique hors combat, mesuree sur la pose Idle : elle ne change ni
  // d'un ecran a l'autre, ni d'une animation a l'autre.
  (void)maxS;
  const int zoom=pokemonCardZoom(dex,visibleW,visibleH);
  uint8_t fi = pmdFrameAt(a, t, loop);
  const uint8_t *fr = a.data + (uint32_t)fi * a.w * a.h;
  // anclar por los pies (a.base), no por el alto del lienzo: asi las acciones
  // con padding distinto (Hurt, Eat...) quedan todas a la misma altura de suelo
  drawSpriteZoom(gfx->getFramebuffer(),LCD_WIDTH,LCD_HEIGHT,fr,a.w,{0,0,a.w,a.h},m.pal,
                 cx-a.w*zoom/512,groundY-(a.base?a.base:a.h)*zoom/256,zoom,sil,INK_K);
}
void drawPmdAct(uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  drawPmdActM(pmd, actId, cx, groundY, t, loop, sil, maxS, pet.speciesId);
}

// elige el siguiente capricho del bicho cuando esta contento
void behNext() {
  uint32_t now = millis();
  beh.t0 = now;
  int r = random(100);
  if (r < 35 && (pmd.has(PMD_WALKL) || pmd.has(PMD_WALKR))) {
    beh.mode = 1;  // paseo
    beh.targetX = 150 + random(176);
    beh.until = now + 15000;
  } else if (r < 60) {
    // gesto aleatorio entre los disponibles
    // (Hop fuera: salta demasiado alto; Sit fuera: mira hacia atras)
    static const uint8_t flair[] = { PMD_POSE, PMD_NOD, PMD_BREATH };
    uint8_t pick[3], n = 0;
    for (uint8_t f : flair)
      if (pmd.has(f)) pick[n++] = f;
    if (n) {
      beh.mode = 2;
      beh.act = pick[random(n)];
      beh.until = now + pmdActTotalMs(pmd.acts[beh.act]);
      return;
    }
    beh.mode = 0;
    beh.until = now + 2000 + random(3000);
  } else {
    beh.mode = 0;  // mirar al frente
    beh.until = now + 2000 + random(3000);
  }
}

void drawPetPMD() {
  uint32_t now = millis();

  if (pet.evolving()) {
    drawEvolveFX(now);
    return;
  }
  if (evoPmd.loaded) evoPmd.unload();  // termino la evolucion: libera la forma anterior

  PetMood m = pet.mood();
  uint8_t act;
  bool loop = true;
  if (m == MOOD_SLEEPING && pmd.has(PMD_SLEEP)) {
    act = PMD_SLEEP;
    beh.mode = 0;
  } else if (m == MOOD_EATING && pmd.has(PMD_EAT)) {
    act = PMD_EAT;
    beh.t0 = 0;
  } else if (m == MOOD_SAD && pmd.has(PMD_HURT)) {
    act = PMD_HURT;
  } else {
    // contento: el planificador decide (idle / paseo / gesto)
    if (now > beh.until) behNext();
    if (beh.mode == 1) {
      float d = beh.targetX - beh.x;
      if (fabsf(d) < 4) {
        behNext();
        act = PMD_IDLE;
      } else {
        beh.x += (d > 0 ? 3.0f : -3.0f);
        act = (d > 0) ? PMD_WALKR : PMD_WALKL;
      }
    } else {
      act = (beh.mode == 2) ? beh.act : PMD_IDLE;
      loop = false;
    }
    if (!pmd.has(act)) act = PMD_IDLE;
  }

  // Meme plafond d'echelle que le portrait de la fiche profil.
  drawPmdAct(act, (int)beh.x, PET_GROUND, now - beh.t0, loop || act == PMD_IDLE, false, 4);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, (int)beh.x + 50, PET_GROUND - 190, 2, false);
}

// sprite animado desde la SD: zoom entero por pixel, frames a su ritmo
void drawPetSD() {
  int s = mon.scale;
  int w = mon.w * s, h = mon.h * s;
  int x = CX - w / 2;
  int y = PET_CY - h / 2;

  bool sil = false;
  if (pet.evolving()) {
    sil = (millis() / 300) % 2;
  } else if (pet.mood() == MOOD_HAPPY && (millis() / 500) % 2) {
    y -= 6;  // saltito
  }

  uint16_t fm = mon.frameMs ? mon.frameMs : 100;
  uint16_t fi = pet.sleeping ? 0 : (millis() / fm) % mon.frames;
  const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
  for (int r = 0; r < mon.h; r++) {
    const uint8_t *row = fr + r * mon.w;
    for (int c = 0; c < mon.w; c++) {
      uint8_t idx = row[c];
      if (idx == 0xFF) continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, sil ? INK_K : mon.pal[idx]);
    }
  }

  // emotes en vez de expresiones (los sprites importados no tienen anclas)
  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + w - 30, y - 50, 2, false);
}

// ojo cerrado: borra el ojo 3x4 y dibuja el parpado
void overlayEye(const Species &sp, int x, int y, int s, int col) {
  gfx->fillRect(x + col * s, y + sp.eyeRow * s, 3 * s, 4 * s, sp.bodyColor);
  gfx->fillRect(x + col * s, y + (sp.eyeRow + 2) * s, 3 * s, s, INK_K);
}

// borra la sonrisa base y pinta boca abierta (comer) o ceno (triste)
void overlayMouth(const Species &sp, int x, int y, int s, bool open) {
  int mc = sp.mouthCol, mr = sp.mouthRow;
  gfx->fillRect(x + (mc - 3) * s, y + mr * s, 7 * s, 2 * s, sp.bodyColor);
  if (open) {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, 2 * s, INK_K);
  } else {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, s, INK_K);
    gfx->fillRect(x + (mc - 3) * s, y + (mr + 1) * s, s, s, INK_K);
    gfx->fillRect(x + (mc + 3) * s, y + (mr + 1) * s, s, s, INK_K);
  }
}

void drawPoops() {
  for (int i = 0; i < pet.poops; i++) {
    drawMap(SPR_POOP, 32, 36 + i * 46, 244, 2, false);
  }
}

void drawBars() {
  drawBar(78, 318, T(S_BAR_FOOD), pet.fullness);
  drawBar(244, 318, T(S_BAR_JOY), pet.joy);
  drawBar(78, 346, T(S_BAR_ENE), pet.energy);
  drawBar(244, 346, T(S_BAR_HYG), pet.hygiene);
}

void drawBar(int x, int y, const char *label, uint8_t val) {
  gfx->setTextColor(inkColor());
  gfx->setTextSize(2);
  gfx->setCursor(x, y);
  gfx->print(label);
  int bx = x + 48, bw = 100, bh = 15;  // +48: deja sitio a etiquetas de 4 letras (EN)
  uint16_t fill = (val >= 50) ? UI_BAR_OK : (val >= 25) ? UI_BAR_WARN : UI_BAR_BAD;
  gfx->fillRoundRect(bx, y, bw, bh, 4, UI_TRACK);
  int fw = (bw - 4) * val / 100;
  if (fw > 0) gfx->fillRoundRect(bx + 2, y + 2, fw, bh - 4, 3, fill);
}

void drawHomeGamepadIcon(int cx, int cy) {
  // Sprite pixel-art transparent 18x10, reduit pour rester dans le bouton.
  static const char *const px[10] = {
    ".....11111111.....", "...112222222211...", "..12222222222221..",
    ".12233222224455221", "122333222244455221", "122232222222245221",
    "122222266222222221", ".1222222222222221.", "..11222222222211..",
    "...11..........11."
  };
  const uint16_t pal[7] = {
    0, C565(0x1d,0x27,0x3b), C565(0xa9,0xb8,0xd2), C565(0x2d,0x38,0x50),
    C565(0x36,0x9d,0xe8), C565(0xef,0x4b,0x5e), C565(0x55,0x65,0x7f)
  };
  const int scale = 2, ox = cx - 18, oy = cy - 10;
  for (int py = 0; py < 10; py++) {
    for (int pxl = 0; pxl < 18; pxl++) {
      uint8_t p = (uint8_t)(px[py][pxl] - '0');
      if (p >= 1 && p <= 6) gfx->fillRect(ox + pxl * scale, oy + py * scale, scale, scale, pal[p]);
    }
  }
}

void drawButtons() {
  for (int i = 0; i < 5; i++) {
    bool off = pet.sleeping && i != 2;  // durmiendo solo funciona LUZ
    int frame = buttons[i].frameSize;
    int bx = buttons[i].cx - frame / 2, by = buttons[i].cy - frame / 2;
    if (!pet.sleeping) gfx->fillRoundRect(bx, by, frame, frame, 14, uiPanel());
    gfx->drawRoundRect(bx, by, frame, frame, 14, inkColor());
    if (!off) {
      if (i == 4) {
        drawBattleCaughtBall(buttons[i].cx + buttons[i].iconDx,
                             buttons[i].cy + buttons[i].iconDy, 29, 31);
      } else if (i == 1) {
        drawHomeGamepadIcon(buttons[i].cx + buttons[i].iconDx,
                            buttons[i].cy + buttons[i].iconDy);
      } else {
        drawMapSized(buttons[i].icon, 16,
                     buttons[i].cx + buttons[i].iconDx,
                     buttons[i].cy + buttons[i].iconDy,
                     buttons[i].iconSize, false);
      }
    }
  }
}

const char *eggMsg() {
  switch (pet.eggCracks()) {
    case 0: return T(S_EGG_TOUCH);
    case 1: return T(S_EGG_MOVES);
    default: return T(S_EGG_ALMOST);
  }
}

const char *statusMsg() {
  if (pet.evolving()) return T(S_EVOLVING);
  if (bathUntil) return "Splish splash!";  // onomatopeya universal
  if (pet.sleeping) return "Zzz...";
  if (pet.eating()) return T(S_EATING);
  if (pet.showHeart()) return T(S_LIKES);
  if (pet.fullness < 25) return T(S_HUNGRY);
  if (pet.hygiene < 25) return T(S_NEEDS_BATH);
  if (pet.energy < 25) return T(S_EXHAUSTED);
  if (pet.joy < 25) return T(S_SAD);
  if (pet.shiny && pet.ageMinutes < 15) return T(S_IS_SHINY);
  return T(S_HAPPY);
}

// dibuja un mapa de n x n pixeles escalado; silhouette=true lo pinta en tinta
void drawMap(const char *const *map, int n, int x, int y, int s, bool silhouette) {
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      char ch = map[r][c];
      if (ch == '.') continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, silhouette ? INK_K : spriteColor(ch));
    }
  }
}

// Mise a l'echelle independante au pixel pres pour les boutons d'accueil.
void drawMapSized(const char *const *map, int n, int cx, int cy, int target, bool silhouette) {
  int left = cx - target / 2;
  int top = cy - target / 2;
  for (int dy = 0; dy < target; dy++) {
    int sy = dy * n / target;
    for (int dx = 0; dx < target; dx++) {
      int sx = dx * n / target;
      char ch = map[sy][sx];
      if (ch == '.') continue;
      gfx->drawPixel(left + dx, top + dy, silhouette ? INK_K : spriteColor(ch));
    }
  }
}
