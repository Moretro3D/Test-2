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
#include "fast_canvas.h"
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
#include "battle_duo.h"
#include "brand_logo.h"
#include "build_id.h"
void drawCaptureBall(int cx, int cy, uint8_t ball, int size);
void drawPokeball(int cx, int cy, int s, int open);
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
#endif
// Definies dans menu_pages.h, utilisees avant son inclusion.
int8_t menuTileAt(int16_t x, int16_t y);
void drawGameMenu();
void renderHelp();
void drawButtons();
void battlePanel(const char *name, uint8_t level, uint8_t sex, uint8_t type, bool shiny, int x, int y, int w, uint16_t hp, uint16_t maxHp);
void battlePanelSmall(const char *name, uint8_t type, int x, int y, int w, uint16_t hp, uint16_t maxHp, bool turn, bool shiny);
void battleKeys(bool attacks, uint8_t rests);
void drawBattleResult();
void drawBallPicker();
enum DuelMood : uint8_t { DUEL_WAIT, DUEL_TURN, DUEL_HEAL, DUEL_HIT, DUEL_HURT };
void drawDuelStatus(const char *status, DuelMood mood);
void drawDuelKeys(bool attack, bool dodge, bool heal, uint8_t heals);
void drawDuelEnd(bool won);
void drawDuelWait(bool confirm, bool confirmed);
void drawTradeCard(int16_t dex, uint8_t level, bool shiny, int x, int y);
void drawTradeStart();
void drawTradePick(bool available);
void drawTradeProgress(uint8_t percent);
void drawTradeEnd(const char *received, bool canLeave);
void drawBiomeLabel(uint8_t biome, const char *name, int cx, int cy);
void drawBiomeMap(uint8_t biome);
bool drawBattleNight(uint8_t biome);
void drawBiomeSearchLabels(const char *search, const char *name, uint8_t biome, bool found);
void drawBiomePage(const char *title);
void drawBiomeBack();
void drawFeedMenu();
void drawMap(const char *const *map, int n, int x, int y, int s, bool silhouette);
void drawMapSized(const char *const *map, int n, int cx, int cy, int target, bool silhouette);
void renderArenaPopup();
int8_t arenaPopupHit(int16_t x, int16_t y);
int8_t boxTabAt(int16_t x, int16_t y);
int8_t boxCellAt(int16_t x, int16_t y);
#include "boot_anim.h"
#include "boot_title.h"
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
// Fenetres du mode local (menu_pages.h) : memes reperes pour le dessin et le toucher.
constexpr int LOCAL_TRADE_Y=150, LOCAL_DUEL_Y=226, LOCAL_ROW_H=62, LOCAL_CLOSE_Y=312;
constexpr int LOCAL_PEER_Y1=176, LOCAL_PEER_Y2=236, LOCAL_PEER_H=50;
constexpr int LOCAL_KEYS_Y=305, LOCAL_KEY_W=152, LOCAL_BACK_X=76, LOCAL_OK_X=238;
void renderLocalMenu();
void renderLocalLobby(bool trade,const char *first,const char *second,const char *selection);
#endif
#include "radar_forest.h"

// Version del firmware. Subir este numero en cada release (y manifest.json para
// el instalador web). Se muestra en la pantalla de ajustes y por serie al arrancar.
constexpr uint8_t BOX_BG_COUNT=16;
#define FW_VERSION "1.51.5-moretro3d-v13"
#define HELP_PAGE_COUNT 6
#define HELP_VISUAL 4  // jauges, humeurs, besoins, boutons
#ifdef POKETAMA_TEST_MENU
constexpr uint8_t HELP_VISIBLE_COUNT = HELP_PAGE_COUNT + HELP_VISUAL + 1;  // + page de test
bool testPasswordInput=false;
bool testPasswordRejected=false;
bool testArenaUnlock=false;
#else
constexpr uint8_t HELP_VISIBLE_COUNT = HELP_PAGE_COUNT + HELP_VISUAL;
#endif
#define HELP_LINE_COUNT 6

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(
  bus, LCD_RESET, 0 /*rotation*/, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
// Framebuffer completo en PSRAM: dibujamos todo y hacemos flush() (sin parpadeo)
FastCanvas *gfx = new FastCanvas(LCD_WIDTH, LCD_HEIGHT, panel);

TouchDrvCST92xx touch;
Pet pet;
// Fenetre des soins (menu_pages.h) : memes reperes pour le dessin et le toucher.
constexpr int EXP_SCENE_X=58, EXP_SCENE_Y=92, EXP_SCENE_W=350, EXP_SCENE_H=148, EXP_POKE_W=250, EXP_POKE_H=114;
constexpr int EXP_ROW_Y=248, EXP_KEYS_Y=306, EXP_KEY_W=150, EXP_LEFT_X=78, EXP_BAG_X=238;
constexpr int BAG_TAB_X=61, BAG_TAB_STEP=88, BAG_TAB_Y=88, BAG_ROW_Y=142, BAG_ROW_STEP=52, BAG_BERRY_STEP=70, BERRY_KEYS_Y=276;
static uint8_t bagPocket=0, bagBerry=BERRY_COUNT;   // poche ouverte, baie choisie
int berryChipWidth();
void drawBerryChip(int x);
static uint8_t expeditionLootItem=EXP_ITEM_NONE;  // fenetre du butin ouverte
static bool expeditionRecallAsk=false;
void drawExplorer(bool walking);
void drawLootPill();
void drawAwayHome(int ground,bool night);
void expeditionBackText(char *out,size_t size,uint32_t now);
const char *battleBiomeName(uint8_t biome);
void renderCardBag();
constexpr int CARE_PILL_Y=112, CARE_ROW_Y=165, CARE_ROW_STEP=52, CARE_KEYS_Y=326;
constexpr int CARE_KEY_W=140, CARE_SLEEP_X=88, CARE_CLOSE_X=238;
static bool careOpen=false;
void renderCare();
const char *ailmentName(uint8_t a);
void openCare();
bool refuseSick();
bool refuseAway();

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
constexpr uint8_t PAGE_HUB = 9, PAGE_COLLECTION = 10, PAGE_ARENAS = 11, PAGE_BAG = 12;  // menu, collections, popup arenes
#define BOX_ROWS 8
constexpr int MENU_TILE_W = 174, MENU_TILE_H = 76;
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
  bool additional=false;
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
uint8_t gymPlace = 1;         // bouton des arenes sur l'accueil : 1 visible, 2 masque
// Boutons lateraux de l'accueil : arenes, mode local, Shinydex, Pokedex.
static const int16_t SIDE_X[4] = { 64, 402, 25, 441 }, SIDE_Y[4] = { 111, 111, 233, 233 };
int8_t sideButtonAt(int x, int y) {
  for (uint8_t i = 0; i < 4; i++) if (abs(x - SIDE_X[i]) <= 36 && abs(y - SIDE_Y[i]) <= 32) return i;
  return -1;
}
bool arenaPopupPending = false; // popup dessine par-dessus la prochaine image de l'accueil
bool arenaFromPopup = false;
uint8_t settingsPage = 0;     // 0 = réglages principaux, 1 = affichage/cadres
uint8_t boxBgPreview = 0;
bool helpOpen = false;
bool helpIntro = false;       // jauges montrees une seule fois apres le starter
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
static uint16_t *sceneCache = nullptr;   // decor copie en PSRAM
static int8_t sceneCacheFor = -1;
bool hitGood = true;          // etoiles si reussi, croix sinon
int16_t typeDex = 1;          // Pokemon montre par le jeu des types
float runnerRoad = 0; uint8_t runnerFoe = 0;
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
// Noms officiels des Balls dans chaque langue.
const char *captureBallName(uint8_t ball) {
  switch (ball) {
    case 0: return tr6("POKE BALL","POKE BALL","POKE BALL","POKEBALL","POKE BALL","POKE BALL");
    case 1: return tr6("SUPER BALL","GREAT BALL","SUPER BALL","SUPERBALL","MEGA BALL","GREAT BALL");
    case 2: return tr6("ULTRA BALL","ULTRA BALL","HYPER BALL","HYPERBALL","ULTRA BALL","ULTRA BALL");
  }
  return tr6("MASTER BALL","MASTER BALL","MASTER BALL","MEISTERBALL","MASTER BALL","MASTER BALL");
}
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
uint8_t battleArenaRegion = 0; // 0 Kanto, 1 Johto, 2 Hoenn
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
constexpr int ARENA_FIGHT_X=155, ARENA_FIGHT_Y=302;
constexpr int ARENA_FIGHT_W=156, ARENA_FIGHT_H=46;
static const int16_t KANTO_LEADER_DEX[8] = { 95, 121, 26, 45, 110, 65, 59, 112 };
static const uint8_t KANTO_LEADER_LEVEL[8] = { 12, 20, 28, 36, 45, 54, 64, 76 };
static const uint8_t KANTO_REQUIRED_LEVEL[8] = { 10, 18, 26, 34, 43, 52, 62, 75 };
static const uint8_t KANTO_REQUIRED_CAUGHT[8] = { 3, 8, 15, 25, 40, 58, 82, 110 };
// Albert, Hector, Blanche, Mortimer, Chuck, Jasmine, Fredo et Sandra.
static const int16_t JOHTO_LEADER_DEX[8] = { 17, 123, 241, 94, 62, 208, 221, 230 };
static const uint8_t JOHTO_LEADER_LEVEL[8] = { 58, 64, 70, 76, 82, 88, 94, 100 };
static const uint8_t JOHTO_REQUIRED_LEVEL[8] = { 55, 61, 67, 73, 79, 85, 92, 100 };
static const uint8_t JOHTO_REQUIRED_CAUGHT[8] = { 5, 12, 20, 30, 42, 56, 72, 90 };
// Hoenn : Roche, Combat, Electrik, Feu, Normal, Vol, Psy, Eau. Le Pokemon le
// plus fort de chaque champion dans Rubis/Saphir. La region s'ouvre apres Johto,
// donc tout se joue au niveau 100 ; HOENN_TUNING regle la force de chacun, par
// simulation, pour que la difficulte monte jusqu'a Marc.
static const int16_t HOENN_LEADER_DEX[8] = { 299, 296, 82, 324, 289, 334, 338, 350 };
static const uint8_t HOENN_LEADER_LEVEL[8] = { 100, 100, 100, 100, 100, 100, 100, 100 };
static const uint8_t HOENN_REQUIRED_LEVEL[8] = { 100, 100, 100, 100, 100, 100, 100, 100 };
static const int8_t HOENN_TUNING[8] = { 14, 60, 6, -8, -26, 6, 34, 56 };
static const uint8_t HOENN_REQUIRED_CAUGHT[8] = { 3, 8, 15, 24, 34, 46, 60, 75 };
constexpr uint8_t ARENA_REGIONS = 3;
static const int16_t *const LEADER_DEX[ARENA_REGIONS] = { KANTO_LEADER_DEX, JOHTO_LEADER_DEX, HOENN_LEADER_DEX };
static const uint8_t *const LEADER_LEVEL[ARENA_REGIONS] = { KANTO_LEADER_LEVEL, JOHTO_LEADER_LEVEL, HOENN_LEADER_LEVEL };
static const uint8_t *const REQUIRED_LEVEL[ARENA_REGIONS] = { KANTO_REQUIRED_LEVEL, JOHTO_REQUIRED_LEVEL, HOENN_REQUIRED_LEVEL };
static const uint8_t *const REQUIRED_CAUGHT[ARENA_REGIONS] = { KANTO_REQUIRED_CAUGHT, JOHTO_REQUIRED_CAUGHT, HOENN_REQUIRED_CAUGHT };
// Levy et Tatia envoient leurs deux Pokemon ensemble : Seleroc aux cotes de Solaroc.
int16_t arenaPartnerDex(uint8_t region, uint8_t index) { return region == 2 && index == 6 ? 337 : 0; }
static BattleDuo duo = {};             // combat 2 contre 2 en cours si duo.on
static int16_t duoFoeDex = 0;          // le premier adversaire du duo
static bool duoPick = false;           // la Boite sert a choisir un partenaire
static int16_t duoDex = 0; static uint64_t duoId = 0; static bool duoShiny = false; static char duoName[14] = "";
bool duoCanJoin(int16_t dex, uint64_t id) { return !(dex == pet.speciesId && id == pet.activeCaptureId) && !(pet.explorerIs(dex, id) && pet.expeditionActive(pet.lastSeenEpoch)); }
static const char *const REGION_NAMES[ARENA_REGIONS] = { "KANTO", "JOHTO", "HOENN" };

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
  gymPlace = p.getUChar("gymplace", p.getBool("homegym", true) ? 1 : 2);
  if (gymPlace != 2) gymPlace = 1;           // l'ancien reglage "au centre" devient le bouton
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

void setGymPlace(uint8_t place) {
  gymPlace = place;
  Preferences p;
  p.begin("tamapoke", false);
  p.putUChar("gymplace", gymPlace);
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
  { 110, 393, SPR_ICON_FOOD,  48, 32, 30, 0, 0 },
  { 170, 411, SPR_ICON_PLAY,  48, 28, 30, 0, 0 },
  { 233, 418, SPR_ICON_LIGHT, 48, 32, 30, 0, 0 },
  { 296, 411, SPR_ICON_CLEAN, 48, 32, 30, 0, 0 },
  { 356, 393, SPR_ICON_PLAY,  48, 28, 30, 0, 0 }, // combat direct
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
bool starterPreviewShiny = false;
uint32_t starterPreviewAt = 0;  // debut de l'ouverture de la Ball
uint32_t starterWelcomeAt = 0;  // fete de bienvenue apres le choix
constexpr uint32_t STARTER_SHAKE_MS = 650, STARTER_OPEN_MS = 1100, STARTER_WELCOME_MS = 3600;
constexpr int STARTER_GEN_X = 46, STARTER_GEN_W = 374, STARTER_GEN_Y = 128, STARTER_GEN_H = 70, STARTER_GEN_STEP = 80;
constexpr int STARTER_LANG_W = 178, STARTER_LANG_H = 58;
constexpr int STARTER_LANG_X(uint8_t i) { return i & 1 ? 239 : 49; }
constexpr int STARTER_LANG_Y(uint8_t i) { return 148 + (i / 2) * 74; }
static const int16_t STARTER_BALL_X[3] = { 104, 233, 362 };
void renderStarterSelect();
void renderGame();
void renderSack();
float gameStep();
void drawWildPrompt();
void drawMiniature(const uint8_t *b, int cx, int cy, int room, int maxZoom, bool sil, uint16_t shade = 0);
void drawSideButtons();
void sceneBackdrop(uint8_t biome, bool night);
void sceneBackdropFree();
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
uint32_t perfShownMs = 0, perfShownFlush = 0, perfShownPart = 0;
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

void openCare() { careOpen=true; markUiDirty(); lockTouchBrief(); }
// Parti en expedition ou trop malade : on montre pourquoi au lieu d'agir.
void showCard(uint8_t page);
extern bool menuTrail;
bool refuseAway() {
  if(!pet.away()) return false;
  menuTrail=false; showCard(8); sfxPlay(SFX_DENY);
  return true;
}
bool refuseSick() {
  if(refuseAway()) return true;
  if(!pet.tooSick()) return false;
  sfxPlay(SFX_DENY); openCare();
  return true;
}
void careTap(int16_t x,int16_t y) {
  const int row=(x>=72 && x<394 && y>=CARE_ROW_Y) ? (y-CARE_ROW_Y)/CARE_ROW_STEP : -1;
  if(y>=CARE_KEYS_Y && y<CARE_KEYS_Y+50) {
    if(x>=CARE_SLEEP_X && x<CARE_SLEEP_X+CARE_KEY_W) { pet.toggleLight(); careOpen=false; sfxPlay(pet.sleeping?SFX_NEED_SLEEP:SFX_TAP); }
    else if(x>=CARE_CLOSE_X && x<CARE_CLOSE_X+CARE_KEY_W) { careOpen=false; sfxPlay(SFX_TAP); }
  } else if(row>=0 && row<REMEDY_COUNT) {
    if(pet.useRemedy(row)) { careOpen=false; sfxPlay(SFX_ITEM_USE); }
    else sfxPlay(SFX_DENY);
  }
#ifdef POKETAMA_TEST_MENU
  else if(y<102 && pet.testSession) pet.setAilment(Ailment((pet.ailment+1)&3));  // mode test : change d'etat
#endif
  markUiDirty(); lockTouchBrief();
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
  if(screen) BootAnim::sprite(screen,BOOT_TITLE_PIXELS,BOOT_TITLE_COLORS,BOOT_TITLE_W,BOOT_TITLE_H,BOOT_TITLE_X,BOOT_TITLE_Y);
#ifdef POKETAMA_LOCAL_PLAY
  auto label=[](const char *text,int x,int y,uint8_t size,uint16_t color) {
    gfx->setTextSize(size);
    gfx->setTextColor(C565(0x08,0x10,0x1c));  // contour sombre, lisible sur l'herbe
    for(int dy=-size;dy<=size;dy+=size) for(int dx=-size;dx<=size;dx+=size)
      if(dx || dy) { gfx->setCursor(x+dx,y+dy); gfx->print(text); }
    gfx->setTextColor(color);
    gfx->setCursor(x,y); gfx->print(text);
  };
  // Version de test : numero affiche aussi sur la page d'installation.
  label(POKETAMA_BUILD,CX-int(strlen(POKETAMA_BUILD))*6,418,2,UI_WHITE);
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
    BootAnim::frame(screen,page,scene,elapsed);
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
  // L'envoi a l'ecran est synchrone et ne concerne que les zones modifiees
  // (fast_canvas.h) : la cadence suit le temps reellement mesure, en gardant
  // toujours 18 ms libres pour le tactile et le son.
  auto paced = [](uint32_t target, uint32_t slowest) {
    return (uint16_t)min(slowest, max(target, perfRenderLastMs + 18));
  };
  if (gameOpen && gameMode == 5) return paced(40, 66);
  if (gameOpen || sackOpen) return paced(50, 86);

  // Pages statiques pilotées par Dirty : faible latence sans redraw permanent.
  if (galleryOpen || cardOpen || kbOpen || clockOpen || helpOpen || gameMenuOpen)
    return powerSave ? 400 : 135;

  if (!powerSave) return paced(66, 110);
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
  if (pet.awaitingStarter()) starterTick(millis());
  else if (sceneCache && !gameOpen && !sackOpen) sceneBackdropFree();
  static uint32_t lastExpeditionCardTick = 0;
  if (cardOpen && cardPage == 8 && now - lastExpeditionCardTick >= 110UL) {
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
    if (cardOpen && (cardPage == 8 || cardPage == PAGE_HUB)) cardDirty = true;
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
    if (!helpOpen && !cardOpen && !gameMenuOpen && gfx->sentPixels) {   // lu dans l'aide, page TEST
      perfShownMs = perfRenderLastMs; perfShownFlush = gfx->flushMs; perfShownPart = gfx->sentPixels / 2172;
    }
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
      gameTap(x, y);         // juego de reflejos: cuenta al tocar, no al soltar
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
void bagTap(int16_t x, int16_t y);

// ---- Navigation : les pages sont rangees par famille. Les fleches et le
// glissement restent dans la famille, RETOUR remonte d'un niveau.
bool bagFromExpedition = false;  // sac ouvert depuis l'expedition : RETOUR y ramene
bool menuTrail = false;  // arrive depuis le menu : RETOUR y ramene
uint8_t cardFamily(uint8_t page, const uint8_t *&pages) {
  static const uint8_t POKEMON[] = { 0, 7, 4, 6 };  // profil, progres, caractere, medailles
  static const uint8_t COMBAT[]  = { 2, 3 };        // stats et entrainement, arenes
  static const uint8_t AVENTURE[] = { 5, 8 };  // objectifs du jour, expeditions
  static const uint8_t *const LISTS[] = { POKEMON, COMBAT, AVENTURE };
  static const uint8_t SIZES[] = { 4, 2, 2 };
  for (uint8_t f = 0; f < 3; f++) for (uint8_t i = 0; i < SIZES[f]; i++)
    if (LISTS[f][i] == page) { pages = LISTS[f]; return SIZES[f]; }
  pages = nullptr;
  return 1;
}
uint8_t cardFamilyIndex(uint8_t page) {
  const uint8_t *pages; const uint8_t n = cardFamily(page, pages);
  for (uint8_t i = 0; pages && i < n; i++) if (pages[i] == page) return i;
  return 0;
}
bool cardBackHit(int16_t x, int16_t y) { return x >= 136 && x <= 330 && y >= 354 && y <= 412; }
int cardArrowHit(int16_t x, int16_t y) {
  if (y < 354 || y > 412) return 0;
  return x >= 70 && x <= 134 ? -1 : x >= 332 && x <= 396 ? 1 : 0;
}
void leaveCardDetail() {
  expeditionTrainChoiceOpen = false; kantoArenaDetail = -1; arenaRequirementInfo = -1; boxSelectionDex = 0;
  expeditionLootItem = EXP_ITEM_NONE; expeditionRecallAsk = false; bagBerry = BERRY_COUNT; duoPick = false;
  galleryPmd.unload();
}
void showCard(uint8_t page) {
  leaveCardDetail();
  if (page != 3) arenaFromPopup = false;
  bagFromExpedition = page == PAGE_BAG && cardOpen && cardPage == 8;
  cardOpen = true; cardPage = page; cardDirty = true;
  lockTouchBrief(); sfxPlay(SFX_MENU);
}
bool backToMenu(uint8_t page) {
  if (!menuTrail) return false;
  showCard(page);
  return true;
}
void cardStep(int dir) {
  if (cardPage == 1) {  // Boite : pages de Pokemon
    const uint16_t n = boxFavoriteView == 1 || boxFavoriteView == 2 ? 1 : boxPageCount();
    if (n > 1 && boxSelectionDex <= 0) { boxPage = (boxPage + n + dir) % n; cardDirty = true; sfxPlay(SFX_MENU); lockTouchBrief(); }
    return;
  }
  const uint8_t *pages; const uint8_t n = cardFamily(cardPage, pages);
  if (n > 1) showCard(pages[(cardFamilyIndex(cardPage) + n + dir) % n]);
}
// Le popup se dessine sur l'accueil : on laisse l'accueil faire une image d'abord.
void openArenaPopup() {
  leaveCardDetail();
  menuTrail = false; cardOpen = false; arenaPopupPending = true;
  markUiDirty(); lockTouchBrief(); sfxPlay(SFX_MENU);
}
void cardBack() {
  if (cardPage == PAGE_BAG && bagFromExpedition) { showCard(8); return; }
  if (duoPick) { showCard(3); arenaRegion = 2; kantoArenaDetail = 6; galleryPmd.load(LEADER_DEX[2][6], false); return; }
  if (cardPage == 3 && (kantoArenaDetail >= 0 || arenaRequirementInfo >= 0)) { showCard(3); return; }
  if (cardPage == 1 && boxSelectionDex > 0) { showCard(1); return; }
  if (cardPage == 3 && arenaFromPopup) { openArenaPopup(); return; }
  if (cardPage != PAGE_HUB && backToMenu(cardPage == 1 ? PAGE_COLLECTION : PAGE_HUB)) return;
  leaveCardDetail();
  cardOpen = false; menuTrail = false;
  markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP);
}
void menuTap(int16_t x, int16_t y) {
  if (cardPage == PAGE_ARENAS) {
    const int8_t hit = arenaPopupHit(x, y);
    if (hit == 3) { cardOpen = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }
    else if (hit >= 0 && hit < ARENA_REGIONS && (regionOpen(hit) || testArenasAvailable())) { arenaRegion = hit; showCard(3); arenaFromPopup = true; }
    else if (hit > 0) sfxPlay(SFX_DENY);
    return;
  }
  if (cardPage == PAGE_COLLECTION) {
    if (x < 50 || x > 416 || y < 98 || y >= 98 + 3 * 82) return;
    const uint8_t row = (y - 98) / 82;
    if (row == 0) { showCard(1); return; }
    cardOpen = false;
    galleryOpen = true; shinyDexMode = row == 2; galleryPage = 0; galleryDetail = 0;
    galleryDirty = true; lockTouchBrief(); sfxPlay(SFX_MENU);
    return;
  }
  switch (menuTileAt(x, y)) {
    case 0: showCard(0); break;
    case 1: arenaFromPopup = false; showCard(2); break;
    case 2: showCard(PAGE_COLLECTION); break;
    case 3: showCard(pet.expeditionEndEpoch ? 8 : 5); break;
    case 4: showCard(PAGE_BAG); break;
    case 5: cardOpen = false; openClock(); break;
  }
}

void onSwipeV(int dir) {
  if(careOpen) return;
#ifdef POKETAMA_LOCAL_PLAY
  if(localPage) return;
#endif
  if (helpIntro) return;
  if (helpOpen) { helpOpen = false; clockOpen = true; clockDirty = true; lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  if (pet.awaitingStarter()) return;  // bloqueado durante la eleccion de inicial
  if (wildPromptUntil && millis() < wildPromptUntil) return;
  if (wildPromptUntil) wildPromptUntil = 0;
  if (gameMenuOpen) return;
  if (biomeSelectOpen || gameOpen || galleryOpen || kbOpen || sackOpen || battleOpen || pet.ceremony) return;
  if (clockOpen) { clockOpen = false; menuTrail = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  if (cardOpen) {
    if (dir < 0) { cardOpen = false; menuTrail = false; leaveCardDetail(); markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }  // arriba cierra la ficha
    return;
  }
  if (dir > 0) {                    // deslizar abajo: ajustar hora
    if (!feedMenuUntil) { menuTrail = false; openClock(); }
  } else if (!pet.isEgg() && !feedMenuUntil) {
    menuTrail = true;               // glisser vers le haut : menu principal
    showCard(PAGE_HUB);
  }
}

// deslizar: dir +1 = hacia la derecha
void onSwipe(int dir) {
  if(careOpen) return;
#ifdef POKETAMA_LOCAL_PLAY
  if(localPage) return;
#endif
  if (helpIntro) return;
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
  if (cardOpen) {  // glisser : page suivante de la meme famille
    cardStep(dir > 0 ? -1 : 1);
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
    if (!backToMenu(PAGE_COLLECTION)) markUiDirty();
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

void startGameMenuChoice(uint8_t idx) {
  menuTrail = false;  // apres une partie, on revient a l'accueil
  if (pet.away() || (idx != 3 && pet.tooSick())) { gameMenuOpen = false; refuseSick(); return; }  // le bain reste permis
  switch (idx) {
    case 0: startGame(); break;
    case 1: startCatchGame(); break;
    case 2: startMemoGame(); break;
    case 3: startCleanGame(); break;
    case 4: startTypeGame(); break;
    case 5: startRunnerGame(); break;
  }
}

// Adopte le starter une fois la fete terminee, puis ouvre l'accueil.
void finishStarter() {
  const int16_t dex = starterPreviewDex;
  starterPreviewDex = 0;
  starterWelcomeAt = 0;
  galleryPmd.unload();
  pet.chooseStarter(dex, starterPreviewShiny);
  helpPage = 0; helpOpen = helpIntro = true;
  markUiDirty();
}

void starterTap(int16_t x, int16_t y) {
  const uint32_t now = millis();
  uint8_t sound = SFX_TAP;
  if (!starterLanguageChosen) {
    int8_t hit = -1;
    for (uint8_t i = 0; i < 6; i++)
      if (x >= STARTER_LANG_X(i) && x <= STARTER_LANG_X(i) + STARTER_LANG_W && y >= STARTER_LANG_Y(i) && y <= STARTER_LANG_Y(i) + STARTER_LANG_H) hit = i;
    if (hit < 0) return;
    setLang((Lang)hit);
    starterLanguageChosen = true;
    starterGeneration = 0;
  } else if (starterWelcomeAt) {
    if (now - starterWelcomeAt < 700) return;
    finishStarter();
  } else if (starterPreviewDex > 0) {
    if (now - starterPreviewAt < STARTER_OPEN_MS) return;   // la Ball s'ouvre
    if (y < 360 || y > 418) return;
    if (x >= 236 && x <= 382) { starterWelcomeAt = now; sound = SFX_EVOLVE; }
    else if (x >= 84 && x <= 230) { starterPreviewDex = 0; galleryPmd.unload(); }
    else return;
  } else if (x >= 130 && x <= 336 && y >= 370 && y <= 420) {
    if (starterGeneration) starterGeneration = 0; else starterLanguageChosen = false;
  } else if (starterGeneration == 0) {
    const int row = y >= STARTER_GEN_Y ? (y - STARTER_GEN_Y) / STARTER_GEN_STEP : 3;
    if (row > 2 || x < STARTER_GEN_X || x > STARTER_GEN_X + STARTER_GEN_W) return;
    starterGeneration = row + 1;
  } else {
    if (y < 176 || y > 344) return;
    for (uint8_t i = 0; i < 3; i++) if (abs(x - STARTER_BALL_X[i]) <= 60) {
      starterPreviewDex = STARTER_DEX[starterGeneration - 1][i];
      starterPreviewShiny = pet.starterShinyMask() >> ((starterGeneration - 1) * 3 + i) & 1;
    }
    if (!starterPreviewDex) return;
    galleryPmd.unload();
    galleryPmd.load(starterPreviewDex, starterPreviewShiny);
    starterPreviewAt = millis();
    sound = SFX_BALL_BOUNCE;
  }
  markUiDirty();
  lockTouchBrief();
  sfxPlay(sound);
}

// Anime les Balls, l'ouverture et la fete ; langue et region restent fixes.
void starterTick(uint32_t now) {
  static uint32_t last = 0;
  static int16_t cried = 0, opened = 0;
  if (screenOff || !starterLanguageChosen || !starterGeneration) return;
  if (!starterPreviewDex) cried = opened = 0;
  else if (opened != starterPreviewDex && now - starterPreviewAt >= STARTER_SHAKE_MS) { opened = starterPreviewDex; sfxPlay(SFX_BALL_OPEN); }
  else if (cried != starterPreviewDex && now - starterPreviewAt >= STARTER_OPEN_MS) { cried = starterPreviewDex; if (starterPreviewShiny) sfxPlay(SFX_EVENT_SPARKLE); speciesChirpPlay(cried); }
  if (starterWelcomeAt && now - starterWelcomeAt >= STARTER_WELCOME_MS) { finishStarter(); return; }
  if (now - last >= 90UL) { last = now; starterDirty = true; }
}

void onTap(int16_t x, int16_t y) {
  if(careOpen) { careTap(x,y); return; }
#ifdef POKETAMA_LOCAL_PLAY
  if(localPage) {
    bool back=localPage==4 ? (x>=LOCAL_BACK_X && x<LOCAL_BACK_X+LOCAL_KEY_W && y>=LOCAL_KEYS_Y && y<LOCAL_KEYS_Y+50)
             : localPage==3 && LocalLink::joined && !LocalLink::lost && (!LocalLink::myHp || !LocalLink::theirHp)
                                                ? (x>=130 && x<336 && y>=354 && y<450)
             : localPage==3 && LocalLink::joined ? (x>=234 && x<398 && y>=383 && y<440)
             : localPage==2 && exchangeStage==2 && exchangeRetired ? (x>=140 && x<326 && y>=376 && y<450)
             : localPage>=2 ? (x>=155 && x<311 && y>=394 && y<446)
                           : (x>=140 && x<326 && y>=LOCAL_CLOSE_Y-6 && y<LOCAL_CLOSE_Y+46);
    if(back) {
      if(LocalLink::open && !exchangeSaveFailed && !LocalLink::canLeave(millis())) {
        markUiDirty(); lockTouchBrief(); return;  // quelques instants, le temps de conclure
      }
      if(LocalLink::open) LocalLink::stop();
      localOpponent.unload();
      localOffer.unload();
      localPage=localPage==1?0:1;
    } else if(localPage==2 && y>=333 && y<392) {
      if(exchangeStage==0 && x>=118 && x<=348) {
        exchangeStage=1; exchangeDex=0; exchangeIndex=-1; exchangeShinyTab=false; stepExchangeDex(1);
      } else if(exchangeStage==1) {
        if(x>=78 && x<142) stepExchangeDex(-1);
        else if(x>=324 && x<388) stepExchangeDex(1);
        else if(x>=144 && x<=322 && exchangeDex) {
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
      } else if(exchangeStage==2 && x>=118 && x<=348 && LocalLink::own.target && !LocalLink::lost) {
        LocalLink::own.consent=1;
      }
    } else if(localPage==3) {
      if(LocalLink::joined) {
        if(y>=330 && y<378 && x>=68 && x<226) LocalLink::attack(millis());
        if(y>=330 && y<378 && x>=240 && x<398) LocalLink::attack(millis(),LocalLink::Dodge);
        if(y>=383 && y<431 && x>=68 && x<226) LocalLink::attack(millis(),LocalLink::Heal);
      } else if(x>=118 && x<=348 && y>=335 && y<391 && LocalLink::own.target && !LocalLink::lost)
        LocalLink::own.consent=1;
    } else if(localPage==4) {
      bool second=LocalLink::seen && LocalLink::haveBlePeer &&
                  strcmp(LocalLink::seenName,LocalLink::blePeerName)!=0;
      const char *first=LocalLink::seen?LocalLink::seenName:
                        LocalLink::haveBlePeer?LocalLink::blePeerName:"";
      if(x>=72 && x<394 && y>=LOCAL_PEER_Y1 && y<LOCAL_PEER_Y1+LOCAL_PEER_H) {
        snprintf(lobbySelection,sizeof(lobbySelection),"%s",first);
      } else if(x>=72 && x<394 && y>=LOCAL_PEER_Y2 && y<LOCAL_PEER_Y2+LOCAL_PEER_H && second) {
        snprintf(lobbySelection,sizeof(lobbySelection),"%s",LocalLink::blePeerName);
      }
      bool firstSelected=*first && strcmp(lobbySelection,first)==0;
      bool secondSelected=second && strcmp(lobbySelection,LocalLink::blePeerName)==0;
      if(x>=LOCAL_OK_X && x<LOCAL_OK_X+LOCAL_KEY_W && y>=LOCAL_KEYS_Y && y<LOCAL_KEYS_Y+50 && (firstSelected||secondSelected) &&
         LocalLink::selectSeenPeer(secondSelected)) {
        localPage=localDestination;
        if(localPage==2) { exchangeStage=0; exchangeDex=0; exchangeSaveFailed=false; }
        else LocalLink::setupDuel(pet.speciesId,pet.level(),pet.shiny);
      }
    } else if(localPage==1 && x>=72 && x<394) {
      if(y>=LOCAL_DUEL_Y && y<LOCAL_DUEL_Y+LOCAL_ROW_H && pet.away()) { localPage=0; refuseAway(); return; }
      const bool trade=y>=LOCAL_TRADE_Y && y<LOCAL_TRADE_Y+LOCAL_ROW_H;
      if(trade || (y>=LOCAL_DUEL_Y && y<LOCAL_DUEL_Y+LOCAL_ROW_H)) {
        localDestination=trade?2:3;
        lobbySelection[0]=0;
        localPage=4;
        LocalLink::start();
      }
    }
    markUiDirty(); lockTouchBrief(); return;
  }
#endif
  // Serial.printf("TOUCH %d %d\n", x, y);  // diagnostico (silenciado: satura el log)
  if (pet.awaitingStarter()) { starterTap(x, y); return; }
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
    if (cardPage == PAGE_ARENAS) { menuTap(x, y); return; }
    if (expeditionLootItem != EXP_ITEM_NONE) { showCard(8); return; }
    if (cardPage == PAGE_BAG && bagBerry < BERRY_COUNT) { bagTap(x, y); return; }
    if (cardBackHit(x, y)) { cardBack(); return; }
    const bool detail = cardPage == 3 && (kantoArenaDetail >= 0 || arenaRequirementInfo >= 0);
    const uint8_t *family;
    if (!detail && (cardFamily(cardPage, family) > 1 || (cardPage == 1 && boxSelectionDex <= 0))) {
      const int step = cardArrowHit(x, y);
      if (step) { cardStep(step); return; }
    }
    if (cardPage == PAGE_BAG) { bagTap(x, y); return; }
    if (cardPage >= PAGE_HUB) { menuTap(x, y); return; }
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
      } else if (boxTabAt(x, y) >= 0) {
        boxFavoriteView = boxTabAt(x, y);
        boxPage = 0;
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      } else if (boxCellAt(x, y) >= 0) {
        BoxEntry entry=boxDisplayedEntryAt((uint16_t)boxPage * 8 + boxCellAt(x, y));
        int16_t dex=entry.dex;
        if (duoPick && dex > 0) {
          if (!duoCanJoin(dex, entry.id)) { sfxPlay(SFX_DENY); lockTouchBrief(); return; }
          duoDex = dex; duoId = entry.id; duoShiny = entry.shiny; duoPick = false;
          cardOpen = false; markUiDirty(); lockTouchBrief();
          startArenaBattle(2, 6);
          return;
        }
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
        // RETOUR ramene a la liste.
      } else if (kantoArenaDetail >= 0) {
        if (x >= ARENA_FIGHT_X && x < ARENA_FIGHT_X+ARENA_FIGHT_W &&
            y >= ARENA_FIGHT_Y && y < ARENA_FIGHT_Y+ARENA_FIGHT_H) {
          uint8_t arena = (uint8_t)kantoArenaDetail;
          if (arenaPartnerDex(arenaRegion, arena)) {   // duo : on choisit d'abord un partenaire
            if (refuseSick()) { cardOpen = false; return; }
            showCard(1); duoPick = true; boxFavoriteView = 0; boxPage = 0;
            return;
          }
          cardOpen = false;
          kantoArenaDetail = -1;
          galleryPmd.unload();
          markUiDirty();
          lockTouchBrief();
          startArenaBattle(arenaRegion, arena);
        }
      } else if (y >= 302 && y <= 346) {
        uint8_t requested = x < 181 ? 0 : x < 285 ? 1 : 2;
        // Une ligue reste consultable avant son ouverture : son premier
        // champion explique alors qu'il faut terminer la region precedente.
        arenaRegion = requested;
        arenaRequirementInfo = -1;
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      } else if (y >= 94 && y <= 296) {
        int col = x >= 238 ? 1 : (x >= 50 && x <= 228 ? 0 : -1);
        int row = (y - 94) / 52;
        int arena = row * 2 + col;
        const uint8_t unlocked = arenaBadgeCount(arenaRegion);
        bool earned = arena >= 0 && arena < 8 && hasArenaBadge(arenaRegion, (uint8_t)arena);
        bool nextArena = arena == unlocked;
        bool requirementsMet = arena >= 0 && arena < 8 && regionOpen(arenaRegion) &&
          pet.level() >= REQUIRED_LEVEL[arenaRegion][arena] &&
          arenaCaughtCount(arenaRegion) >= REQUIRED_CAUGHT[arenaRegion][arena];
        if (col >= 0 && row >= 0 && row < 4 && (earned || (nextArena && requirementsMet) || testArenasAvailable())) {
          kantoArenaDetail = arena;
          arenaRequirementInfo = -1;
          galleryPmd.unload();
          galleryPmd.load(LEADER_DEX[arenaRegion][arena], false);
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
    switch (sideButtonAt(x, y)) {
      case 0: if (gymPlace == 1) { openArenaPopup(); return; } break;
      case 1: localPage = 1; markUiDirty(); lockTouchBrief(); return;
      case 2: case 3:
        menuTrail = false; galleryOpen = true; shinyDexMode = x < 233; galleryPage = 0; galleryDetail = 0;
        galleryDirty = true; lockTouchBrief(); sfxPlay(SFX_MENU); return;
    }
  }
#endif
  if (petEventUntil && millis() < petEventUntil && inPetEventHit(x, y)) {
    acceptPetEvent();
    return;
  }
  if (gameMenuOpen) {
    int8_t hit = menuTileAt(x, y);
    if (hit >= 0) { lockTouchBrief(140); startGameMenuChoice((uint8_t)hit); }
    else if (cardBackHit(x, y)) { gameMenuOpen = false; if (!backToMenu(PAGE_HUB)) markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }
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
  // Smiley et niveau : soins s'il est malade. Pastille du dessous : expedition.
  if (!pet.isEgg() && x >= 116 && x <= 350 && y >= 28 && y <= CARE_PILL_Y + 38) {
    if (pet.away() || (y >= CARE_PILL_Y - 4 && pet.expeditionEndEpoch)) { menuTrail = false; showCard(8); return; }
    if (pet.ailment && y < CARE_PILL_Y) { sfxPlay(SFX_MENU); openCare(); return; }
  }
  if (pet.away() && y >= 160) { refuseAway(); return; }   // accueil vide : voir ou il en est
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
          menuTrail = false;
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

#include "home_sky.h"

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

// Habitat selon les types, dans le meme ordre que les sols de combat : Glace,
// Eau, Feu, Roche/Sol/Acier, Plante/Insecte, puis Vol. 5 = glace, 6 = nuages.
uint8_t homeHabitatFor(int16_t dex) {
  const DexEntry &d = DEX_TBL[dex];
  auto is = [&](uint8_t type) { return d.type1 == type || d.type2 == type; };
  if (is(TYPE_ICE)) return 5;
  if (is(TYPE_WATER)) return 1;
  if (is(TYPE_FIRE)) return 3;
  if (is(TYPE_STEEL) || is(TYPE_GROUND) || is(TYPE_ROCK)) return 4;
  if (is(TYPE_GRASS) || is(TYPE_BUG)) return 2;
  if (is(TYPE_FLYING)) return 6;
  return d.biome < 6 ? d.biome : 0;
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
  int sunY=HORIZON-18-(320L*daylight*(14*60-daylight))/((14L*60)*(14L*60));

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
    gfx->fillCircle(146,118,22,C565(0xf5,0xef,0xc8));   // entre l'onglet Arenes et le niveau
    for (int r=-20;r<=20;r++) {                          // croissant : le ciel reprend sa place, bande par bande
      const int y=111+r, w=(int)sqrtf(400-r*r), band=y&~7;
      gfx->drawFastHLine(155-w,y,w*2+1,band<HORIZON/2 ? lerp565(top,mid,band,HORIZON/2) : lerp565(mid,bot,band-HORIZON/2,HORIZON/2));
    }
    for (auto &st:STARS) gfx->fillRect(st[0],st[1],3,3,UI_WHITE);
  } else if (phase==0) {
    gfx->fillCircle(sunX,sunY,32,C565(0xff,0xd0,0x58));
    drawSkyClouds(now,C565(0xff,0xc0,0xb8),mid,biome==6);
  } else if (phase==1) {
    gfx->fillCircle(sunX,sunY,25,C565(0xff,0xe2,0x58));
    drawSkyClouds(now,C565(0xf7,0xfb,0xff),mid,biome==6);
  } else {
    gfx->fillCircle(sunX,sunY,34,C565(0xff,0xc1,0x45));
    drawSkyClouds(now,C565(0xeb,0x7b,0x76),mid,biome==6);
  }

  const uint8_t b=biome<7?biome:0;
  // Aucun ancien habitat n'est dessine ici : ni bande d'eau, ni arbres, ni
  // reliefs. Le ciel dynamique reste seul derriere les nouveaux sols pixel-art.
  // Le nouveau decor cache tout sous l'horizon, a quelques feuillages pres.
  gfx->fillRect(0,HORIZON,466,8,bot);
  if (drawHomeScenery(b, phase, now)) return;
  gfx->fillRect(0,HORIZON,466,466-HORIZON,bot);
  drawHomeHabitatGround(b);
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
  if (gameMenuOpen) {
    drawGameMenu();
    gfx->flush();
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
  drawScene(pet.isEgg() ? 0 : homeHabitatFor(pet.speciesId), millis(), gNight);

  if (pet.ceremony) {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    const char *msg = (pet.ceremony == CER_FAREWELL) ? T(S_FAREWELL)
                      : (pet.ceremony == CER_RUNAWAY) ? T(S_RUNAWAY)
                                                      : T(S_GOODBYE);
    gfx->fillRect(0, 312, 466, 154, gNight ? UI_BG_NIGHT : uiBg());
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
    drawHomeIdentity(name, pet.level());
    // L'identité en haut remplace l'ancien badge qui encombrait le petit écran.

    if (pet.away()) drawAwayHome(PET_GROUND, gNight || darkMode);
    else drawPet();
    drawBath();
    drawPoops();
    // panel inferior: base limpia para barras y botones sobre el paisaje
    gfx->fillRect(0, 312, 466, 154, gNight ? UI_BG_NIGHT : uiBg());
    drawBars();
    drawButtons();
    drawCelebration();
    drawPetEvent();
    if (!pet.evolving() && !pet.wantEvolveButton()) {
      if (!pet.away() && pet.expeditionReady(pet.lastSeenEpoch)) drawLootPill();
    }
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
  if (localPage!=2 && localPage!=3 && !pet.isEgg() && !gameMenuOpen && !wildPromptUntil && !feedMenuUntil && !choiceKind && !pet.ceremony) {
    drawSideButtons();
  }
  if(localPage==2) { renderLocalExchange(); gfx->flush(); return; }
  if(localPage==3) { renderLocalDuel(); gfx->flush(); return; }
  if(localPage==1) { renderLocalMenu(); gfx->flush(); return; }
  if(localPage==4) {
    const char *first=LocalLink::seen?LocalLink::seenName:
                      LocalLink::haveBlePeer?LocalLink::blePeerName:"";
    const bool second=LocalLink::seen && LocalLink::haveBlePeer &&
                      strcmp(LocalLink::seenName,LocalLink::blePeerName)!=0;
    renderLocalLobby(localDestination==2,first,second?LocalLink::blePeerName:"",lobbySelection);
    gfx->flush(); return;
  }
#endif
  if (careOpen) { renderCare(); gfx->flush(); return; }
  // selector de comida
  if (feedMenuUntil) {
    if (millis() > feedMenuUntil) {
      feedMenuUntil = 0;
    } else {
      drawFeedMenu();
    }
  }

  // dialogo de decision (evolucionar/mantener, despedirse/quedaros)
  if (choiceKind) {
    if (millis() > choiceUntil) choiceKind = 0;
    else if (choiceKind == 2) drawEeveeChoice();
    else drawChoiceDialog();
  }
  if (arenaPopupPending) {
    arenaPopupPending = false;
    renderArenaPopup();
    cardOpen = true; cardPage = PAGE_ARENAS; cardDirty = false;
  }

  gfx->flush();
}

// ---------- minijuego: toques con la pokeball ----------


void startGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 0;
  hitTime = 0; gamePetX = 233;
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
  hitTime = 0; gamePetX = 233;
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
  hitTime = 0; gamePetX = 233;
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
    for (uint8_t tries = 0; tries < 24; tries++) {
      cleanX[i] = 126 + random(214);
      cleanY[i] = 164 + random(166);
      bool clear = true;
      for (uint8_t k = 0; k < 4; k++)
        if (cleanAlive[k] && abs(cleanX[k] - cleanX[i]) < 66 && abs(cleanY[k] - cleanY[i]) < 66) clear = false;
      if (clear) break;
    }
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
  hitTime = 0; gamePetX = 233;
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
  // Un vrai Pokemon de ce type seul si possible, sinon qui a ce type.
  int16_t pure = 0, any = 0; uint16_t np = 0, na = 0;
  for (int16_t d = 1; d <= DEX_COUNT; d++) {
    const DexEntry &e = DEX_TBL[d];
    if (e.type1 == typeEnemy && e.type2 == TYPE_NONE && random(++np) == 0) pure = d;
    if ((e.type1 == typeEnemy || e.type2 == typeEnemy) && random(++na) == 0) any = d;
  }
  typeDex = pure ? pure : any;
  typeUntil = millis() + 4200;
}

void startTypeGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 4;
  hitTime = 0; gamePetX = 233;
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
  hitTime = 0; gamePetX = 233;
  gameOverUntil = 0;
  gameScore = 0;
  gameGain = 0;
  gameNewHi = false;
  runnerY = 315;
  runnerVY = 0;
  runnerObstacleX = 640;
  runnerRoad = 0; runnerFoe = random(5);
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
  if (gameOverUntil) {                         // resultat : un toucher le ferme
    if ((int32_t)(gameOverUntil - millis()) < 3200) { gameOpen = false; lockTouchBrief(); sfxPlay(SFX_TAP); }
    return;
  }
  if (gameMode == 5) {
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
    hitTime = now; hitGood = true;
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
    hitTime = millis(); hitGood = true;
    sfxPlay(SFX_MINIGAME_OK);
    spawnCatchTarget();
  } else if (++gameMisses >= 3) {
    finishCatchGame();
  } else {
    hitX = x; hitY = y; hitTime = millis(); hitGood = false;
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
      hitTime = millis(); hitGood = true;
      sfxPlay(SFX_MINIGAME_OK);
      return;
    }
  }
  hitX = x; hitY = y; hitTime = millis(); hitGood = false;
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
  gameNewHi = (gameScore > pet.runnerHi);
  gameGain = pet.applyRunnerResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : (gameScore >= 6 ? SFX_LEVEL : SFX_MINIGAME_BAD));
  gameOverUntil = millis() + 4000;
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
  hitX = 330; hitY = 236 + idx * 60; hitTime = millis(); hitGood = (uint8_t)idx == typeCorrect;
  if (hitGood) {
    gameScore++;
    sfxPlay(SFX_MINIGAME_OK);
    nextTypeQuestion();
  } else {
    if (++gameMisses >= 3) finishTypeGame();
    else sfxPlay(SFX_MINIGAME_BAD);
  }
}

// Duree de l'image, en images de reference de 80 ms : les jeux gardent la meme
// vitesse quelle que soit la cadence d'affichage.
float gameStep() {
  static uint32_t last = 0;
  const uint32_t now = millis(), dt = now - last;
  last = now;
  return dt > 400 ? 1.0f : constrain(dt / 80.0f, 0.1f, 1.6f);
}

void stepGame() {
  const float k = gameStep();
  float grav = 1.14f + gameScore * 0.046f;
  if (gameScore >= 5) grav += 0.14f;
  if (gameScore >= 12) grav += 0.18f;
  if (grav > 2.10f) grav = 2.10f;
  ballVX += sinf((millis() + gameScore * 97) * 0.018f) * 0.11f * k;
  if (random(1000) < (int)(70 * k)) ballVX += ((int)random(7) - 3) * 0.22f;
  ballVY += grav * k;
  ballX += ballVX * k;
  ballY += ballVY * k;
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
      hitX = ballX; hitY = 370; hitTime = millis(); hitGood = false;
      respawnBall();
      sfxPlay(SFX_BALL_MISS);
    }
  }
  // el bicho la sigue por abajo
  float chase = (ballX - gamePetX) * 0.12f;
  if (chase > 7) chase = 7;
  if (chase < -7) chase = -7;
  gamePetX += chase * k;
}

// ---------- saco de entrenamiento (entrena la fuerza) ----------

void startSack() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || refuseSick()) return;
  sackOpen = true;
  sackUntil = millis() + 10000;
  sackOverUntil = 0;
  sackHits = 0;
  sackShake = 0;
  sackNewHi = false;
  sfxPlay(SFX_GAME_START);
}

void sackTap() {
  if (sackOverUntil) {                 // resultat : un toucher le ferme
    if ((int32_t)(sackOverUntil - millis()) < 2700) { sackOpen = false; lockTouchBrief(); sfxPlay(SFX_TAP); }
    return;
  }
  if (millis() >= sackUntil) return;  // ya termino el tiempo
  sackHits++;
  sackShake = 16;  // sacude el saco
  if ((sackHits & 1) == 1) sfxPlay(SFX_PLAY);
}

void drawGameScene();  // prototipo (definida mas abajo)
const char *battleTypeName(uint8_t type);
uint16_t battleTypeColor(uint8_t type);

// Decor des mini-jeux et du premier demarrage : dessine une seule fois en PSRAM,
// puis recopie a chaque image. Libere des que plus personne ne s'en sert.
void sceneBackdrop(uint8_t biome, bool night) {
  constexpr size_t bytes = (size_t)LCD_WIDTH * LCD_HEIGHT * 2;
  uint16_t *fb = gfx->getFramebuffer();
  const int8_t key = biome * 2 + night;
  if (sceneCache && sceneCacheFor == key) { memcpy(fb, sceneCache, bytes); return; }
  drawBiomeCanvasBackground(biome);
  if (night) for (uint32_t i = 0; i < bytes / 2; i++) {
    const uint16_t c = fb[i];
    fb[i] = ((c >> 11) * 7 / 20) << 11 | ((c >> 5 & 63) * 9 / 20) << 5 | (c & 31) * 14 / 20;
  }
  if (!sceneCache) sceneCache = static_cast<uint16_t *>(ps_malloc(bytes));
  if (sceneCache) { memcpy(sceneCache, fb, bytes); sceneCacheFor = key; }
}
void sceneBackdropFree() { if (sceneCache) { free(sceneCache); sceneCache = nullptr; } sceneCacheFor = -1; }

void drawGameScene() {
  const int hour = sceneHour();
  const uint8_t home = pet.isEgg() ? 0 : homeHabitatFor(pet.speciesId);
  static const uint8_t PLACE[6] = { 0, 2, 1, 4, 0, 6 };      // ball, baies, memo, bain, types, course
  sceneBackdrop(sackOpen ? (home < 7 ? home : 0) : PLACE[gameMode < 6 ? gameMode : 0], darkMode || hour < 6 || hour >= 20);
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
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony || pet.away()) return false;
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
  if (!mainScreenReadyForWild() || pet.tooSick() || careOpen) return;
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
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony || pet.away()) return false;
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
  if (refuseSick()) { wildPromptUntil = 0; biomeBattlePending = false; return; }
  wildPromptUntil = 0;
  biomeSelectOpen = false;
  biomeSearchUntil = 0;
  if (!biomeBattlePending) battleEnvironmentBiome = -1;
  biomeBattlePending = false;
  battleArena = false;
  battleArenaBadgeWon = false;
  duo.on = false;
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
  // Epuise ou empoisonne : il se bat avec moins de force.
  battlePlayer.atk = battlePlayer.atk * pet.battleShape() / 100;
  battlePlayer.def = battlePlayer.def * pet.battleShape() / 100;
  battlePlayer.spe = battlePlayer.spe * pet.battleShape() / 100;
  // Baies de combat.
  if (pet.berryOn(BERRY_ATK)) battlePlayer.atk = battlePlayer.atk * 115 / 100;
  if (pet.berryOn(BERRY_DEF)) battlePlayer.def = battlePlayer.def * 115 / 100;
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
  if (!canStartWildBattle(pet.isEgg(), pet.sleeping, pet.ceremony) || refuseSick()) return;
  biomeSelectOpen = true;
  biomeSearchUntil = 0;
  biomeSearchDex = 0;
  biomeDirty = true;
  markUiDirty();
  sfxPlay(SFX_MENU);
}

void startArenaBattle(uint8_t region, uint8_t index) {
  if (index >= 8) return;
  if (region >= ARENA_REGIONS || (!testArenasAvailable() && !regionOpen(region))) return;
  if (!testArenasAvailable() && (pet.level() < REQUIRED_LEVEL[region][index] ||
                                 arenaCaughtCount(region) < REQUIRED_CAUGHT[region][index])) {
    sfxPlay(SFX_DENY);
    return;
  }
  startBattleWith(LEADER_DEX[region][index], LEADER_LEVEL[region][index], 0);
  if (!battleOpen) return;
  battleEnemy = wildBattleStats(battleDex, battleLevel);
  trainOpponent(battleEnemy, petTraining(), region == 1 ? 8 + index : region == 2 ? 0 : index);
  if (region == 2) {
    battleEnemy.atk += HOENN_TUNING[index]; battleEnemy.def += HOENN_TUNING[index]; battleEnemy.spe += HOENN_TUNING[index];
  }
  battleRun = beginBattleRuntime(battlePlayer, battleEnemy, BATTLE_TIER_ARENA);
  battleArena = true;
  duoFoeDex = arenaPartnerDex(region, index);
  if (duoFoeDex && duoDex) {
    // Le partenaire se bat au niveau du meneur, avec ses propres statistiques.
    const StoredPetProfile p = pet.boxProfile(duoDex, duoId);
    const DexEntry &d = DEX_TBL[duoDex];
    BattleStats ally = {};
    ally.level = battlePlayer.level;
    ally.atk = Pet::fightStat(d.bAtk, p.geneAtk, ally.level, p.trAtk);
    ally.def = Pet::fightStat(d.bDef, p.geneDef, ally.level, p.trDef);
    ally.spe = Pet::fightStat(d.bSpe, p.geneSpe, ally.level, p.trSpe);
    ally.type1 = d.type1; ally.type2 = d.type2; ally.baseHp = d.bHp;
    snprintf(duoName, sizeof(duoName), "%s", p.nick[0] ? p.nick : dexName(duoDex));
    BattleStats first = wildBattleStats(duoFoeDex, battleLevel);
    trainOpponent(first, petTraining(), 0);
    first.atk += HOENN_TUNING[index]; first.def += HOENN_TUNING[index]; first.spe += HOENN_TUNING[index];
    duo.start(battleRun, ally, first);
  }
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
      if (battleArenaRegion == 2) pet.awardHoennBadge(battleArenaIndex);
      else if (battleArenaRegion) pet.awardJohtoBadge(battleArenaIndex);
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
  if (battleCatchChance && pet.berryOn(BERRY_LUCK)) battleCatchChance = min(95, battleCatchChance + 10);
  // Fatigue, poison eventuel et butin : la pastille apparait au retour a l'accueil.
  pet.afterBattle(battleDex, battleTurn.playerWon,
                  battleRun.playerHp <= battleRun.playerMaxHp / 3, (uint8_t)random(100), (uint8_t)random(100));
}

void performBattleAction(BattleAction action) {
  if (battleResolved) return;
  battleDirty = true;
  battleAttackMenuUntil = 0;
  battleLastAction = action;
  battleTurn = stepBattle(battleRun, action, (uint8_t)random(100));
  const uint8_t duoMe = duo.me, duoFoe = duo.foe;
  if (duo.on) duo.next(battleRun, battleTurn);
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
  if (duo.on && !battleTurn.battleEnded && (!duo.foes[duoFoe].hp || !duo.mine[duoMe].hp))
    snprintf(battleMsg, sizeof(battleMsg), tr6("%s vencido","%s fainted","%s est K.O.","%s besiegt","%s e K.O.","%s derrotado"),
             !duo.foes[duoFoe].hp ? dexName(duoFoe ? battleDex : duoFoeDex) : duoMe ? duoName : pet.nick[0] ? pet.nick : dexName(pet.speciesId));
  if (battleTurn.battleEnded) {
    lockTouchBrief();  // evite de valider le resultat avec le meme appui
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
          else if (battleMasterConfirm ? (x>=101 && x<230) : (x>=140 && x<326)) {
            if (battleMasterConfirm) battleMasterConfirm=false;
            else battleBallPicker=false;
            battleDirty=true;
          }
          lockTouchBrief();
          return;
        }
        if (!battleMasterConfirm && x>=80 && x<=386 && y>=131 && y<323) {
          uint8_t ball=(y-131)/48;
          if (ball && !pet.captureBalls[ball-1]) { sfxPlay(SFX_DENY); return; }
          if (ball==3) { battleMasterConfirm=true; battleDirty=true; }
          else launchCaptureBall(ball);
          lockTouchBrief();
        }
        return;
      }
      if (x >= 70 && x <= 232 && y >= 346 && y <= 440) {
        if (pet.captureBalls[0] || pet.captureBalls[1] || pet.captureBalls[2]) battleBallPicker=true;
        else launchCaptureBall(0);
        battleDirty=true;
        lockTouchBrief();
        return;
      }
      if (x >= 234 && x <= 396 && y >= 346 && y <= 440) {
        battleCatchDone = true;
        battleCatchTried = false;
        battleDirty = true;
        sfxPlay(SFX_TAP);
        return;
      }
      return;
    }
    if (x >= 118 && x <= 348 && y >= 354 && y <= 454) closeBattle();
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
static PmdMon battleViews[4];                 // joueur, adversaire, puis partenaire et premier adversaire du duo
static int16_t battleViewKey[4]={0,0,0,0};      // espece, negative si Shiny
static uint8_t battleViewFrame[4]={0,0,0,0};
static void releaseBattleViews() {
  for(int i=0;i<4;i++) if(battleViewKey[i]) { battleViews[i].unload(); battleViewKey[i]=0; }
}
static bool battleViewsMoved(uint32_t now) {
  for(int i=0;i<4;i++) if(battleViews[i].loaded &&
    pmdFrameAt(battleViews[i].acts[i&1],now,true)!=battleViewFrame[i]) return true;
  return false;
}
static bool drawBattleView(int16_t dex, bool shiny, bool enemy, const BattleStage &stage, bool second=false) {
  const int side=(second?2:0)+(enemy?1:0);
  const int16_t key=shiny?-dex:dex;
  PmdMon &view=battleViews[side];
  if(battleViewKey[side]!=key) { battleViewKey[side]=key; view.loadBattle(dex,shiny); }
  if(!view.loaded) return false;
  const PmdAct &a=view.acts[enemy?1:0];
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

void drawBattleCaughtBall(int cx, int cy, int outW=27, int outH=29) { drawCaptureBall(cx, cy, 0, min(outW, outH)); }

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

// Centre tactile de chaque zone sur la carte de la region.
void biomeZoneCenter(uint8_t biome,int &x,int &y) {
  static const int16_t X[7]={163,318,93,358,233,160,323};
  static const int16_t Y[7]={338,338,233,238,218,148,118};
  uint8_t i=biome<7?biome:0;
  x=X[i]; y=Y[i];
}

static uint32_t biomeRuns(uint8_t index,const uint16_t *&runs,const uint16_t *&palette) {
  // La foret est dans le firmware ; elle remplace aussi un decor absent.
  runs=RADAR_FORET_RUNS; palette=RADAR_FORET_PALETTE;
  if(index!=2) {
    const SceneArt art=sceneArt(SceneBiome,index);
    if(art && art.colors==RADAR_BIOME_COLORS) {
      runs=reinterpret_cast<const uint16_t*>(art.data); palette=art.pal; return art.size/2;
    }
  }
  return sizeof(RADAR_FORET_RUNS)/2;
}

void drawBiomeCanvasBackground(uint8_t biome) {
  // Sept decors originaux, composes specialement pour le cadran rond. Chaque
  // ressource 233x233 est affichee en pixel-perfect x2 sur les 466x466 pixels.
  // Aucune petite vignette n'est etiree et aucun ancien sol n'est superpose.
  const uint16_t *runs,*palette;
  const uint32_t runCount=biomeRuns(biome<7?biome:0,runs,palette);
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
    drawBiomeMap(biomeSelected);
    uint8_t pulse=(millis()/260)%4;
    static constexpr int16_t radarRadius[4]={32,58,87,116};
    constexpr int16_t radarSpan=radarRadius[3];
    for(uint8_t i=0;i<4;i++) {
      gfx->drawCircle(CX,CY,radarRadius[i]+1,C565(0x08,0x12,0x20));
      gfx->drawCircle(CX,CY,radarRadius[i],(i==pulse)?UI_WHITE:C565(0x61,0xda,0xf2));
      if(i==pulse) { gfx->drawCircle(CX,CY,radarRadius[i]-1,UI_WHITE); gfx->drawCircle(CX,CY,radarRadius[i]-2,UI_WHITE); }
    }
    gfx->drawFastHLine(CX-radarSpan,CY+1,radarSpan*2,C565(0x08,0x12,0x20));
    gfx->drawFastVLine(CX+1,CY-radarSpan,radarSpan*2,C565(0x08,0x12,0x20));
    gfx->drawFastHLine(CX-radarSpan,CY,radarSpan*2,C565(0x61,0xda,0xf2));
    gfx->drawFastVLine(CX,CY-radarSpan,radarSpan*2,C565(0x61,0xda,0xf2));
    drawBiomeSearchLabels(biomeSearchText(),battleBiomeName(biomeSelected),biomeSelected,(int32_t)(biomeSearchUntil-millis())<700);
    gfx->flush();
    return;
  }
  drawBiomePage(biomeChooseTitle());
  for(uint8_t biome=0;biome<7;biome++) {
    static const int16_t LX[7]={148,316,90,358,234,158,322},LY[7]={344,376,252,290,268,184,162};
    drawBiomeLabel(biome,battleBiomeName(biome),LX[biome],LY[biome]);
  }
  drawBiomeBack();
  gfx->flush();
}

void biomeTap(int16_t x,int16_t y) {
  if (!biomeSelectOpen || biomeSearchUntil) return;
  if (y>=400) {
    biomeSelectOpen=false; biomeDirty=true; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); return;
  }
  // La zone la plus proche du doigt : aucun recouvrement possible.
  int32_t nearest=90L*90L; uint8_t biome=7;
  for(uint8_t i=0;i<7;i++) {
    int bx,by; biomeZoneCenter(i,bx,by);
    const int32_t dx=x-bx,dy=y-by,d=dx*dx+dy*dy;
    if(d<nearest) { nearest=d; biome=i; }
  }
  if(biome<7) {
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
  // Une fiche au-dessus de chaque plateau, l'etat dans le bandeau.
  constexpr int LEFT=68, RIGHT=240, CARD_Y=84;
  if(exchangeStage==0) {
    drawDuelStatus(tr6("Cambia un Pokemon con un amigo","Trade a Pokemon with a friend","Echange un Pokemon avec un ami","Tausche ein Pokemon","Scambia un Pokemon con un amico","Troque um Pokemon com um amigo"),DUEL_HIT);
    drawTradeStart();
  } else if(exchangeStage==1) {
    if(exchangeDex) drawTradeCard(exchangeDex,0,exchangeShiny,LEFT,CARD_Y);
    if(localOffer.loaded) drawBattlePmd(localOffer,exchangeDex,147,244,72,true,false);
    drawDuelStatus(exchangeSaveFailed?tr6("No se puede leer la microSD","Cannot read the microSD","Impossible de lire la microSD","microSD nicht lesbar","Impossibile leggere la microSD","Erro ao ler o microSD"):
      exchangeDex?tr6("Que Pokemon das?","Which Pokemon do you give?","Quel Pokemon donnes-tu ?","Welches Pokemon gibst du?","Quale Pokemon dai?","Qual Pokemon voce da?"):
      tr6("Ningun Pokemon disponible","No Pokemon available","Aucun Pokemon disponible","Kein Pokemon verfuegbar","Nessun Pokemon disponibile","Nenhum Pokemon disponivel"),
      exchangeSaveFailed?DUEL_HURT:exchangeDex?DUEL_TURN:DUEL_WAIT);
    drawTradePick(exchangeDex!=0);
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
    if(exchangeRetired && elapsed>=2850) {
      drawTradeCard(peerDuel.dex,peerDuel.level,peerDuel.shiny,LEFT,CARD_Y);
      drawTradeCard(exchangeDex,own.level,exchangeShiny,RIGHT,CARD_Y);
      drawTradeEnd(dexName(peerDuel.dex),canLeave(millis()));
      return;
    }
    if(!exchangeRetired) {
      drawTradeCard(exchangeDex,own.level,exchangeShiny,LEFT,CARD_Y);
      if(joined) drawTradeCard(peerDuel.dex,peerDuel.level,peerDuel.shiny,RIGHT,CARD_Y);
    }
    char peer[40];
    snprintf(peer,sizeof(peer),tr6("Con %s","With %s","Avec %s","Mit %s","Con %s","Com %s"),selectedPeerName());
    const bool failed=exchangeSaveFailed || !ready || (lost && !exchangeRetired);
    const char *status=exchangeSaveFailed?tr6("Error microSD - Pokemon conservado","microSD error - Pokemon kept","Echec microSD - envoi conserve","microSD-Fehler - Pokemon behalten","Errore microSD - Pokemon conservato","Erro microSD - Pokemon mantido"):
      lost && !exchangeRetired?(own.receipt>=Stored?tr6("Copia recibida - Pokemon conservado","Copy received - Pokemon kept","Copie recue - envoi conserve","Kopie erhalten - Pokemon behalten","Copia ricevuta - Pokemon conservato","Copia recebida - Pokemon mantido"):tr6("Intercambio anulado - sin cambios","Trade cancelled - nothing changed","Echange annule - rien n'a change","Tausch abgebrochen - nichts geaendert","Scambio annullato - nulla e cambiato","Troca cancelada - nada mudou")):
      !ready?tr6("Radio no disponible","Radio unavailable","Radio indisponible","Funk nicht verfuegbar","Radio non disponibile","Radio indisponivel"):
      joined && !exchangeRetired?(own.receipt?tr6("Intercambiando - no apagar","Trading - do not turn off","Echange en cours - ne pas eteindre","Tausch laeuft - nicht ausschalten","Scambio in corso - non spegnere","Trocando - nao desligar"):tr6("Comprobando los Pokemon...","Checking the Pokemon...","Verification des Pokemon...","Pokemon werden geprueft...","Controllo dei Pokemon...","Verificando os Pokemon...")):
      joined?(elapsed>=2350?tr6("Los Pokemon salen...","The Pokemon come out...","Les Pokemon ressortent...","Die Pokemon kommen heraus...","I Pokemon escono...","Os Pokemon saem..."):elapsed>=1150?tr6("Intercambiando Poke Balls...","Swapping Poke Balls...","Echange des Poke Balls...","Pokebaelle werden getauscht...","Scambio delle Poke Ball...","Trocando as Poke Balls..."):elapsed>=650?tr6("Vuelven a las Poke Balls...","Back into the Poke Balls...","Retour dans les Poke Balls...","Zurueck in die Pokebaelle...","Rientro nelle Poke Ball...","De volta as Poke Balls..."):tr6("Los dos jugadores estan listos","Both players are ready","Les deux joueurs sont prets","Beide Spieler sind bereit","I due giocatori sono pronti","Os dois jogadores prontos")):
      exchangeChecking?tr6("Prueba de radio - 2 s","Radio check - 2 s","Verification radio - 2 s","Funktest - 2 s","Controllo radio - 2 s","Teste de radio - 2 s"):own.consent?tr6("Esperando su respuesta","Waiting for their answer","En attente de son accord","Warte auf Zustimmung","In attesa di risposta","Aguardando resposta"):own.target?peer:tr6("Buscando un PokeTama...","Looking for a PokeTama...","Recherche d'un PokeTama...","Suche ein PokeTama...","Ricerca di un PokeTama...","Procurando um PokeTama...");
    const bool ask=!failed && !joined && own.target && !exchangeChecking;
    drawDuelStatus(status,failed?DUEL_HURT:joined?DUEL_HIT:ask&&!own.consent?DUEL_TURN:DUEL_WAIT);
    if(joined && !failed) drawTradeProgress(exchangeRetired?80+min(elapsed,2850UL)*20/2850:10+own.receipt*23);
    if(exchangeSaveFailed || canLeave(millis())) drawDuelWait(ask,own.consent);
  }
}

static void renderLocalDuel() {
  using namespace LocalLink;
  bool art=drawArenaArt(gfx,"local",1);
  if(!art) {
    gfx->fillScreen(C565(18,40,78));
    gfx->fillRoundRect(302,184,106,26,13,C565(74,120,164));
    gfx->fillRoundRect(42,276,150,34,17,C565(74,120,164));
  }
  if(!drawBattleView(own.dex,own.shiny,false,STAGE_LOCAL_PLAYER) &&
     pmd.loaded && pet.speciesId==own.dex && pet.shiny==bool(own.shiny))
    drawBattlePmd(pmd,own.dex,110,302,104,true,false,&STAGE_LOCAL_PLAYER);
  if(own.target && !drawBattleView(peerDuel.dex,peerDuel.shiny,true,STAGE_LOCAL_ENEMY) && localOpponent.loaded)
    drawBattlePmd(localOpponent,peerDuel.dex,354,190,84,false,false,&STAGE_LOCAL_ENEMY);
  if(joined) {
    battlePanel(dexName(peerDuel.dex),peerDuel.level,2,DEX_TBL[peerDuel.dex].type1,peerDuel.shiny,80,64,196,theirHp,maxHp(peerDuel));
    battlePanel(dexName(own.dex),own.level,2,DEX_TBL[own.dex].type1,own.shiny,214,230,226,myHp,maxHp(own));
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
  if(joined && !lost && (!myHp || !theirHp)) { drawDuelEnd(myHp>0); return; }
  const DuelMood mood=anim&&lastAction==Attack?(lastMine?DUEL_HIT:DUEL_HURT):anim&&lastAction==Heal?DUEL_HEAL:
    active&&!anim&&myTurn()?DUEL_TURN:DUEL_WAIT;
  drawDuelStatus(status,mood);
  if(joined) {
    const bool enabled=active && canAttack(millis());
    drawDuelKeys(enabled,enabled&&!myDodge,enabled&&myHeals&&myHp<maxHp(own),myHeals);
  } else drawDuelWait(ready && own.target && !lost,own.consent);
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


void drawBonusBall(int x,int y,uint8_t ball,int w,int h) { drawCaptureBall(x, y, ball, min(w, h)); }

void renderBattle() {
  if (battleBallPicker) {
    battleDirty=false;
    drawBallPicker();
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
  if(!drawBattleNight(biome)) drawBiomeCanvasBackground(biome);
  drawBattleBaseFor(battleGroundStyleForDex(battleDex),true);
  drawBattleBaseFor(battleGroundStyleForDex(playerDex),false);

  // Zone sûre du cercle : aucune pointe ni information ne touche les bords.
  uint8_t enemySex=battleSpeciesGenderless(battleDex)?2:battleEnemySex;
  uint8_t playerSex=battleSpeciesGenderless(playerDex)?2:battlePlayerSex;
  if(duo.on) {
    for(int i=0;i<2;i++) {
      const int16_t dex=i?battleDex:duoFoeDex;
      battlePanelSmall(dexName(dex),i?TYPE_PSYCHIC:TYPE_ROCK,i?82:90,i?94:52,i?194:186,duo.foes[i].hp,duo.foes[i].maxHp,duo.foe==i,false);
    }
  } else battlePanel(dexName(battleDex),battleLevel,enemySex,foe.type1,battleEnemyShiny,80,64,196,battleRun.enemyHp,battleRun.enemyMaxHp);
  if(!duo.on && pet.isCaught(battleDex) && (battleCatchAnimPhase==0 || battleCatchAnimPhase>=3)) drawBattleCaughtBall(236,80,18,19);
  if(duo.on) {
    battlePanelSmall(pet.nick[0]?pet.nick:dexName(pet.speciesId),mine.type1,220,210,222,duo.mine[0].hp,duo.mine[0].maxHp,duo.me==0,pet.shiny);
    battlePanelSmall(duoName,DEX_TBL[duoDex].type1,220,252,214,duo.mine[1].hp,duo.mine[1].maxHp,duo.me==1,duoShiny);
  } else battlePanel(pet.nick[0]?pet.nick:dexName(pet.speciesId),battlePlayer.level,playerSex,mine.type1,pet.shiny,214,230,226,battleRun.playerHp,battleRun.playerMaxHp);

  // Taille propre a chaque espece, bornee a la place libre sur les plateformes.
  bool hideEnemy = battleCatchAnimPhase==2 || battleCatchAnimPhase==3 ||
                   (battleCatchAnimPhase==1 && millis()-battleCatchAnimStart>420UL);
  if(duo.on && duo.foes[0].hp && duo.foes[1].hp) {
    static const BattleStage LEFT={317,158,80,92,true}, RIGHT={396,166,80,92,true};
    drawBattleView(duoFoeDex,false,true,LEFT,true);
    drawBattleView(battleDex,false,true,RIGHT);
  } else if(duo.on && duo.foes[0].hp) drawBattleView(duoFoeDex,false,true,STAGE_ENEMY,true);
  else if(!hideEnemy && !drawBattleView(battleDex,battleEnemyShiny,true,STAGE_ENEMY)) {
    if (wildPmd.loaded) drawBattlePmd(wildPmd, battleDex, 354, 190, 84, false, false, &STAGE_ENEMY);
    else {
      const uint8_t *th=thumbs.get(battleDex);
      if (th) drawBattleThumb(th,battleDex,354,190,84,false,false,&STAGE_ENEMY);
    }
  }
  drawBattleShinyEntrance(354,146);
  if (duo.on && duo.mine[0].hp && duo.mine[1].hp) {
    static const BattleStage LEFT={82,290,92,112,true}, RIGHT={163,280,88,106,true};
    drawBattleView(duoDex,duoShiny,false,RIGHT,true);
    drawBattleView(playerDex,pet.shiny,false,LEFT);
  } else if (duo.on && duo.mine[1].hp) drawBattleView(duoDex,duoShiny,false,STAGE_PLAYER,true);
  else if (drawBattleView(playerDex,pet.shiny,false,STAGE_PLAYER)) {}
  else if (pmd.loaded) drawBattlePmd(pmd, playerDex, 110, 302, 104, true, false, &STAGE_PLAYER);
  else {
    const uint8_t *th=thumbs.get(playerDex);
    if (th) drawBattleThumb(th,playerDex,110,302,104,true,false,&STAGE_PLAYER);
  }
  drawBattleCatchAnimation();

  if (battleResolved) {
    drawBattleResult();
  } else {
    battleKeys(battleAttackMenuUntil!=0,battleRun.restUsesLeft);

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
      const int hintY = duo.on ? 138 : 126;
      gfx->fillRoundRect(118, hintY, hintW, 24, 8, tone);
      gfx->setTextColor(uiContrastText(tone));
      printCentered(hint, 118 + hintW / 2, hintY + 5, 2);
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
      gfx->fillRoundRect(msgX-8,297,msgW+16,18,8,C565(0x14,0x1a,0x30));
      gfx->setTextColor(UI_WHITE);
      gfx->setCursor(msgX,302); gfx->print(battleMsg);
    }
  }

  gfx->flush();
}

// ---------- ficha del bicho (deslizar vertical) ----------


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
  settingsPage = 7;
  clockDirty = true;
  sfxPlay(SFX_TAP);
  lockTouchBrief();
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
    { "Dormir descansa y cura.", "La luz controla el sueno.", "PWR corto apaga la pantalla.", "Ajusta el sonido en Sonido.", "Cambia el tema en Pantalla.", "Tu partida se guarda sola." },
    { "Bola: toca la bola.", "Atrapa: toca los iconos.", "Memo: repite los colores.", "Limpia: toca las manchas.", "Tipo: elige el tipo bueno.", "Juega para batir records." },
    { "El rival avisa su golpe.", "Esquiva para evitar golpes.", "Descansar recupera PS.", "Los tipos cambian el dano.", "Puedes huir del combate.", "Tras ganar, puedes atrapar." },
    { "Desliza para cambiar pagina.", "Toca un Pokemon para verlo.", "La Pokeball indica obtenido.", "Una estrella indica Shiny.", "Uno obtenido puede seguirte.", "Marcos: Ajustes > Pantalla." },
    { "Elige 15, 30 o 60 min.", "Salir consume energia.", "Usa otro mientras tanto.", "Vuelve a recoger el objeto.", "Hasta 3 de cada objeto.", "Abre la mochila para usarlo." },
  },
  {
    { "Feed it when it is hungry.", "Wash it when it gets dirty.", "Playing raises its joy.", "Petting builds your bond.", "Berries are under Food.", "Daily: complete 3 goals." },
    { "Sleep restores and heals.", "The light controls sleep.", "Short PWR turns screen off.", "Set volume under Sound.", "Change theme under Display.", "Your game saves itself." },
    { "Ball: tap the ball.", "Catch: tap the icons.", "Memo: repeat the colors.", "Clean: tap the stains.", "Type: choose a good type.", "Play to beat your records." },
    { "The foe shows its next move.", "Dodge to avoid a hit.", "Rest restores HP.", "Types change damage.", "You can run from battle.", "After a win, you can catch." },
    { "Swipe to change pages.", "Tap a Pokemon to see it.", "A Pokeball means you own it.", "A star marks a Shiny.", "An owned one can join you.", "Frames: Settings > Display." },
    { "Choose 15, 30 or 60 min.", "Leaving uses energy.", "Play with another meanwhile.", "Return to claim an item.", "Up to 3 of each item.", "Open the bag to use items." },
  },
  {
    { "Nourris-le quand il a faim.", "Lave-le quand il est sale.", "Jouer augmente sa joie.", "Les caresses creent un lien.", "Les baies sont dans Nourrir.", "Quotidien : fais 3 objectifs." },
    { "Dormir repose et guerit.", "La lumiere gere le sommeil.", "PWR court eteint l'ecran.", "Regle le volume dans Son.", "Change le theme: Affichage.", "Ta partie se sauvegarde." },
    { "Balle : touche la balle.", "Attrape : touche les icones.", "Memo : repete les couleurs.", "Nettoie : touche les taches.", "Type : choisis le bon type.", "Joue pour battre tes records." },
    { "L'ennemi annonce son coup.", "Esquive pour eviter un coup.", "Repos redonne des PV.", "Les types changent les degats.", "Tu peux fuir un combat.", "Apres victoire, capture-le." },
    { "Glisse pour changer de page.", "Touche un Pokemon: sa fiche.", "La Pokeball = deja obtenu.", "L'etoile indique un Shiny.", "Un obtenu peut te suivre.", "Cadres: Reglages > Affichage." },
    { "Choisis 15, 30 ou 60 min.", "Le depart coute de l'energie.", "Appelle un autre Pokemon.", "Reviens chercher ton objet.", "Le sac garde 3 de chaque objet.", "Ouvre le sac pour les utiliser." },
  },
  {
    { "Fuettere es bei Hunger.", "Bei Schmutz: waschen.", "Spielen macht es froh.", "Streicheln staerkt Bindung.", "Beeren findest du bei Essen.", "Taeglich: 3 Ziele schaffen." },
    { "Schlaf gibt Kraft und heilt.", "Das Licht steuert Schlaf.", "PWR kurz: Bildschirm aus.", "Lautstaerke unter Ton.", "Design unter Anzeige.", "Dein Spiel speichert selbst." },
    { "Ball: tippe den Ball an.", "Fangen: tippe die Symbole.", "Memo: Farben wiederholen.", "Putzen: Flecken antippen.", "Typ: guten Typ waehlen.", "Spiele fuer neue Rekorde." },
    { "Gegner zeigt seinen Zug.", "Ausweichen meidet Treffer.", "Ruhen gibt KP zurueck.", "Typen aendern den Schaden.", "Du kannst auch fliehen.", "Nach dem Sieg: fangen." },
    { "Wische fuer neue Seiten.", "Tippe ein Pokemon an.", "Pokeball: bereits erhalten.", "Ein Stern zeigt ein Shiny.", "Erhaltene koennen folgen.", "Rahmen: Anzeige im Menue." },
    { "Waehle 15, 30 oder 60 Min.", "Der Start kostet Energie.", "Spiele mit einem anderen.", "Hol danach einen Fund ab.", "Bis zu 3 je Gegenstand.", "Nutze Dinge aus der Tasche." },
  },
  {
    { "Dagli cibo quando ha fame.", "Lavalo quando e sporco.", "Giocare aumenta la gioia.", "Le carezze creano legame.", "Le bacche sono in Cibo.", "Ogni giorno: 3 obiettivi." },
    { "Dormire riposa e cura.", "La luce regola il sonno.", "PWR breve spegne lo schermo.", "Volume nel menu Audio.", "Tema nel menu Schermo.", "Il gioco si salva da solo." },
    { "Palla: tocca la palla.", "Prendi: tocca le icone.", "Memo: ripeti i colori.", "Pulisci: tocca le macchie.", "Tipo: scegli il tipo giusto.", "Gioca per battere i record." },
    { "Il nemico avvisa la mossa.", "Schiva per evitare colpi.", "Riposo ripristina i PS.", "I tipi cambiano i danni.", "Puoi fuggire dalla lotta.", "Dopo la vittoria, cattura." },
    { "Scorri per cambiare pagina.", "Tocca un Pokemon: la scheda.", "Pokeball: gia ottenuto.", "Una stella indica Shiny.", "Uno ottenuto puo seguirti.", "Cornici: menu Schermo." },
    { "Scegli 15, 30 o 60 min.", "Partire consuma energia.", "Usane un altro intanto.", "Torna a ritirare un oggetto.", "Fino a 3 per ogni oggetto.", "Usa gli oggetti dallo zaino." },
  },
  {
    { "Da comida se tiver fome.", "Da banho quando esta sujo.", "Jogar aumenta a alegria.", "Carinho reforca o laco.", "Bagas ficam em Comida.", "Diario: cumpre 3 metas." },
    { "Dormir descansa e cura.", "A luz controla o sono.", "PWR curto apaga o ecra.", "Volume no menu Som.", "Tema no menu Tela.", "O jogo guarda-se sozinho." },
    { "Bola: toca na bola.", "Apanha: toca nos icones.", "Memo: repete as cores.", "Limpa: toca nas manchas.", "Tipo: escolhe o tipo certo.", "Joga para bater recordes." },
    { "O rival avisa o golpe.", "Desvia para evitar golpes.", "Descanso recupera PS.", "Os tipos mudam o dano.", "Podes fugir do combate.", "Depois de vencer, apanha." },
    { "Desliza para mudar pagina.", "Toca num Pokemon: a ficha.", "Pokeball: ja foi obtido.", "A estrela indica Shiny.", "Um obtido pode seguir-te.", "Molduras: menu Tela." },
    { "Escolhe 15, 30 ou 60 min.", "Sair gasta energia.", "Usa outro enquanto isso.", "Volta para recolher o item.", "Ate 3 de cada objeto.", "Usa os itens da mochila." },
  },
};


void openHelp() {
  helpIntro = false;
  helpPage = 0;
  helpOpen = true;
  clockOpen = false;
  helpDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void helpTap(int16_t x, int16_t y) {
  if (helpIntro) {                             // un seul bouton : jouer
    if (y < 340) return;
    helpOpen = helpIntro = false;
    markUiDirty(); lockTouchBrief(); sfxPlay(SFX_GAME_START);
    return;
  }
#ifdef POKETAMA_TEST_MENU
  if (helpPage==HELP_PAGE_COUNT+HELP_VISUAL) {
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
  if (cardBackHit(x,y)) {
    helpOpen = false;
    clockOpen = true;
    clockDirty = true;
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }
  const int step = cardArrowHit(x,y);
  if (step) { helpPage = (uint8_t)((helpPage + HELP_VISIBLE_COUNT + step) % HELP_VISIBLE_COUNT); helpDirty = true; lockTouchBrief(); sfxPlay(SFX_MENU); }
}

const char *frameTemplateName(uint8_t frame) {
  static const StrId NAMES[] = {
    S_FRAME_NONE, S_FRAME_CLASSIC, S_FRAME_POKEBALL,
    S_FRAME_GOLD, S_FRAME_SILVER, S_FRAME_NEON
  };
  return frame < 6 ? T(NAMES[frame]) : T(S_FRAME_NONE);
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

#include "pokeball_sprite.h"
#include "gauge_icons.h"
#include "side_icons.h"
#include "mood_faces.h"
#include "card_pages.h"
#include "menu_pages.h"
#include "starter_pages.h"
#include "game_pages.h"

void renderClock() {
  if (settingsPage==1) renderDisplaySettings();
  else if (settingsPage==2) renderSoundSettings();
  else if (settingsPage==3) renderTimeSettings();
  else if (settingsPage==4) renderResetSettings();
  else if (settingsPage==5) renderFrameSettings();
  else if (settingsPage==6) renderBoxBackgroundSettings();
  else if (settingsPage==7) renderGeneralSettings();
  else renderSettingsMain();
}

static void settingsGo(uint8_t page) {
  settingsPage=page; clockDirty=true; sfxPlay(SFX_MENU); lockTouchBrief();
}

// Chaque sous-page revient a la page qui la contient, puis aux reglages.
void settingsBack() {
  if (settingsPage==6) pet.setBoxBackground(boxBgPreview);
  if (settingsPage==0) { clockOpen=false; if (!backToMenu(PAGE_HUB)) markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  settingsGo(settingsPage==5 || settingsPage==6 ? 1 : settingsPage==3 || settingsPage==4 ? 7 : 0);
}

void clockTap(int16_t x,int16_t y) {
  if (cardBackHit(x,y)) { settingsBack(); return; }
  const int8_t row=menuRowAt(x,y);
  if (settingsPage==0) {
    if (row==0) settingsGo(1);
    else if (row==1) settingsGo(2);
    else if (row==2) settingsGo(7);
    else if (row==3) openHelp();
  } else if (settingsPage==1) {
    if (row==0) { setDarkMode(!darkMode); settingsGo(1); }
    else if (row==1) settingsGo(5);
    else if (row==2) { boxBgPreview=pet.boxBackground; settingsGo(6); }
    else if (row==3) { setGymPlace(3-gymPlace); settingsGo(1); }
  } else if (settingsPage==7) {
    if (row==0) settingsGo(3);
    else if (row==1) { setLang((Lang)((gLang+1)%LANG_COUNT)); settingsGo(7); }
    else if (row==2) { setPowerSave(!powerSave); settingsGo(7); }
    else if (row==3) settingsGo(4);
  } else if (settingsPage==2) {
    if (row==0) { audioSetMusicEnabled(!audioMusicEnabled()); clockDirty=true; sfxPlay(SFX_LEVEL); }
    else if (x>=58 && x<=408 && y>=174 && y<=268) {
      int value=(int32_t)(x-76)*100/314;
      audioSetVolume((uint8_t)constrain(value,0,100));
      clockDirty=true; if(audioEnabled()) sfxPlay(SFX_LEVEL);
    }
  } else if (settingsPage==3) {
    if (y>=204 && y<=282) {
      if (x>=80 && x<153) clockH=(clockH+23)%24;
      else if (x>=153 && x<228) clockH=(clockH+1)%24;
      else if (x>=240 && x<313) clockM=(clockM+59)%60;
      else if (x>=313 && x<388) clockM=(clockM+1)%60;
      clockDirty=true;
    } else if (x>=96 && x<=370 && y>=298 && y<350) applyClock();
  } else if (settingsPage==4) {
    if (x>=64 && x<=402 && y>=286 && y<=342) { pet.factoryReset(); delay(120); ESP.restart(); }
  } else if (settingsPage==5 || settingsPage==6) {
    const int step=y>=196 && y<=270 ? (x>=66 && x<=140 ? -1 : x>=326 && x<=400 ? 1 : 0) : 0;
    if (!step) return;
    if (settingsPage==6) {
      boxBgPreview=(uint8_t)((boxBgPreview+BOX_BG_COUNT+step)%BOX_BG_COUNT);
      pet.boxBackground=boxBgPreview; // application immédiate, sans redémarrage
      cardDirty=true;
      settingsGo(6);
    } else if (uint8_t count=pet.unlockedCollectionFrameCount()) {
      pet.setCollectionFrame((uint8_t)((pet.collectionFrame+count+step)%count));
      settingsGo(5);
    }
  }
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



// Dessin par segments horizontaux : bien moins d'appels graphiques qu'un pixel
// après l'autre, et rendu net "sprite" à l'échelle 1.


// Page Caractere : uniquement la personnalite et ses deux indicateurs.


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


// pagina 2: objetivos diarios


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
    if(!duplicate) boxCaptures[boxCaptureCount++]={int16_t(dex),shiny,id,current!=0,sent,bytes[0]==2};
  }
}
static bool boxExtra(const BoxEntry &entry,uint16_t index) {
  if(entry.sent || entry.shiny!=(boxFavoriteView==3)) return false;
  if(entry.hasProfile || entry.additional) return true;
  if(!pet.isCaught(entry.dex)) return false;
  if(pet.legacyCaptureWasSent(entry.dex)) return true;
  if(entry.shiny!=pet.isShinyRegistered(entry.dex)) return true;
  for(uint16_t i=0;i<index;i++)
    if(!boxCaptures[i].additional && boxCaptures[i].dex==entry.dex && boxCaptures[i].shiny==entry.shiny) return true;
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


// pagina 3: combate (4 barras + botones)

// pagina 2: medallas con etiqueta descriptiva

// pagina 3: progreso (nivel, evolucion, descuidos) — saca a la luz mecanicas
// que antes eran invisibles (cuanto falta para subir/evolucionar y por que)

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

// Le Pokemon parti (ou, avant le depart, celui de l'accueil) dans le paysage.
void drawExplorer(bool walking) {
  const int16_t dex = pet.expeditionEndEpoch && pet.explorerDex ? pet.explorerDex : pet.speciesId;
  const bool here = dex == pet.speciesId && (!pet.expeditionEndEpoch || pet.explorerId == pet.activeCaptureId || !pet.explorerDex);
  if (!here && !galleryPmd.loaded) galleryPmd.load(dex, pet.explorerShiny);
  PmdMon &m = here ? pmd : galleryPmd;
  if (!m.loaded) return;
  // Les plus grands (Rayquaza, Lugia...) sont reduits pour tenir dans la scene,
  // d'apres toutes les images de l'arret et de la marche : taille stable.
  static int zoom = 0; static int16_t zoomDex = 0; static const uint8_t *zoomFor = nullptr;
  if (zoomDex != dex || zoomFor != m.blob) {
    int tall = 1, wide = 1, visibleW = 1, visibleH = 1;
    for (uint8_t k : { PMD_IDLE, PMD_WALKR }) {
      const PmdAct &a = m.acts[k];
      int x0 = a.w, x1 = -1, y0 = a.h, y1 = -1;
      for (uint32_t i = 0, n = (uint32_t)a.frames * a.w * a.h; i < n; i++) {
        if (a.data[i] == 0xFF) continue;
        const int x = i % a.w, y = i / a.w % a.h;
        x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y);
      }
      if (x1 < 0) continue;
      tall = max(tall, (a.base ? a.base : a.h) - y0);
      wide = max(wide, 2 * max(a.w / 2 - x0, x1 + 1 - a.w / 2));
      if (k == PMD_IDLE) {                  // premiere image : meme mesure que les fiches
        x0 = a.w; x1 = -1; y0 = a.h; y1 = -1;
        for (int i = 0; i < a.w * a.h; i++) if (a.data[i] != 0xFF) { x0 = min(x0, i % a.w); x1 = max(x1, i % a.w); y0 = min(y0, i / a.w); y1 = max(y1, i / a.w); }
        if (x1 >= 0) { visibleW = x1 - x0 + 1; visibleH = y1 - y0 + 1; }
      }
    }
    zoom = min(pokemonCardZoom(dex, visibleW, visibleH), min(EXP_POKE_H * 256 / tall, EXP_POKE_W * 256 / wide));
    zoomDex = dex; zoomFor = m.blob;
  }
  const PmdAct &a = m.acts[walking && m.has(PMD_WALKR) ? PMD_WALKR : PMD_IDLE];
  if (!a.frames) return;
  drawSpriteZoom(gfx->getFramebuffer(), LCD_WIDTH, LCD_HEIGHT, a.data + (uint32_t)pmdFrameAt(a, millis(), true) * a.w * a.h, a.w, {0,0,a.w,a.h}, m.pal,
                 CX - a.w * zoom / 512, EXP_SCENE_Y + EXP_SCENE_H - 24 - (a.base ? a.base : a.h) * zoom / 256, zoom, false, INK_K);
}

void bagTap(int16_t x, int16_t y) {
  cardDirty = true;
  lockTouchBrief();
  if (expeditionTrainChoiceOpen) {
    const int8_t stat = y >= 172 && y <= 238 && x >= 74 && x <= 398 ? (x - 74) / 108 : -1;
    if (stat < 0) sfxPlay(SFX_TAP);
    else sfxPlay(stat <= TRAIN_STAT_SPE && pet.useExpeditionItem(EXP_ITEM_TRAIN, stat) ? SFX_ITEM_USE : SFX_DENY);
    expeditionTrainChoiceOpen = false;
    return;
  }
  if (bagBerry < BERRY_COUNT) {                 // fenetre d'une baie
    if (y >= BERRY_KEYS_Y && y < BERRY_KEYS_Y + 50 && x >= CARE_CLOSE_X && x < CARE_CLOSE_X + CARE_KEY_W) {
      if (!pet.eatBerry(bagBerry)) { sfxPlay(SFX_DENY); return; }
      sfxPlay(SFX_EAT);
    } else sfxPlay(SFX_TAP);
    bagBerry = BERRY_COUNT;
    return;
  }
  if (y >= BAG_TAB_Y - 4 && y < BAG_TAB_Y + 48) {
    if (x >= BAG_TAB_X && x < BAG_TAB_X + 4 * BAG_TAB_STEP) { bagPocket = (x - BAG_TAB_X) / BAG_TAB_STEP; sfxPlay(SFX_MENU); }
    return;
  }
  if (y < BAG_ROW_Y || y >= 354 || x < 50 || x > 416) return;
  if (bagPocket == 3) {
    const uint8_t i = (y - BAG_ROW_Y) / BAG_BERRY_STEP * 2 + (x >= 233);
    if (i < BERRY_COUNT && pet.berries[i]) { bagBerry = i; sfxPlay(SFX_MENU); } else sfxPlay(SFX_DENY);
    return;
  }
  const uint8_t row = (y - BAG_ROW_Y) / BAG_ROW_STEP;
  if (bagPocket == 1 && row < REMEDY_COUNT) { cardOpen = false; sfxPlay(SFX_MENU); openCare(); }
  else if (bagPocket == 2 && row < EXP_ITEM_COUNT) {
    if (!pet.itemCounts[row] || pet.away()) sfxPlay(SFX_DENY);
    else if (row == EXP_ITEM_TRAIN) { expeditionTrainChoiceOpen = true; sfxPlay(SFX_MENU); }
    else sfxPlay(pet.useExpeditionItem((ExpeditionItem)row) ? SFX_ITEM_USE : SFX_DENY);
  }
}

void expeditionCardTap(int16_t x, int16_t y) {
  const uint32_t nowEpoch = expeditionNowEpoch();
  const bool active = pet.expeditionActive(nowEpoch), ready = pet.expeditionReady(nowEpoch);
  const bool ask = expeditionRecallAsk;
  expeditionRecallAsk = false;
  cardDirty = true;
  if (y >= EXP_KEYS_Y - 2 && y < EXP_KEYS_Y + 46) {
    if (active && x >= EXP_LEFT_X && x < EXP_LEFT_X + EXP_KEY_W) {
      if (ask) { pet.recallExpedition(); galleryPmd.unload(); sfxPlay(SFX_TAP); }
      else { expeditionRecallAsk = true; sfxPlay(SFX_MENU); }
      lockTouchBrief();
    } else if (x >= 150 && x < EXP_BAG_X + EXP_KEY_W) showCard(PAGE_BAG);
    return;
  }
  if (y < EXP_ROW_Y - 2 || y > EXP_ROW_Y + 54 || x < 58 || x >= 418) return;
  if (ready) {
    const ExpeditionItem item = pet.claimExpedition(nowEpoch);
    if (item != EXP_ITEM_NONE) { expeditionLootItem = item; galleryPmd.unload(); }
    sfxPlay(item != EXP_ITEM_NONE ? SFX_EXPEDITION_CLAIM : SFX_DENY);
  } else if (!active) {
    static const uint8_t minutes[3] = { 15, 30, 60 };
    const bool gone = pet.startExpedition(minutes[(x - 58) / 120], nowEpoch, (uint8_t)random(100), (uint8_t)random(3));
    sfxPlay(gone ? SFX_EXPEDITION_START : SFX_DENY);
  }
  lockTouchBrief();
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

static const char *const HOENN_LEADER_NAMES[LANG_COUNT][8] = {
  { "PETRA", "MARCIAL", "ERICO", "CANDELA", "NORMAN", "ALANA", "VITO Y LETI", "PLUBIO" },
  { "ROXANNE", "BRAWLY", "WATTSON", "FLANNERY", "NORMAN", "WINONA", "TATE & LIZA", "WALLACE" },
  { "ROXANNE", "BASTIEN", "VOLTERE", "ADRIANE", "NORMAN", "ALIZEE", "LEVY & TATIA", "MARC" },
  { "FELIZIA", "KAMILLO", "WALTER", "FLAVIA", "NORMAN", "WIBKE", "BEN & SVENJA", "WASSILI" },
  { "PETRA", "RUDI", "WALTER", "FIAMMETTA", "NORMAN", "ALICE", "TELL & PAT", "ADRIANO" },
  { "ROXANNE", "BRAWLY", "WATTSON", "FLANNERY", "NORMAN", "WINONA", "TATE & LIZA", "WALLACE" }
};
const char *arenaLeaderName(uint8_t region, uint8_t index) {
  if (region == 2) return index < 8 ? HOENN_LEADER_NAMES[gLang < LANG_COUNT ? gLang : LANG_EN][index] : "?";
  return region ? johtoLeaderName(index) : kantoLeaderName(index);
}
const char *arenaTitle(uint8_t region) {
  static const char *const L[LANG_COUNT] = { "LIGAS HOENN", "HOENN GYMS", "ARENES HOENN", "HOENN-ARENEN", "PALESTRE HOENN", "GINASIOS HOENN" };
  if (region == 2) return L[gLang < LANG_COUNT ? gLang : LANG_EN];
  return region ? johtoArenaTitle() : kantoArenaTitle();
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

void drawHoennBadge(int cx,int cy,uint8_t index,bool earned,bool large) {
  if (!drawArenaSprite("hoenn",large?"badge64":"badge32",index,cx,cy,true,earned))
    gfx->drawCircle(cx,cy,large?24:12,earned?UI_WHITE:uiLine());
}
void drawArenaBadge(uint8_t region,int cx,int cy,uint8_t index,bool earned,bool large) {
  if (region==2) drawHoennBadge(cx,cy,index,earned,large);
  else if (region) drawJohtoBadge(cx,cy,index,earned,large);
  else drawKantoBadge(cx,cy,index,earned,large);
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

uint8_t hoennBadgeCount() {
  uint8_t n=0;
  for(uint8_t i=0;i<8;i++) if(pet.hasHoennBadge(i)) n++;
  return n;
}

uint8_t hoennCaughtCount() {
  uint8_t count=0;
  for(int16_t dex=252;dex<=386;dex++) if(pet.isCaught(dex)) count++;
  return count;
}

bool hasArenaBadge(uint8_t region, uint8_t index) {
  return region==2 ? pet.hasHoennBadge(index) : region ? pet.hasJohtoBadge(index) : pet.hasKantoBadge(index);
}
uint8_t arenaBadgeCount(uint8_t region) {
  return region==2 ? hoennBadgeCount() : region ? johtoBadgeCount() : kantoBadgeCount();
}
uint8_t arenaCaughtCount(uint8_t region) {
  return region==2 ? hoennCaughtCount() : region ? johtoCaughtCount() : kantoCaughtCount();
}
// Kanto et Hoenn sont ouverts des le debut ; Johto suit les huit badges Kanto.
// Chaque region s'ouvre avec les 8 badges de la precedente : Kanto, Johto, Hoenn.
bool regionOpen(uint8_t region) {
  return region<ARENA_REGIONS && (region==0 || arenaBadgeCount(region-1)==8);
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

void drawHoennArenaBackground(uint8_t index) {
  static const uint16_t floorCol[8]={
    C565(0x5a,0x40,0x34), C565(0x78,0x28,0x44), C565(0x1c,0x24,0x4c), C565(0x58,0x1c,0x1c),
    C565(0x74,0x44,0x2c), C565(0x28,0x54,0x98), C565(0x48,0x20,0x78), C565(0x0c,0x44,0x68)
  };
  index%=8;
  if (!drawArenaArt(gfx,"hoenn",index)) gfx->fillScreen(floorCol[index]);
  // Cartouches entierement dans l'ecran rond, avec un filet de la couleur du type.
  const uint16_t edge=lerp565(floorCol[index],UI_WHITE,5,10);
  gfx->fillRoundRect(64,70,150,36,12,floorCol[index]); gfx->drawRoundRect(64,70,150,36,12,edge); gfx->drawRoundRect(65,71,148,34,11,edge);
  gfx->fillRoundRect(252,70,150,62,12,floorCol[index]); gfx->drawRoundRect(252,70,150,62,12,edge); gfx->drawRoundRect(253,71,148,60,11,edge);
}

void renderCardKantoGyms() {
  const uint8_t region = arenaRegion;

  if (arenaRequirementInfo >= 0) { renderArenaGoals(region, (uint8_t)arenaRequirementInfo); return; }

  if (kantoArenaDetail >= 0) {
    uint8_t i=(uint8_t)kantoArenaDetail;
    if(region==2) { drawHoennArenaBackground(i); drawArenaSprite("hoenn","leader",i,78,ARENA_FEET_Y,false,true); }
    else if(region) { drawJohtoArenaBackground(i); drawJohtoLeaderSprite(78,ARENA_FEET_Y,i); }
    else { drawKantoArenaBackground(i); drawKantoLeaderSprite(96,ARENA_FEET_Y,i); }
    drawArenaBadge(region,CX,233,i,hasArenaBadge(region,i),true);
    gfx->setTextColor(UI_WHITE); gfx->setTextSize(3);
    const char *leader=arenaLeaderName(region,i);
    if (region == 2) { const int big = strlen(leader) <= 7 ? 3 : 2; const int w = strlen(leader) * 6 * big; gfx->setTextSize(w <= 146 ? big : 1); gfx->setCursor(139 - (w <= 146 ? w : w / 2) / 2, big == 3 ? 77 : 81); }
    else gfx->setCursor(124-(int)strlen(leader)*9,80);
    gfx->print(leader);
    gfx->setTextSize(2); gfx->setTextColor(UI_WHITE);
    int16_t leaderDex=LEADER_DEX[region][i];
    uint8_t leaderLevel=LEADER_LEVEL[region][i];
    const char *mon=dexName(leaderDex);
    const int16_t partner=arenaPartnerDex(region,i);
    if(partner) { gfx->setCursor(327-(int)strlen(dexName(partner))*6,77); gfx->print(dexName(partner)); }
    gfx->setCursor((region==2?327:334)-(int)strlen(mon)*6,partner?95:region==2?81:88); gfx->print(mon);
    if(partner) gfx->setTextSize(1);
    char lv[12]; snprintf(lv,sizeof(lv),tr6("NV. %u","LV. %u","NIV. %u","LV. %u","LV. %u","NV. %u"),leaderLevel);
    gfx->setCursor((region==2?327:334)-(int)strlen(lv)*(partner?3:6),partner?115:region==2?106:112); gfx->print(lv);
    if(partner) {
      const uint8_t *th=thumbs.get(partner);
      if(th) drawBattleThumb(th,partner,357,ARENA_FEET_Y-4,64,false,false);
    }
    if(galleryPmd.loaded) {
      drawBattlePmd(galleryPmd,leaderDex,partner?417:region?388:371,ARENA_FEET_Y,partner?68:92,false,false);
    }
    else {
      const uint8_t *th=thumbs.get(leaderDex);
      if(th) drawBattleThumb(th,leaderDex,region?388:371,ARENA_FEET_Y,86,false,false);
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

  renderArenaList(region, arenaBadgeCount(region));
}

void renderCard() {
  cardDirty = false;
  if (cardPage == PAGE_ARENAS) { cardOpen = false; arenaPopupPending = true; return; }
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
  else if (cardPage == PAGE_HUB) renderCardHub();
  else if (cardPage == PAGE_COLLECTION) renderCardCollection();
  else if (cardPage == PAGE_BAG) renderCardBag();
  else renderCardExpedition();

  // Pages remontées + vrai bouton RETOUR.
  const uint8_t *family;
  const uint8_t familyCount = cardFamily(cardPage, family);
  const bool arenaDetail = cardPage == 3 && (kantoArenaDetail >= 0 || arenaRequirementInfo >= 0);
  const bool boxArrows = cardPage == 1 && boxSelectionDex <= 0 && boxFavoriteView != 1 && boxFavoriteView != 2 && boxPageCount() > 1;
  if ((cardPage == 8 && expeditionLootItem != EXP_ITEM_NONE) || (cardPage == PAGE_BAG && bagBerry < BERRY_COUNT)) { gfx->flush(); return; }
  if (cardPage != 1 || boxSelectionDex <= 0) cardNav(boxArrows || (familyCount > 1 && !arenaDetail));
  if (familyCount > 1 && !arenaDetail) cardDots(cardFamilyIndex(cardPage), familyCount);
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
void drawMiniature(const uint8_t *b, int cx, int cy, int room, int maxZoom, bool sil, uint16_t shade) {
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
  const uint16_t ink = shade ? shade : gNight ? C565(0x4c,0x60,0x7a) : INK_K;  // silhouette lisible en sombre
  if (sharp) drawSpriteZoom(fb, LCD_WIDTH, LCD_HEIGHT, data, stride, {minX, minY, w, h}, colors, x, y, zoom, sil, ink);
  else drawSpriteSmooth(fb, LCD_WIDTH, LCD_HEIGHT, data, stride, {minX, minY, w, h}, colors, x, y, zoom, sil, ink);
}

// Pokedex rouge, Shinydex violet a etoiles : appareil plein ecran, bandeau
// bombe avec l'objectif et les voyants, puis l'ecran encastre.
static uint16_t dexTone(uint8_t part) {   // 0 haut, 1 bas, 2 bandeau, 3 lisere, 4 ecran, 5 case vue, 6 case inconnue, 7 silhouette
  static const uint16_t C[2][8] = {
    { C565(0xe8,0x44,0x50), C565(0xb4,0x1c,0x38), C565(0xc2,0x24,0x3c), C565(0xff,0x8c,0x8c), C565(0xc4,0xe2,0xd8), C565(0xff,0xff,0xff), C565(0xd6,0xec,0xe4), C565(0x86,0xa6,0xa4) },
    { C565(0x94,0x68,0xe4), C565(0x58,0x30,0xa8), C565(0x6c,0x40,0xc0), C565(0xc8,0xa8,0xff), C565(0xd6,0xca,0xf0), C565(0xff,0xfc,0xf0), C565(0xe4,0xda,0xf8), C565(0x9c,0x8c,0xc0) } };
  return C[shinyDexMode][part];
}
static void dexSpark(int x, int y, int r, uint16_t c) {
  for (int k = -r; k <= r; k++) { const int w = (r - abs(k)) * (r - abs(k)) / (r * 2); gfx->drawFastHLine(x - w, y + k, w * 2 + 1, c); }
}
static void dexScreen(int x, int y, int w, int h) {
  gfx->fillRoundRect(x - 7, y - 3, w + 14, h + 14, 22, lerp565(dexTone(1), C565(0x10,0x08,0x18), 5, 10));
  gfx->fillRoundRect(x - 7, y - 7, w + 14, h + 14, 22, C565(0x26,0x2c,0x44));
  gfx->fillRoundRect(x, y, w, h, 16, dexTone(4));
}
void drawPokedexShell(bool detail) {
  for (int y = 0; y < 466; y++) gfx->drawFastHLine(0, y, 466, lerp565(dexTone(0), dexTone(1), y, 466));
  const uint16_t rim = lerp565(dexTone(0), dexTone(1), 6, 10);
  for (int r = 226; r <= 229; r++) gfx->drawCircle(CX, CX, r, rim);
  if (shinyDexMode) {
    static const int16_t S[8][3] = { {44,170,9}, {424,160,7}, {40,318,6}, {428,322,9}, {96,356,8}, {372,364,6}, {110,404,5}, {358,404,8} };
    for (uint8_t i = detail ? 0 : 1; i < 8; i++) dexSpark(S[i][0], S[i][1], S[i][2], i & 1 ? C565(0xff,0xe0,0x70) : dexTone(3));
  }
  // Bandeau bombe et son lisere clair.
  for (int x = 0; x < 466; x++) {
    const float k = (x - 233) / 233.0f; const int h = 60 + (int)(16 * (1.0f - k * k));
    gfx->drawFastVLine(x, 0, h, dexTone(2)); gfx->drawFastVLine(x, h, 3, dexTone(3));
  }
  static const uint16_t LED[3] = { C565(0xff,0x5c,0x50), C565(0xff,0xd0,0x40), C565(0x68,0xdc,0x68) };
  for (uint8_t i = 0; i < 3; i++) {
    gfx->fillCircle(CX - 18 + i * 18, 17, 6, C565(0x26,0x2c,0x44)); gfx->fillCircle(CX - 18 + i * 18, 17, 4, LED[i]);
    gfx->fillRect(CX - 20 + i * 18, 14, 2, 2, UI_WHITE);
  }
  if (detail) return;
  const char *title = shinyDexMode ? "SHINYDEX" : "POKEDEX";
  const int x = CX - ((int)strlen(title) * 18 + 42) / 2;
  gfx->fillCircle(x + 15, 47, 16, UI_WHITE); gfx->fillCircle(x + 15, 47, 13, C565(0x26,0x2c,0x44));
  gfx->fillCircle(x + 15, 47, 11, C565(0x2c,0x90,0xe0)); gfx->fillCircle(x + 13, 45, 7, C565(0x6c,0xc8,0xff));
  gfx->fillCircle(x + 11, 42, 3, UI_WHITE);
  cardText(title, x + 44, 38, 3, lerp565(dexTone(2), C565(0x10,0x08,0x18), 6, 10)); cardText(title, x + 42, 36, 3, UI_WHITE);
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
  const DexEntry &d = DEX_TBL[dex];
  char line[40];
  gfx->fillRoundRect(58, 82, 350, 296, 24, dexTone(3));
  gfx->fillRoundRect(61, 85, 344, 290, 21, uiPanel());
  gfx->fillRoundRect(61, 85, 344, 44, 21, dexTone(2)); gfx->fillRect(61, 108, 344, 21, dexTone(2));
  snprintf(line, sizeof(line), "N.%03u  %s", displayedDexNumber(dex), dexName(dex));
  cardTextC(line, CX, 100, 2, UI_WHITE);
  cardText(tr6("TIPO","TYPE","TYPE","TYP","TIPO","TIPO"), 82, 144, 1, cardSub());
  int x = 160;
  cardTypeChip(x, 139, d.type1);
  if (d.type2 != TYPE_NONE) cardTypeChip(x + strlen(battleTypeName(d.type1)) * 6 + 24, 139, d.type2);
  cardText(pokedexHabitatLabel(), 82, 169, 1, cardSub());
  cardText(pokedexHabitatName(d.biome), x, 165, 2, uiInk());
  const char *const label[4] = { tr6("PS","HP","PV","KP","PS","PS"), tr6("ATQ","ATK","ATQ","ANG","ATT","ATQ"),
                                 tr6("DEF","DEF","DEF","VER","DIF","DEF"), tr6("VEL","SPD","VIT","INI","VEL","VEL") };
  const uint16_t value[4] = { d.bHp, d.bAtk, d.bDef, d.bSpe };
  static const uint16_t TONE[4] = { C565(0x40,0xb8,0x58), C565(0xe8,0x60,0x48), C565(0x38,0x90,0xe0), C565(0xf0,0xb0,0x30) };
  for (uint8_t i = 0; i < 4; i++) {
    const int y = 192 + i * 23;
    cardText(label[i], 82, y, 2, uiInk());
    cardGauge(132, y + 2, 200, 11, value[i], 180, TONE[i]);
    snprintf(line, sizeof(line), "%u", value[i]); cardTextR(line, 384, y, 2, uiInk());
  }
  if(dex==DEX_EEVEE) snprintf(line,sizeof(line),tr6("EVOL: 5 FORMAS N.%u","EVOL: 5 FORMS N.%u","EVOL: 5 FORMES N.%u","EVOL: 5 FORMEN N.%u","EVOL: 5 FORME N.%u","EVOL: 5 FORMAS N.%u"),d.evolveLevel);
  else if(d.evolvesTo) snprintf(line,sizeof(line),tr6("EVOL: %s N.%u","EVOL: %s L.%u","EVOL: %s N.%u","ENTW: %s L.%u","EVOL: %s L.%u","EVOL: %s N.%u"),dexName(d.evolvesTo),d.evolveLevel);
  else snprintf(line,sizeof(line),"%s", tr6("SIN EVOLUCION","NO EVOLUTION","PAS D'EVOLUTION","KEINE ENTWICKLUNG","NESSUNA EVOLUZIONE","SEM EVOLUCAO"));
  gfx->fillRoundRect(76, 288, 314, 26, 10, darkMode ? uiPanel2() : cardTrack());
  cardTextC(line, CX, 294, cardFit(line, 300, 2), uiInk());
  battleKey(136, 324, 194, 42, T(S_LAN_BACK), dexTone(2));
}

// Le Pokedex et le Shinydex gardent leurs couleurs de jour, mode sombre ou non.
struct DaylightOnly {
  const bool dark = darkMode, night = gNight;
  DaylightOnly() { darkMode = gNight = false; sceneAlwaysDay = true; }
  ~DaylightOnly() { darkMode = dark; gNight = night; sceneAlwaysDay = false; }
};
void renderGallery() {
  const DaylightOnly daylight;
  if (galleryDetail) {  // vista detalle: se redibuja siempre (animada)
    drawPokedexShell(true);
    const DexEntry &d = DEX_TBL[galleryDetail];
    bool reg = pet.isRegistered(galleryDetail);
    bool caught = pet.isCaught(galleryDetail);
    bool known = shinyDexMode ? pet.hasSeenShiny(galleryDetail) : (reg || caught);
    char head[24];
    snprintf(head, sizeof(head), "N.%03u", displayedDexNumber(galleryDetail));
    const char *name = known ? dexName(galleryDetail) : "???";
    const uint8_t nameSize = cardFit(name, 250, 3);
    cardTextC(name, CX + 2, 44 + (3 - nameSize) * 4, nameSize, lerp565(dexTone(2), C565(0x10,0x08,0x18), 6, 10));
    cardTextC(name, CX, 42 + (3 - nameSize) * 4, nameSize, UI_WHITE);
    dexScreen(65, 96, 336, 216);
    if (known) {
      drawExpeditionScene(65, 96, 336, 216, d.biome, 0);   // son milieu naturel
      const int w1 = strlen(battleTypeName(d.type1)) * 6 + 18, w2 = d.type2 == TYPE_NONE ? 0 : strlen(battleTypeName(d.type2)) * 6 + 24;
      cardTypeChip(CX - (w1 + w2) / 2, 328, d.type1);
      if (w2) cardTypeChip(CX - (w1 + w2) / 2 + w1 + 6, 328, d.type2);
    } else {
      gfx->fillRoundRect(65, 96, 336, 216, 16, dexTone(6));
      for (int k = 113; k < 400; k += 48) gfx->drawFastVLine(k, 98, 212, dexTone(4));
      for (int k = 132; k < 311; k += 36) gfx->drawFastHLine(67, k, 332, dexTone(4));
    }
    gfx->fillRoundRect(75, 106, 74, 24, 10, C565(0x26,0x2c,0x44));
    cardTextC(head, 112, 111, 2, UI_WHITE);
    if (galleryPmd.loaded) {
      // animado y a color si se conoce; silueta estatica si no (estilo "?")
      drawPmdActM(galleryPmd, PMD_IDLE, CX, 290, known ? millis() : 0, true, !known, 6, galleryDetail);
    } else {
      const uint8_t *t = (shinyDexMode ? shinyThumbs : thumbs).get(galleryDetail);
      if (t) drawMiniature(t, CX, 208, 180, 5, !known);
    }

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
    const uint16_t key = C565(0x34,0x3c,0x5c);
    if (galleryInfoOpen) {
    } else if (known) {
      battleKey(84, 356, 144, 42, T(S_LAN_BACK), key);
      battleKey(238, 356, 144, 42, tr6("INFO","INFO","INFOS","INFO","INFO","INFO"), C565(0x30,0x84,0xd8));
    } else battleKey(136, 356, 194, 42, T(S_LAN_BACK), key);
#endif
    if(galleryInfoOpen && known) drawPokedexInfoPopup(galleryDetail);
    gfx->flush();
    return;
  }

  if (!galleryDirty) return;  // la rejilla es estatica
  galleryDirty = false;

  drawPokedexShell(false);
  dexScreen(GAL_X - 8, GAL_Y + 3, GAL_CELL * 4 + 16, GAL_CELL * 3 + 8);

  for (int r = 0; r < GAL_ROWS; r++) {
    for (int c = 0; c < GAL_COLS; c++) {
      int16_t dex = galleryDexAt(galleryPage * GAL_PAGE_SIZE + r * GAL_COLS + c);
      if (dex <= 0) continue;
      int x = GAL_X + c * GAL_CELL, y = GAL_Y + 7 + r * GAL_CELL;
      bool shinyKnown=shinyDexMode && pet.hasSeenShiny(dex);
      const uint8_t *t = (shinyDexMode ? shinyThumbs : thumbs).get(dex);
      bool shinyPreviewMissing=shinyDexMode && !t;
      if(shinyPreviewMissing) t=thumbs.get(dex);
      const bool reg = pet.isRegistered(dex), caught = pet.isCaught(dex);
      const bool known = shinyDexMode ? (shinyKnown && !shinyPreviewMissing) : (reg || caught);
      gfx->fillRoundRect(x + 2, y + 2, GAL_CELL - 4, GAL_CELL - 4, 12, dexTone(known ? 5 : 6));
      if (known && shinyDexMode) gfx->drawRoundRect(x + 2, y + 2, GAL_CELL - 4, GAL_CELL - 4, 12, C565(0xf4,0xc0,0x30));
      if (t) {
        drawMiniature(t, x + GAL_CELL / 2, y + GAL_CELL / 2, 62, 2, !known, dexTone(7));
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
  gfx->fillRoundRect(126, 326, 214, 40, 14, C565(0x26,0x2c,0x44));
  cardTextC(seenText, CX, 332, 2, UI_WHITE);
  gfx->fillRoundRect(142, 352, 182, 7, 3, C565(0x48,0x50,0x6c));
  if (dexTotal) gfx->fillRoundRect(142, 352, max(7, (int)(182L * dexTotal / DEX_COUNT)), 7, 3, shinyDexMode ? C565(0xff,0xd0,0x40) : C565(0x68,0xdc,0x68));

  // Navigation latérale, en touches blanches au style du reste.
  const int pages = galleryPageCount();
  for (uint8_t side = 0; side < 2; side++) {
    if (side ? galleryPage + 1 >= pages : galleryPage <= 0) continue;
    const int x = side ? 404 : 18;
    gfx->fillRoundRect(x, 170, 44, 54, 14, lerp565(dexTone(1), C565(0x10,0x08,0x18), 5, 10));
    gfx->fillRoundRect(x, 166, 44, 54, 14, uiPanel());
    cardTextC(side ? ">" : "<", x + 23, 183, 3, uiInk());
  }
  battleKey(136, 376, 194, 42, T(S_LAN_BACK), C565(0x34,0x3c,0x5c));
  char pageText[12]; snprintf(pageText, sizeof(pageText), "%d/%d", galleryPage + 1, pages);
  cardTextC(pageText, CX, 427, 2, lerp565(dexTone(3), UI_WHITE, 8, 10));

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
    if (x >= 76 && x <= (known ? 232 : 340) && y >= 348 && y <= 410) {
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
    if(known && y>=348 && y<=410 && x>232 && x<=392) {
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
  if (x >= 120 && x <= 346 && y >= 368 && y <= 440) {
    galleryOpen=false;
    galleryPmd.unload();
    if (!backToMenu(PAGE_COLLECTION)) markUiDirty();
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }

  // Flèches latérales centrées dans le rond.
  if (y >= 154 && y <= 236) {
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

  if (x < GAL_X || y < GAL_Y + 7) return;
  int c = (x - GAL_X) / GAL_CELL, r = (y - GAL_Y - 7) / GAL_CELL;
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

void homeTopText(const char *s, int cx, int y, uint8_t size, uint16_t color, uint16_t edge) {
  for (int dy = -1; dy <= 2; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) cardTextC(s, cx + dx, y + dy, size, edge);
  cardTextC(s, cx, y, size, color);
}
// Humeur du moment : un seul smiley, le plus urgent d'abord.
uint8_t homeMood() {
  if (pet.evolving()) return FACE_STAR;
  if (pet.away()) return FACE_EXPLORER;
  if (pet.ailment) return pet.ailment == AIL_SICK ? FACE_SICK : pet.ailment == AIL_POISON ? FACE_POISON : FACE_WORN;
  if (bathUntil) return FACE_BATH;
  if (pet.sleeping) return FACE_SLEEP;
  if (pet.eating()) return FACE_EAT;
  if (pet.showHeart()) return FACE_LOVE;
  if (pet.fullness < 25) return FACE_HUNGRY;
  if (pet.hygiene < 25) return FACE_DIRTY;
  if (pet.energy < 25) return FACE_TIRED;
  if (pet.joy < 25) return FACE_SAD;
  if (pet.shiny && pet.ageMinutes < 15) return FACE_STAR;
  return FACE_HAPPY;
}
// Nom, puis smiley, niveau et baie active sur une seule ligne, centree et avec
// toujours 10 px entre les bulles, quelle que soit la longueur du niveau.
void drawHomeIdentity(const char *name, uint8_t level) {
  char lv[16]; snprintf(lv, sizeof(lv), T(S_LVL_FMT), (unsigned)level);
  const uint16_t edge = C565(0x1c,0x30,0x50);
  const uint8_t mood = homeMood(), s = cardFit(name, 216, 3);
  drawBattery();
  homeTopText(name, CX, 43 - 4 * s, s, UI_WHITE, edge);
  const bool berry = pet.berryMinutesLeft() && !pet.evolving() && !pet.wantEvolveButton();
  const int pill = strlen(lv) * 12 + 24, x = CX - (pill + 36 + (berry ? 10 + berryChipWidth() : 0)) / 2 + 36;
  drawMood(mood, x - 36, 61 - (mood >= FACE_HUNGRY && (millis() / 300 & 1) ? 2 : 0));
  gfx->fillRoundRect(x, 66, pill, 24, 12, C565(0x8c,0x58,0x08));
  gfx->fillRoundRect(x, 64, pill, 24, 12, C565(0xff,0xc8,0x30));
  cardTextC(lv, x + pill / 2, 69, 2, C565(0x4c,0x2c,0x04));
  if (berry) drawBerryChip(x + pill + 10);
  if (pet.away()) {                            // heure de retour
    char back[40]; expeditionBackText(back, sizeof(back), pet.lastSeenEpoch);
    homeTopText(back, CX, 100, cardFit(back, 230, 2), UI_WHITE, edge);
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
  if (pet.isEgg() || pet.sleeping || pet.ceremony || bathUntil || refuseAway()) return;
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

// Une icone et une barre par jauge, sans texte : lisible dans toutes les langues.
void drawBar(int x, int y, uint8_t icon, uint8_t val) {
  drawGaugeIcon(icon, x, y - 4 - (val < 25 && (millis() / 300 & 1) ? 1 : 0), 1);   // urgente : l'icone sautille
  const int bx = x + 29, bw = 110, bh = 14;
  const uint16_t fill = val >= 50 ? UI_BAR_OK : val >= 25 ? UI_BAR_WARN : UI_BAR_BAD;
  gfx->fillRoundRect(bx, y, bw, bh, 7, UI_TRACK);
  const int fw = (bw - 4) * val / 100;
  if (fw > 3) {
    gfx->fillRoundRect(bx + 2, y + 2, max(10, fw), bh - 4, 5, fill);
    if (fw > 14) gfx->fillRoundRect(bx + 7, y + 4, fw - 10, 2, 1, lerp565(fill, UI_WHITE, 5, 10));
  }
}
void drawBars() {
  drawBar(83, 319, 0, pet.fullness);
  drawBar(245, 319, 1, pet.joy);
  drawBar(83, 343, 2, pet.energy);
  drawBar(245, 343, 3, pet.hygiene);
}

const char *eggMsg() {
  switch (pet.eggCracks()) {
    case 0: return T(S_EGG_TOUCH);
    case 1: return T(S_EGG_MOVES);
    default: return T(S_EGG_ALMOST);
  }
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
