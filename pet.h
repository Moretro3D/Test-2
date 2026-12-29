#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "dex.h"

// Accès normal à la Boîte : seuls les Pokémon réellement obtenus sont disponibles.
// Les 386 sprites restent présents pour les rencontres et le Pokédex.
#if defined(ARDUINO)
#define POKETAMA_UNLOCK_ALL_386 0
#else
#define POKETAMA_UNLOCK_ALL_386 0
#endif

// 1 tick = 1 minuto de juego. Baja este valor para probar mas rapido
// (p. ej. 5000UL = las estadisticas caen 12x mas rapido).
#define PET_TICK_MS 60000UL
// Minutos de juego por nivel. Con 60, CHARMANDER evoluciona a las ~16 h
// de juego con cuidado perfecto. Baja a 1 para ver evoluciones al momento.
#define MINUTES_PER_LEVEL 60
#define MAX_LEVEL 100
#define EAT_ANIM_MS 2500UL
#define HEART_MS 1500UL
#define EVOLVE_ANIM_MS 5200UL              // animacion de evolucion (mas larga = mas epica)
#define CEREMONY_MS 10000UL                // duracion de la despedida en pantalla
#define FAREWELL_AGE_MIN (3UL * 24 * 60)   // se despide a los 3 dias de juego (en forma final)
#define RUNAWAY_TICKS 60                   // se escapa tras 1 h con TODO a cero

// ceremonias de fin de ciclo
enum : uint8_t { CER_NONE = 0, CER_FAREWELL, CER_RUNAWAY, CER_RELEASE };

enum PetMood : uint8_t { MOOD_HAPPY, MOOD_SAD, MOOD_EATING, MOOD_SLEEPING };
enum PetEventType : uint8_t { PET_EVENT_BERRY = 0, PET_EVENT_HEART, PET_EVENT_SPARKLE };
enum PetPersonality : uint8_t {
  PERS_BALANCED = 0,
  PERS_PLAYFUL,
  PERS_BRAVE,
  PERS_CALM,
  PERS_LAZY,
};

enum PetInteractResult : uint8_t {
  PET_INTERACT_NONE = 0,
  PET_INTERACT_JOY = 1 << 0,
  PET_INTERACT_BOND = 1 << 1,
  PET_INTERACT_ENERGY = 1 << 2,
};

enum DailyGoalType : uint8_t {
  DAILY_GOAL_CARE = 0,
  DAILY_GOAL_PLAY,
  DAILY_GOAL_BATTLE,
  DAILY_GOAL_CATCH,
  DAILY_GOAL_MEMO,
  DAILY_GOAL_FEED,
  DAILY_GOAL_CLEAN,
};
#define DAILY_GOAL_COUNT 3

enum ExpeditionItem : uint8_t {
  EXP_ITEM_SNACK = 0,
  EXP_ITEM_ENERGY,
  EXP_ITEM_CARE,
  EXP_ITEM_TRAIN,
  EXP_ITEM_NONE = 0xFF,
};
#define EXP_ITEM_COUNT 4
#define EXP_ITEM_MAX 3
#define STORED_PROFILE_LIMIT 24

enum TrainingStat : int8_t {
  TRAIN_STAT_ATK = 0,
  TRAIN_STAT_DEF,
  TRAIN_STAT_SPE,
};

// medallas del individuo (bitmask)
enum : uint16_t {
  MED_LV10 = 1 << 0, MED_LV25 = 1 << 1, MED_LV50 = 1 << 2,
  MED_BERRY = 1 << 3, MED_STREAK7 = 1 << 4, MED_BOND = 1 << 5,
  MED_FINAL = 1 << 6, MED_FIT = 1 << 7,
};
#define MED_COUNT 8

enum BattleRewardStat : uint8_t {
  BATTLE_REWARD_NONE = 0,
  BATTLE_REWARD_ATK,
  BATTLE_REWARD_DEF,
  BATTLE_REWARD_SPE,
};

struct BattleReward {
  BattleRewardStat stat = BATTLE_REWARD_NONE;
  uint8_t amount = 0;
};

#define STARTER_SHINY_ODDS 128  // comme les Pokemon sauvages

// Etats de sante. Chaque etat a son remede (REMEDY_x = etat - 1) ; dormir
// guerit toujours, meme sans objet.
enum Ailment : uint8_t { AIL_NONE = 0, AIL_SICK, AIL_POISON, AIL_TIRED };
#define REMEDY_COUNT 3
// Baies d'expedition : un bonus a la fois, pendant un temps limite.
enum Berry : uint8_t { BERRY_ATK = 0, BERRY_DEF, BERRY_FRESH, BERRY_CALM, BERRY_LUCK, BERRY_FIND, BERRY_COUNT };
#define BERRY_MAX 9
#define REMEDY_MAX 9
#define REST_UNIT_MIN 4       // une unite de repos = 4 minutes de sommeil
#define SICK_AFTER_MIN 720    // jauge a zero, eveille, avant de tomber malade
#define FATIGUE_LIMIT 12      // victoire 1, victoire de justesse 2, defaite 3

struct StoredPetProfile {
  uint8_t version = 1;
  uint8_t fullness = 80, joy = 80, energy = 80, hygiene = 100;
  uint8_t poops = 0, weight = 0;
  uint8_t geneAtk = 100, geneDef = 100, geneSpe = 100;
  uint8_t trAtk = 0, trDef = 0, trSpe = 0;
  uint8_t flags = 0;  // bit0 berryKnown, bit1 shiny, bit2 sleeping
  uint32_t ageMinutes = 0;
  uint8_t careMistakes = 0, bond = 0;
  uint16_t medals = 0;
  uint32_t lastPetInteractMinute = 0;
  char nick[12] = "";
};

class Pet {
public:
  // Estadisticas 0..100
  uint8_t fullness = 80;  // comida
  uint8_t joy = 80;       // felicidad
  uint8_t energy = 80;    // energia
  uint8_t hygiene = 100;  // limpieza
  uint8_t poops = 0;      // cacas en pantalla (max 3)
  uint8_t weight = 0;     // 0-100: las chuches engordan, el minijuego quema
  // genes (90-110%, se tiran al eclosionar) y entrenamiento (0-100)
  uint8_t geneAtk = 100, geneDef = 100, geneSpe = 100;
  uint8_t trAtk = 0, trDef = 0, trSpe = 0;
  bool berryKnown = false;  // ya descubrio su baya favorita
  bool shiny = false;       // variante de color rara (se sortea en el huevo)
  uint32_t ageMinutes = 0;
  int16_t speciesId = -1;      // numero de Pokedex (1-386), -1 = huevo
  int16_t prevSpeciesId = -1;  // para la animacion de evolucion
  uint8_t careMistakes = 0;   // conserve uniquement pour compatibilite des sauvegardes
  bool sleeping = false;
  uint8_t ailment = AIL_NONE;     // etat de sante en cours
  uint8_t restLeft = 0;           // repos restant avant guerison (unites de 4 min)
  uint8_t fatigue = 0;            // efforts de combat accumules, 0..FATIGUE_LIMIT
  uint8_t berries[BERRY_COUNT] = { 0, 0, 0, 1, 0, 0 };
  uint8_t activeBerry = BERRY_COUNT;   // BERRY_COUNT = aucune
  uint32_t berryEnd = 0;
  uint8_t remedies[REMEDY_COUNT] = { 1, 1, 1 };  // medicament, antidote, potion
  uint32_t lastSeenEpoch = 0;   // ultima hora RTC vista (para progresion offline)
  uint8_t ceremony = CER_NONE;  // despedida/escapada/liberacion en curso
  uint8_t lastEnd = CER_NONE;   // como acabo la anterior (afecta al huevo)
  uint8_t dexReg[49] = { 0 };       // pokedex de criados (bitmap 386 bits)
  uint8_t dexShinyReg[49] = { 0 };  // criados en version shiny
  uint8_t dexShinySeen[49] = { 0 };
  void noteShinySeen(int16_t dex);
  bool hasSeenShiny(int16_t dex) const {
    return isShinyRegistered(dex) ||
      (dex >= 1 && dex <= DEX_COUNT && (dexShinySeen[(dex-1)>>3] & (1U<<((dex-1)&7))));
  }
  uint8_t region = 0;               // ou l'on se trouve : 0 Kanto, 1 Johto, 2 Hoenn
  void setRegion(uint8_t r) {
    region = r % 3;
#ifdef POKETAMA_TEST_MENU
    if (testSession) return;
#endif
    prefs.putUChar("region", region);
  }
  uint8_t boxShiny[49] = { 0 };     // la case de base de la Boite est-elle shiny ?
  uint8_t dexCaught[49] = { 0 };    // pokedex de salvajes capturados
  // racha de cuidado diario (del jugador: persiste entre crianzas)
  uint16_t streak = 0, bestStreak = 0;
  uint32_t lastCareDay = 0;
  // vinculo (del bicho: sube lento con cuidado, se resetea al nacer otro)
  uint8_t bond = 0;
  char nick[12] = "";    // apodo (vacio = nombre de especie)
  // medallas: del individuo + contador acumulado entre todas las crianzas
  uint16_t medals = 0, totalMedals = 0;
  uint16_t newMedal = 0;   // recien conseguida(s), para celebrar
  uint16_t lastMilestone = 0;  // hito de racha ya celebrado
  uint16_t gameHi = 0;     // record del minijuego (del jugador)
  uint16_t strHi = 0;      // record de golpes al saco
  uint16_t catchHi = 0;    // record de capturas del minijuego catch
  uint16_t memoHi = 0;     // record de rondas del minijuego memo
  uint16_t cleanHi = 0;    // record del minijuego clean
  uint16_t typeHi = 0;     // record del minijuego type match
  uint16_t runnerHi = 0;   // record de la course (partage avec la balle avant V14)
  uint16_t battleWins = 0, battleLosses = 0;
  uint16_t battleStreak = 0, bestBattleStreak = 0;
  // Badges d'arene de Kanto (bits 0..7). Ce champ est global au joueur et
  // utilise une cle NVS dediee afin de rester compatible avec toutes les
  // sauvegardes PokeTama anterieures.
  uint8_t kantoBadges = 0;
  // Badges de Johto, conserves dans une cle separee pour que l'ajout de la
  // seconde ligue ne modifie jamais la progression Kanto existante.
  uint8_t johtoBadges = 0;
  uint8_t hoennBadges = 0;      // Hoenn : meme principe, cle NVS separee
  uint8_t collectionFrame = 0;  // 0=Basis, weitere Rahmen ueber Dex-Meilensteine
  uint8_t boxBackground = 0;    // fond pixel-art sélectionné pour la Boîte (0..15)
  // Deux équipes favorites globales. Les numéros Dex sont conservés dans des
  // clés NVS séparées afin de ne jamais modifier les profils ni les captures.
  int16_t boxFavorites[2][8] = {{0}};
  uint32_t lastPetInteractMinute = 0;
  uint8_t dexRewardMask = 0;
  uint32_t dailyGoalDay = 0;
  uint8_t dailyGoalType[DAILY_GOAL_COUNT] = { DAILY_GOAL_CARE, DAILY_GOAL_PLAY, DAILY_GOAL_CATCH };
  uint8_t dailyGoalProgress[DAILY_GOAL_COUNT] = { 0, 0, 0 };
  uint8_t dailyGoalDone = 0;
  uint8_t itemCounts[EXP_ITEM_COUNT] = { 0 };
  uint8_t captureBalls[3] = {0,0,0};
  uint8_t expeditionBonusBall = 0;
  uint8_t lastClaimBall = 0;
  uint8_t lastClaimRemedy = REMEDY_COUNT;   // REMEDY_COUNT = aucun
  int16_t explorerDex = 0;                  // qui est parti (0 = depart d'une ancienne version)
  uint64_t explorerId = 0;
  uint8_t expeditionMinutes = 0;
  bool expeditionLucky = false;             // parti sous l'effet de la baie Enigma
  uint8_t lastClaimBerry = BERRY_COUNT, lastClaimBerries = 0;
  bool explorerShiny = false;
#ifdef POKETAMA_TEST_MENU
  bool testSession = false;
#endif
  static uint8_t boostedCatchChance(uint8_t chance, uint8_t ball);
  bool throwCaptureBall(uint8_t ball, int16_t dex, bool shiny, uint8_t chance, uint8_t roll, bool respect, bool deferSave = false);
  bool captureSavePending = false;
  void flushCaptureSave();
  uint32_t expeditionEndEpoch = 0;
  uint8_t expeditionRewardItem = EXP_ITEM_NONE;
  bool saveLoadedFromNvs = false;
  bool saveCreatedThisBoot = false;

  void begin();                 // carga estado de NVS (o crea el primer huevo)
  void update(uint32_t nowMs);  // llamar en cada loop()

  // Acciones (botones tactiles)
  void feed();              // baya roja (compatibilidad)
  void feedBerry(uint8_t color);  // 0 roja, 1 azul, 2 verde
  void feedCandy();
  bool lovesBerry(uint8_t color) const {
    return !isEgg() && (speciesId % 3) == color;  // gusto oculto por especie
  }
  void playResult(uint8_t score);  // recompensa del minijuego (entrena VEL)
  uint8_t applyCatchResult(uint8_t score);
  uint8_t applyMemoResult(uint8_t rounds);
  uint8_t applyCleanResult(uint8_t score);
  uint8_t applyTypeResult(uint8_t score);
  uint8_t applyRunnerResult(uint8_t score);
  bool applyPetEvent(uint8_t eventType);
  uint8_t interactPet(bool eveningBonus);
  PetPersonality personality() const;
  void ensureDailyGoals();
  uint8_t dailyGoalTarget(uint8_t goalType) const;
  ExpeditionItem dailyRewardItem() const;
  bool dailyGoalComplete(uint8_t index) const;
  uint8_t trainStrength(uint16_t hits);  // saco de entrenamiento (entrena FUE)
  BattleReward applyBattleWin(int16_t wildDex, bool closeWin);
  void applyBattleLoss();

  // Expediciones: el premio se sortea y guarda al salir para que un reinicio
  // no permita repetir la tirada. Los rolls son inyectables para pruebas nativas.
  static uint8_t expeditionEnergyCost(uint8_t minutes);
  bool expeditionActive(uint32_t nowEpoch) const;
  bool expeditionReady(uint32_t nowEpoch) const;
  bool expeditionInventoryFull() const;
  bool canStartExpedition(uint8_t minutes, uint32_t nowEpoch) const;
  uint8_t expeditionTrainingChance(uint8_t minutes) const;
  bool startExpedition(uint8_t minutes, uint32_t nowEpoch, uint8_t luckRoll, uint8_t itemRoll = 0);
  ExpeditionItem claimExpedition(uint32_t nowEpoch);
  void recallExpedition();                  // rentre tout de suite, sans butin
  // Le Pokemon affiche est parti en expedition : il n'est plus sur l'accueil.
  bool explorerIs(int16_t dex, uint64_t id) const { return expeditionEndEpoch && explorerDex == dex && explorerId == id; }
  bool away() const { return explorerIs(speciesId, activeCaptureId) && expeditionActive(lastSeenEpoch); }
  bool useExpeditionItem(ExpeditionItem item, int8_t trainingStat = -1);

  // Sante
  void setAilment(Ailment a);
  bool useRemedy(uint8_t remedy);
  void addRemedy(uint8_t remedy);
  static uint8_t berryMinutes(uint8_t berry) { return berry == BERRY_CALM ? 180 : berry == BERRY_FIND ? 60 : 30; }
  bool berryOn(uint8_t berry) const { return activeBerry == berry && lastSeenEpoch < berryEnd; }
  uint16_t berryMinutesLeft() const { return activeBerry < BERRY_COUNT && lastSeenEpoch < berryEnd ? (berryEnd - lastSeenEpoch + 59) / 60 : 0; }
  void addBerry(uint8_t berry, uint8_t amount = 1);
  bool eatBerry(uint8_t berry);
  bool tooSick() const { return ailment == AIL_SICK; }        // ni combat ni jeu
  uint8_t battleShape() const { return ailment == AIL_TIRED ? 85 : ailment == AIL_POISON ? 90 : 100; }
  uint16_t restMinutesLeft() const { return (uint16_t)restLeft * REST_UNIT_MIN; }
  // Apres chaque combat : fatigue, poison (jet 0..99) et butin (jet 0..99).
  void afterBattle(int16_t foeDex, bool won, bool close, uint8_t poisonRoll, uint8_t lootRoll);

  // Profil d'un Pokemon range (partenaire de combat) ; neuf s'il n'est jamais sorti.
  StoredPetProfile boxProfile(int16_t dex, uint64_t id);
  static uint16_t fightStat(uint8_t base, uint8_t gene, uint8_t lvl, uint8_t tr);

  // stats de combate: base real de gen 1 x genes + nivel + entrenamiento
  uint16_t atkStat() const;
  uint16_t defStat() const;
  uint16_t speStat() const;
  void play();
  void toggleLight();  // dormir / despertar
  void clean();
  void caress();  // tocar al bicho
  void eggTap();  // tocar el huevo: 3 toques y eclosiona
  void newEgg();   // empezar de cero con un inicial aleatorio
  void release();  // soltar (pulsacion larga + confirmar)
  void syncClock(uint32_t nowEpoch);  // aplica el tiempo transcurrido apagado
  void setClock(uint32_t nowEpoch);   // fija la hora sin aplicar progresion

  bool isEgg() const { return speciesId < 0; }
  uint8_t eggCracks() const { return eggTaps; }
  bool eating() const { return millis() < eatUntil; }
  bool showHeart() const { return millis() < heartUntil; }
  bool evolving() const { return millis() < evolveUntil; }
  float evolveT() const {     // progreso de la animacion de evolucion 0..1
    uint32_t n = millis();
    uint32_t left = evolveUntil > n ? evolveUntil - n : 0;
    return 1.0f - (float)left / (float)EVOLVE_ANIM_MS;
  }
  bool canEvolveNow() const;  // condiciones de evolucion cumplidas (lista)
  // Transformation apres confirmation tactile ; chosen = forme voulue pour Evoli.
  void evolve(int16_t chosen = 0);
  bool wantEvolveButton() const { return !away() && canEvolveNow() && level() > evoDeclinedLv; }
  void declineEvolve() { evoDeclinedLv = level(); }              // re-ofrece al subir de nivel
  // Premier demarrage : uniquement les neuf starters 1G/2G/3G.
  bool awaitingStarter() const { return starterPick; }
  // Starters Shiny (bit = generation x 3 + position), tires une seule fois par
  // partie et gardes en memoire : ni retour ni redemarrage ne relancent les des.
  uint16_t starterShinyMask();
  void chooseStarter(int16_t dex, bool shinyStarter = false) {
    switch (dex) {
      case 1: case 4: case 7:
      case 152: case 155: case 158:
      case 252: case 255: case 258:
        // Le premier Pokemon est cree directement : aucun oeuf, aucun delai
        // et aucune possibilite qu'une espece aleatoire remplace le choix.
        speciesId = dex;
        prevSpeciesId = -1;
        eggTarget = dex;
        eggTaps = 0;
        ageMinutes = 0;
        shiny = shinyStarter;
        eggShiny = false;
        geneAtk = 90 + random(21);
        geneDef = 90 + random(21);
        geneSpe = 90 + random(21);
        trAtk = trDef = trSpe = 0;
        berryKnown = false;
        bond = 0;
        bondToday = 0;
        medals = 0;
        newMedal = 0;
        nick[0] = 0;
        registerSpecies(dex);
        fillBoxSlot(dex, shiny);
        starterPick = false;
        save();
        return;
      default:
        return; // Evoli et toute autre espece sont refuses comme starter.
    }
  }
  void factoryReset();  // borra NVS y copia personal de la microSD
  void syncSdSave();    // restaura/escribe la sauvegarde personnelle sur SD
  uint8_t level() const {
    uint32_t calculated = 1UL + ageMinutes / MINUTES_PER_LEVEL;
    return calculated > MAX_LEVEL ? MAX_LEVEL : (uint8_t)calculated;
  }
  bool isRegistered(int16_t dex) const {
    return dex >= 1 && dex <= DEX_COUNT && (dexReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  // Pokemon range dans la case de base de son espece. Les suivants ont leur
  // propre identifiant sur la microSD.
  void fillBoxSlot(int16_t dex, bool isShiny) {
    const uint8_t bit = 1 << ((dex - 1) & 7);
    dexCaught[(dex - 1) >> 3] |= bit;
    if (isShiny) boxShiny[(dex - 1) >> 3] |= bit;
    else boxShiny[(dex - 1) >> 3] &= ~bit;
  }
  bool boxSlotShiny(int16_t dex) const {
    return dex >= 1 && dex <= DEX_COUNT && (boxShiny[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  bool isCaught(int16_t dex) const {
#if POKETAMA_UNLOCK_ALL_386
    return dex >= 1 && dex <= DEX_COUNT;
#else
    return dex >= 1 && dex <= DEX_COUNT && (dexCaught[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
#endif
  }
  bool isShinyRegistered(int16_t dex) const {
    return dex >= 1 && dex <= DEX_COUNT && (dexShinyReg[(dex - 1) >> 3] & (1 << ((dex - 1) & 7)));
  }
  uint16_t registeredCount() const;
  uint16_t caughtCount() const;
  uint16_t knownDexCount() const;
  uint8_t collectionRank() const;
  uint8_t unlockedCollectionFrameCount() const;
  bool setCollectionFrame(uint8_t frame);
  bool setBoxBackground(uint8_t background);
  bool toggleBoxFavorite(uint8_t list, int16_t dex);
  bool isBoxFavorite(uint8_t list, int16_t dex) const;
  uint8_t boxFavoriteCount(uint8_t list) const;
  int16_t boxFavoriteAt(uint8_t list, uint8_t slot) const;
  void registerCaught(int16_t dex, bool caughtShiny = false);
  uint16_t nextDexGoal() const;
  uint16_t applyDexRewards();
  uint8_t catchChanceForWild(int16_t wildDex, uint8_t wildLevel, uint8_t petLevel, bool closeWin) const;
  uint8_t respectCatchChanceForWild(int16_t wildDex, uint8_t wildLevel, uint8_t petLevel) const;
  bool tryCatchWild(int16_t wildDex, uint8_t wildLevel, uint8_t petLevel, bool closeWin, uint8_t luckRoll, bool wildShiny = false);
  bool tryRespectCatchWild(int16_t wildDex, uint8_t wildLevel, uint8_t petLevel, uint8_t luckRoll, bool wildShiny = false);
  bool hasKantoBadge(uint8_t index) const { return index < 8 && (kantoBadges & (1U << index)); }
  void awardKantoBadge(uint8_t index);
  bool hasJohtoBadge(uint8_t index) const { return index < 8 && (johtoBadges & (1U << index)); }
  void awardJohtoBadge(uint8_t index);
  bool hasHoennBadge(uint8_t index) const { return index < 8 && (hoennBadges & (1U << index)); }
  void awardHoennBadge(uint8_t index);
  bool lineHasUnregistered(int16_t base) const;
  uint8_t eggRarity() const;       // rareza del huevo actual (sin revelar especie)
  int16_t pickEggSpecies();        // publica para poder simular tiradas (EGGS)
  uint8_t lowestStat() const { return min(min(fullness, joy), min(energy, hygiene)); }
  PetMood mood() const;
  // progreso de la ceremonia de despedida/escapada, 0..1 (para animarla)
  float ceremonyT() const {
    if (ceremony == CER_NONE) return 0.0f;
    uint32_t n = millis();
    uint32_t left = ceremonyUntil > n ? ceremonyUntil - n : 0;
    return 1.0f - (float)left / (float)CEREMONY_MS;
  }

  // racha / vinculo / medallas / nombre
  void rename(const char *name);
  bool hasMedal(uint16_t m) const { return medals & m; }
  bool showMedal() const { return millis() < medalUntil; }
  bool showMilestone() const { return millis() < milestoneUntil; }
  bool showDexReward() const { return millis() < dexRewardUntil; }
  uint16_t lastDexRewardGoal() const { return lastDexReward; }
  int careBonus() const;  // mejora del huevo por racha + vinculo

  // guardado periodico diferido: tick() marca pendiente y el loop lo vuelca
  // cuando la pantalla esta atenuada/apagada (la escritura a flash congela
  // ~1s ambos cores: asi no se ve ni corta el tactil)
  bool savePending() const { return pendingSave; }
  void flushSave();

  // Collection active : mémorise l'état de chaque Pokémon capturé et permet
  // de reprendre son soin depuis le Pokédex.
  bool switchToCaught(int16_t dex);
  uint64_t activeCaptureId=0;
#ifdef ARDUINO
  bool switchToCapture(uint64_t id,int16_t dex,bool shiny);
  bool readCaptureProfile(uint64_t id,int16_t dex,StoredPetProfile &profile);
  int16_t captureSpecies(uint64_t id);
  bool captureIdInUse(uint64_t id);
  uint64_t chooseIncomingCaptureId(uint64_t proposed);
  bool exportCapture(int16_t dex,uint64_t &id,bool &shiny,StoredPetProfile &profile);
  bool canImportCapture(uint64_t source,int16_t dex,bool shiny,const StoredPetProfile &profile);
  bool importTestCapture(uint64_t source,int16_t dex,bool shiny,const StoredPetProfile &profile);
  bool captureWasSent(uint64_t id);
  bool legacyCaptureWasSent(int16_t dex);
  bool retireSentCapture(uint64_t id,int16_t dex,bool shiny);
  void applyCaptureProfile(const StoredPetProfile &profile);
  bool saveCaptureProfile();
#endif
  bool hasStoredProfile(int16_t dex);
  void saveActiveProfile();
  void removeStoredProfile(int16_t dex);
  void repairCaughtProfiles(); // restauration additive : ne retire jamais une capture
  void compactStoredProfiles();
  uint16_t storedProfileCount();

private:
  bool captureSaveBatch = false;
  Preferences prefs;
  uint32_t lastTick = 0;
  uint32_t eatUntil = 0;
  uint32_t heartUntil = 0;
  uint32_t evolveUntil = 0;
  int16_t eggTarget = 1;       // dex oculto que saldra del huevo
  bool eggShiny = false;       // sorpresa sorteada al crear el huevo
  uint8_t eggTaps = 0;
  uint8_t mistakeCooldown = 0;
  uint8_t ticksSinceSave = 0;
  bool pendingSave = false;     // guardado periodico pendiente de volcar
  uint8_t evoDeclinedLv = 0;    // "mantener forma": no ofrecer evolucion hasta subir de nivel
  uint32_t farDeclinedAge = 0;  // "quedaros juntos": no ofrecer despedida hasta esta edad
  uint16_t starterShinyRoll = 0;  // 0 : pas encore tire
  bool starterPick = false;     // primera partida: esperando que el jugador elija inicial
  uint8_t neglectTicks = 0;
  uint16_t zeroMinutes = 0;      // minutes d'affilee avec une jauge a zero
  uint8_t restCarry = 0;
  void rest(uint32_t minutes);
  uint8_t packHealth() const;
  void unpackHealth(uint8_t packed);
  void unpackBoxHealth(const StoredPetProfile &p);
  void packBoxHealth(StoredPetProfile &p) const;
  uint16_t goodTicks = 0;  // racha bien cuidado: forja la DEF
  uint32_t ceremonyUntil = 0;
  uint8_t bondToday = 0;       // tope diario de subida de vinculo
  uint32_t medalUntil = 0;     // celebracion de medalla en pantalla
  uint32_t milestoneUntil = 0; // celebracion de hito de racha
  uint32_t dexRewardUntil = 0;
  uint16_t lastDexReward = 0;
  uint32_t saveSequence = 0;

  uint32_t today() const { return lastSeenEpoch ? lastSeenEpoch / 86400 : 0; }
  void registerCare();   // primer cuidado del dia: racha + vinculo
  void addBond(uint8_t amt);
  void noteDailyGoal(uint8_t goalType, uint8_t amount);
  void applyDailyReward();
  void checkMedals();
  void tick();
  void hatch();
  void registerSpecies(int16_t dex);
  bool canReceiveExpeditionItem(ExpeditionItem item) const;
  bool persistActiveSpecies();
  bool persistCollection();
  bool saveSdBackup();
  void save(bool backup = true);
  void load();
  static uint8_t clamp100(int v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }
};
