#include <cstdlib>
#include <iostream>
#include <string>

#include "pet.h"
#include "species_chirp.h"

uint32_t gMockMillis = 0;
SerialMock Serial;

static int failures = 0;

#define EXPECT_TRUE(expr) do { \
  if (!(expr)) { \
    std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #expr << "\n"; \
    failures++; \
  } \
} while (0)

#define EXPECT_EQ(actual, expected) do { \
  auto a = (actual); \
  auto e = (expected); \
  if (!(a == e)) { \
    std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #actual \
              << " war " << +a << ", erwartet " << +e << "\n"; \
    failures++; \
  } \
} while (0)

static Pet hatchedPet(int16_t dex) {
  Pet pet;
  // Les neuf starters passent par le vrai parcours de premier demarrage.
  // Les autres especes servent uniquement a tester leurs statistiques et
  // evolutions : elles sont installees directement dans cette fixture.
  bool officialStarter = dex == 1 || dex == 4 || dex == 7 ||
                         dex == 152 || dex == 155 || dex == 158 ||
                         dex == 252 || dex == 255 || dex == 258;
  if (officialStarter) {
    pet.chooseStarter(dex);
  } else {
    pet.speciesId = dex;
    pet.dexReg[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
    pet.dexCaught[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
  }
  return pet;
}

static void testEggHatchesChosenStarter() {
  Pet pet = hatchedPet(4);

  EXPECT_TRUE(!pet.isEgg());
  EXPECT_EQ(pet.speciesId, 4);
  EXPECT_TRUE(pet.isRegistered(4));
  EXPECT_TRUE(pet.isCaught(4));
  EXPECT_EQ(pet.caughtCount(), 1);
  EXPECT_EQ(pet.registeredCount(), 1);
}

static void testAllNineFirstBootStartersHatch() {
  static const int16_t starters[] = { 1, 4, 7, 152, 155, 158, 252, 255, 258 };
  for (int16_t dex : starters) {
    Pet pet = hatchedPet(dex);
    EXPECT_EQ(pet.speciesId, dex);
    EXPECT_TRUE(pet.isRegistered(dex));
    EXPECT_TRUE(pet.isCaught(dex));
  }
}

static void testBattleStatsUseBaseGenesLevelAndTraining() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.geneAtk = 110;
  pet.geneDef = 90;
  pet.geneSpe = 100;
  pet.trAtk = 7;
  pet.trDef = 3;
  pet.trSpe = 11;

  EXPECT_EQ(pet.level(), 16);
  EXPECT_EQ(pet.atkStat(), 52 * 110 / 100 + 16 + 7);
  EXPECT_EQ(pet.defStat(), 43 * 90 / 100 + 16 + 3);
  EXPECT_EQ(pet.speStat(), 65 + 16 + 11);
}

static void testEvolutionRequiresOnlyFixedLevel() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.fullness = 1;
  pet.hygiene = 1;
  pet.joy = 1;

  // V8.5+ : les besoins ne repoussent plus le niveau officiel.
  EXPECT_TRUE(pet.canEvolveNow());

  pet.evolve();
  EXPECT_EQ(pet.prevSpeciesId, 4);
  EXPECT_EQ(pet.speciesId, 5);
  EXPECT_TRUE(pet.isRegistered(5));
  EXPECT_TRUE(!pet.isCaught(4));
  EXPECT_TRUE(pet.isCaught(5));
  EXPECT_EQ(pet.caughtCount(), 1);
}

static void testEvolutionAlwaysReplacesTheBoxForm() {
  Pet pet = hatchedPet(255);  // Poussifeu
  pet.ageMinutes = 16 * MINUTES_PER_LEVEL;
  pet.evolve();
  EXPECT_EQ(pet.speciesId, 256);  // Galifeu
  EXPECT_TRUE(!pet.isCaught(255));
  EXPECT_TRUE(pet.isCaught(256));

  pet.ageMinutes = 36 * MINUTES_PER_LEVEL;
  pet.evolve();
  EXPECT_EQ(pet.speciesId, 257);  // Brasegali
  EXPECT_TRUE(!pet.isCaught(255));
  EXPECT_TRUE(!pet.isCaught(256));
  EXPECT_TRUE(pet.isCaught(257));
  EXPECT_EQ(pet.caughtCount(), 1);
}

static void testEeveeEvolvesIntoTheChosenForm() {
  for (int16_t form : EEVEE_FORMS) {
    Pet pet = hatchedPet(DEX_EEVEE);
    pet.ageMinutes = 28 * MINUTES_PER_LEVEL;
    pet.evolve(form);
    EXPECT_EQ(pet.speciesId, DEX_EEVEE);  // niveau 29 : trop tot
    pet.ageMinutes = 29 * MINUTES_PER_LEVEL;
    pet.evolve(form);
    EXPECT_EQ(pet.speciesId, form);
    EXPECT_TRUE(!pet.isCaught(DEX_EEVEE));
    EXPECT_TRUE(pet.isCaught(form));
    EXPECT_EQ(pet.caughtCount(), 1);
  }
  Pet pet = hatchedPet(DEX_EEVEE);
  pet.ageMinutes = 29 * MINUTES_PER_LEVEL;
  pet.evolve(150);                        // forme refusee
  EXPECT_EQ(pet.speciesId, 134);
  Pet other = hatchedPet(4);
  other.ageMinutes = 15 * MINUTES_PER_LEVEL;
  other.evolve(197);                      // le choix ne vaut que pour Evoli
  EXPECT_EQ(other.speciesId, 5);
}

static void testStoredCharizardReturnsWhenNoLongerActive() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 16 * MINUTES_PER_LEVEL;
  pet.evolve();
  pet.ageMinutes = 36 * MINUTES_PER_LEVEL;
  pet.evolve();
  EXPECT_EQ(pet.speciesId, 6);

  // Simule une ancienne sauvegarde : Dracaufeu possede bien un profil, mais
  // aucun membre de sa chaine n'est marque dans la Boite et un autre Pokemon
  // est devenu le compagnon actif.
  pet.dexCaught[(4 - 1) >> 3] &= ~(1 << ((4 - 1) & 7));
  pet.dexCaught[(5 - 1) >> 3] &= ~(1 << ((5 - 1) & 7));
  pet.dexCaught[(6 - 1) >> 3] &= ~(1 << ((6 - 1) & 7));
  pet.speciesId = 25;
  pet.saveActiveProfile();
  pet.repairCaughtProfiles();

  EXPECT_TRUE(!pet.isCaught(4));
  EXPECT_TRUE(!pet.isCaught(5));
  EXPECT_TRUE(pet.isCaught(6));
  EXPECT_TRUE(pet.isCaught(25));
}

static void testIndependentEarlierFormsSurviveRepair() {
  Pet pet = hatchedPet(7);  // Carapuce
  pet.ageMinutes = 16 * MINUTES_PER_LEVEL;
  pet.evolve();             // Carabaffe
  pet.ageMinutes = 36 * MINUTES_PER_LEVEL;
  pet.evolve();             // Tortank
  EXPECT_TRUE(pet.isCaught(9));

  // Une nouvelle capture de Carapuce est un autre individu : elle doit rester
  // dans la Boite, y compris apres la reparation executee au redemarrage.
  pet.registerCaught(7);
  pet.repairCaughtProfiles();
  EXPECT_TRUE(pet.isCaught(7));
  EXPECT_TRUE(pet.isCaught(9));

  pet.registerCaught(23);  // Abo
  pet.registerCaught(24);  // Arbok
  pet.registerCaught(35);  // Melofee
  pet.registerCaught(36);  // Melodelfe
  pet.repairCaughtProfiles();
  EXPECT_TRUE(pet.isCaught(23));
  EXPECT_TRUE(pet.isCaught(24));
  EXPECT_TRUE(pet.isCaught(35));
  EXPECT_TRUE(pet.isCaught(36));
}

static void testRepairRestoresProfilesWithoutShrinkingBox() {
  Pet pet = hatchedPet(92);
  pet.saveActiveProfile();
  pet.speciesId = 94;
  pet.saveActiveProfile();
  pet.speciesId = 25;
  pet.saveActiveProfile();

  memset(pet.dexCaught, 0, sizeof(pet.dexCaught));
  memset(pet.dexReg, 0, sizeof(pet.dexReg));
  pet.repairCaughtProfiles();

  EXPECT_TRUE(pet.isCaught(92));
  EXPECT_TRUE(pet.isCaught(94));
  EXPECT_TRUE(pet.isCaught(25));
  EXPECT_TRUE(pet.isRegistered(92));
  EXPECT_TRUE(pet.isRegistered(94));
  EXPECT_TRUE(pet.isRegistered(25));
  EXPECT_EQ(pet.caughtCount(), 3);
}
static void testAllEvolutionPairsRemainWhenCaughtSeparately() {
  Pet pet = hatchedPet(25);
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) {
    int16_t evolved = DEX_TBL[dex].evolvesTo;
    if (evolved < 1 || evolved > DEX_COUNT) continue;
    pet.dexCaught[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
    pet.dexCaught[(evolved - 1) >> 3] |= (1 << ((evolved - 1) & 7));
  }
  uint16_t before = pet.caughtCount();
  pet.repairCaughtProfiles();
  EXPECT_EQ(pet.caughtCount(), before);
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) {
    int16_t evolved = DEX_TBL[dex].evolvesTo;
    if (evolved < 1 || evolved > DEX_COUNT) continue;
    EXPECT_TRUE(pet.isCaught(dex));
    EXPECT_TRUE(pet.isCaught(evolved));
  }
}

static void testStarterCanBeShiny() {
  Pet fresh;
  fresh.begin();
  fresh.factoryReset();
  EXPECT_EQ(fresh.starterShinyMask(), 0x1ff);      // random() vaut toujours 0 ici
  EXPECT_EQ(fresh.starterShinyMask(), 0x1ff);
  Pet pet;
  pet.begin();
  pet.factoryReset();
  pet.chooseStarter(4, true);
  EXPECT_TRUE(pet.shiny);
  EXPECT_TRUE(pet.isShinyRegistered(4));
  EXPECT_TRUE(!pet.awaitingStarter());
}

static void testRepeatedBootsNeverShrinkBoxOrDex() {
  Pet pet;
  pet.begin();
  pet.chooseStarter(7);
  const int16_t captures[] = {9, 23, 24, 35, 36, 92, 93, 94, 25, 130, 149};
  for (int16_t dex : captures) pet.registerCaught(dex);
  EXPECT_TRUE(pet.switchToCaught(94));
  EXPECT_TRUE(pet.switchToCaught(25));
  uint16_t caughtBefore = pet.caughtCount();
  uint16_t knownBefore = pet.knownDexCount();

  for (uint8_t boot = 0; boot < 12; boot++) {
    pet.begin();
    EXPECT_EQ(pet.speciesId, 25);
    EXPECT_EQ(pet.caughtCount(), caughtBefore);
    EXPECT_TRUE(pet.knownDexCount() >= knownBefore);
    EXPECT_TRUE(pet.isCaught(7));
    EXPECT_TRUE(pet.isCaught(9));
    EXPECT_TRUE(pet.isCaught(92));
    EXPECT_TRUE(pet.isCaught(94));
  }
}

static void testGengarDoesNotLockActivePokemonAfterBoot() {
  Pet pet;
  pet.begin();
  pet.chooseStarter(7);
  pet.registerCaught(94);
  pet.registerCaught(25);
  EXPECT_TRUE(pet.switchToCaught(94));
  pet.begin();
  EXPECT_EQ(pet.speciesId, 94);
  EXPECT_TRUE(pet.switchToCaught(25));
  pet.begin();
  EXPECT_EQ(pet.speciesId, 25);
  EXPECT_TRUE(pet.switchToCaught(7));
  pet.begin();
  EXPECT_EQ(pet.speciesId, 7);
}

static void testManySelectionsKeepLatestPokemonAndCollection() {
  Pet pet;
  pet.begin();
  pet.chooseStarter(7);
  for (int16_t dex = 1; dex <= 80; dex++) {
    pet.registerCaught(dex);
    EXPECT_TRUE(pet.switchToCaught(dex));
  }
  EXPECT_TRUE(pet.storedProfileCount() <= STORED_PROFILE_LIMIT);
  EXPECT_EQ(pet.caughtCount(), 80);
  EXPECT_EQ(pet.speciesId, 80);

  for (uint8_t boot = 0; boot < 12; boot++) {
    pet.begin();
    EXPECT_EQ(pet.speciesId, 80);
    EXPECT_EQ(pet.caughtCount(), 80);
    EXPECT_TRUE(pet.isCaught(7));
    EXPECT_TRUE(pet.isCaught(25));
    pet.captureBalls[2]=1;
    EXPECT_TRUE(pet.throwCaptureBall(3,26,false,10,99,false,true));
    EXPECT_TRUE(pet.captureSavePending);
    EXPECT_EQ(pet.captureBalls[2],0);
    pet.flushCaptureSave();
    EXPECT_TRUE(!pet.captureSavePending);
    EXPECT_TRUE(pet.isCaught(80));
    EXPECT_TRUE(pet.storedProfileCount() <= STORED_PROFILE_LIMIT);
  }

  EXPECT_TRUE(pet.switchToCaught(25));
  pet.begin();
  EXPECT_EQ(pet.speciesId, 25);
  EXPECT_EQ(pet.caughtCount(), 80);
}
static void testEvolutionDeletesOnlyItsOwnOldProfile() {
  Pet pet = hatchedPet(7);
  pet.saveActiveProfile();
  EXPECT_TRUE(pet.hasStoredProfile(7));
  pet.ageMinutes = 16 * MINUTES_PER_LEVEL;
  pet.evolve();
  EXPECT_TRUE(!pet.hasStoredProfile(7));
  EXPECT_TRUE(pet.hasStoredProfile(8));
  EXPECT_TRUE(!pet.isCaught(7));
  EXPECT_TRUE(pet.isCaught(8));

  pet.registerCaught(7);
  pet.repairCaughtProfiles();
  EXPECT_TRUE(pet.isCaught(7));
  EXPECT_TRUE(pet.isCaught(8));
}

static void testFullDexSurvivesRepeatedBoots() {
  Pet pet;
  pet.begin();
  pet.chooseStarter(1);
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) {
    pet.dexCaught[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
    pet.dexReg[(dex - 1) >> 3] |= (1 << ((dex - 1) & 7));
  }
  pet.registerCaught(386);  // force la persistance des bitmaps
  for (uint8_t boot = 0; boot < 12; boot++) {
    pet.begin();
    EXPECT_EQ(pet.caughtCount(), DEX_COUNT);
    EXPECT_EQ(pet.knownDexCount(), DEX_COUNT);
  }
}
static void testCareMistakeNeverDelaysEvolution() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.careMistakes = 99;

  EXPECT_TRUE(pet.canEvolveNow());
}

static void testTrainingRewardsClampAndAffectNeeds() {
  Pet pet = hatchedPet(7);
  pet.trAtk = 95;
  pet.energy = 50;
  pet.fullness = 50;
  pet.weight = 30;

  uint8_t gain = pet.trainStrength(100);

  EXPECT_EQ(gain, 18);
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.energy, 38);
  EXPECT_EQ(pet.fullness, 45);
  EXPECT_EQ(pet.weight, 0);
}

static void testCatchRewardTrainsSpeedAndRecord() {
  Pet pet = hatchedPet(7);
  pet.trSpe = 98;
  pet.energy = 20;
  pet.fullness = 9;
  pet.catchHi = 12;

  uint8_t gain = pet.applyCatchResult(18);

  EXPECT_EQ(gain, 6);
  EXPECT_EQ(pet.trSpe, 100);
  EXPECT_EQ(pet.catchHi, 18);
  EXPECT_TRUE(pet.energy >= 5);
  EXPECT_TRUE(pet.fullness >= 5);

  pet.applyCatchResult(5);
  EXPECT_EQ(pet.catchHi, 18);
}

static void testMemoRewardTrainsDefenseAndRecord() {
  Pet pet = hatchedPet(1);
  pet.trDef = 99;
  pet.energy = 12;
  pet.fullness = 7;
  pet.memoHi = 4;
  pet.bond = 1;

  uint8_t gain = pet.applyMemoResult(9);

  EXPECT_EQ(gain, 4);
  EXPECT_EQ(pet.trDef, 100);
  EXPECT_EQ(pet.memoHi, 9);
  EXPECT_TRUE(pet.energy >= 5);
  EXPECT_TRUE(pet.fullness >= 5);
  EXPECT_TRUE(pet.bond >= 3);

  pet.applyMemoResult(3);
  EXPECT_EQ(pet.memoHi, 9);
}

static void testCleanRewardImprovesHygieneAndRecord() {
  Pet pet = hatchedPet(7);
  pet.hygiene = 40;
  pet.energy = 12;
  pet.poops = 2;
  pet.cleanHi = 5;

  uint8_t gain = pet.applyCleanResult(9);

  EXPECT_EQ(gain, 4);
  EXPECT_EQ(pet.hygiene, 87);
  EXPECT_EQ(pet.cleanHi, 9);
  EXPECT_EQ(pet.poops, 1);
  EXPECT_TRUE(pet.energy >= 8);
}

static void testTypeRewardTrainsAttackAndRecord() {
  Pet pet = hatchedPet(4);
  pet.trAtk = 99;
  pet.energy = 12;
  pet.fullness = 7;
  pet.typeHi = 3;

  uint8_t gain = pet.applyTypeResult(12);

  EXPECT_EQ(gain, 3);
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.typeHi, 12);
  EXPECT_TRUE(pet.energy >= 8);
  EXPECT_TRUE(pet.fullness >= 5);
}

static void testPetEventsRewardAndClamp() {
  Pet pet = hatchedPet(4);
  pet.fullness = 95;
  pet.joy = 98;

  EXPECT_TRUE(pet.applyPetEvent(PET_EVENT_BERRY));
  EXPECT_EQ(pet.fullness, 100);
  EXPECT_EQ(pet.joy, 100);

  pet.bond = 99;
  pet.joy = 95;
  EXPECT_TRUE(pet.applyPetEvent(PET_EVENT_HEART));
  EXPECT_EQ(pet.bond, 100);
  EXPECT_EQ(pet.joy, 100);

  pet.energy = 98;
  pet.hygiene = 50;
  pet.joy = 97;
  EXPECT_TRUE(pet.applyPetEvent(PET_EVENT_SPARKLE));
  EXPECT_EQ(pet.joy, 100);
  EXPECT_EQ(pet.hygiene, 53);
}

static void testPetEventsBlockedForEggAndCeremony() {
  Pet egg;
  EXPECT_TRUE(!egg.applyPetEvent(PET_EVENT_BERRY));

  Pet pet = hatchedPet(7);
  pet.ceremony = CER_FAREWELL;
  EXPECT_TRUE(!pet.applyPetEvent(PET_EVENT_HEART));
}

static void testPersonalityIsDerivedWithoutMutating() {
  Pet pet = hatchedPet(4);
  uint8_t joy = pet.joy;
  uint8_t energy = pet.energy;
  uint8_t fullness = pet.fullness;
  uint16_t wins = pet.battleWins;

  EXPECT_EQ(pet.personality(), PERS_BALANCED);
  EXPECT_EQ(pet.joy, joy);
  EXPECT_EQ(pet.energy, energy);
  EXPECT_EQ(pet.fullness, fullness);
  EXPECT_EQ(pet.battleWins, wins);

  Pet playful = hatchedPet(7);
  playful.catchHi = 18;
  EXPECT_EQ(playful.personality(), PERS_PLAYFUL);

  Pet brave = hatchedPet(25);
  brave.battleWins = 8;
  EXPECT_EQ(brave.personality(), PERS_BRAVE);

  Pet calm = hatchedPet(1);
  calm.bond = 45;
  calm.careMistakes = 1;
  EXPECT_EQ(calm.personality(), PERS_CALM);

  Pet lazy = hatchedPet(6);
  lazy.weight = 72;
  lazy.battleWins = 20;
  EXPECT_EQ(lazy.personality(), PERS_LAZY);
}

static void testDailyGoalsProgressAndReset() {
  Pet pet = hatchedPet(4);
  pet.setClock(86400);
  pet.ensureDailyGoals();

  EXPECT_EQ(pet.dailyGoalType[0], DAILY_GOAL_CARE);
  EXPECT_EQ(pet.dailyGoalType[1], DAILY_GOAL_MEMO);
  EXPECT_EQ(pet.dailyGoalType[2], DAILY_GOAL_FEED);
  EXPECT_TRUE(!pet.dailyGoalComplete(0));

  pet.caress();
  EXPECT_EQ(pet.dailyGoalProgress[0], 1);
  EXPECT_TRUE(!pet.dailyGoalComplete(0));
  pet.caress();
  EXPECT_TRUE(pet.dailyGoalComplete(0));

  pet.applyMemoResult(3);
  EXPECT_EQ(pet.dailyGoalProgress[1], 3);
  EXPECT_TRUE(pet.dailyGoalComplete(1));

  pet.feedCandy();
  EXPECT_EQ(pet.dailyGoalProgress[2], 1);
  EXPECT_TRUE(!pet.dailyGoalComplete(2));
  pet.feedCandy();
  EXPECT_EQ(pet.dailyGoalProgress[2], 2);
  EXPECT_TRUE(pet.dailyGoalComplete(2));

  pet.setClock(2 * 86400);
  pet.ensureDailyGoals();
  EXPECT_EQ(pet.dailyGoalDay, 2U);
  EXPECT_EQ(pet.dailyGoalDone, 0);
  EXPECT_EQ(pet.dailyGoalProgress[0], 0);
}

static void testDailyBattleGoalCompletesOnWinOnly() {
  Pet pet = hatchedPet(4);
  pet.setClock(7 * 86400);
  pet.ensureDailyGoals();

  EXPECT_EQ(pet.dailyGoalType[0], DAILY_GOAL_BATTLE);
  pet.applyBattleLoss();
  EXPECT_EQ(pet.dailyGoalProgress[0], 0);
  EXPECT_TRUE(!pet.dailyGoalComplete(0));

  pet.applyBattleWin(66, false);
  EXPECT_EQ(pet.dailyGoalProgress[0], 1);
  EXPECT_TRUE(pet.dailyGoalComplete(0));
}

static void testCaughtDexIsSeparateFromRaisedDex() {
  Pet pet = hatchedPet(4);

  EXPECT_EQ(pet.caughtCount(), 1);
  EXPECT_EQ(pet.knownDexCount(), 1);
  EXPECT_TRUE(!pet.isRegistered(66));

  pet.registerCaught(66);
  EXPECT_TRUE(pet.isCaught(66));
  EXPECT_TRUE(!pet.isRegistered(66));
  EXPECT_EQ(pet.caughtCount(), 2);
  EXPECT_EQ(pet.knownDexCount(), 2);

  pet.registerCaught(66);
  EXPECT_EQ(pet.caughtCount(), 2);
  EXPECT_EQ(pet.knownDexCount(), 2);
}

static void testCaughtPokemonAdvanceDailyCatchGoal() {
  Pet pet = hatchedPet(4);
  pet.setClock(5 * 86400);
  pet.ensureDailyGoals();

  EXPECT_EQ(pet.dailyGoalType[0], DAILY_GOAL_CATCH);
  EXPECT_EQ(pet.dailyGoalProgress[0], 0);

  pet.registerCaught(66);
  EXPECT_EQ(pet.dailyGoalProgress[0], 1);
  EXPECT_TRUE(!pet.dailyGoalComplete(0));

  pet.registerCaught(67);
  EXPECT_EQ(pet.dailyGoalProgress[0], 2);
  EXPECT_TRUE(pet.dailyGoalComplete(0));
}

static void testDexRewardsApplyOnceAndCap() {
  Pet pet = hatchedPet(4);
  pet.joy = 98;

  for (int16_t dex = 10; dex <= 18; dex++) pet.registerCaught(dex);

  EXPECT_EQ(pet.knownDexCount(), 10);
  EXPECT_EQ(pet.dexRewardMask & 0x01, 0x01);
  EXPECT_EQ(pet.joy, 100);
  uint8_t mask = pet.dexRewardMask;
  uint8_t joy = pet.joy;

  EXPECT_EQ(pet.applyDexRewards(), 0);
  EXPECT_EQ(pet.dexRewardMask, mask);
  EXPECT_EQ(pet.joy, joy);

  for (int16_t dex = 19; dex <= 33; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), 25);
  EXPECT_TRUE((pet.dexRewardMask & 0x02) != 0);
  EXPECT_TRUE(pet.bond > 0);
}

static void testCollectionRanksAndFrameSelection() {
  Pet pet = hatchedPet(4);
  EXPECT_EQ(pet.collectionRank(), 0);
  EXPECT_EQ(pet.unlockedCollectionFrameCount(), 1);
  EXPECT_TRUE(pet.setCollectionFrame(0));
  EXPECT_TRUE(!pet.setCollectionFrame(1));

  for (int16_t dex = 5; dex <= 13; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), 10);
  EXPECT_EQ(pet.collectionRank(), 1);
  EXPECT_EQ(pet.unlockedCollectionFrameCount(), 2);
  EXPECT_TRUE(pet.setCollectionFrame(1));
  EXPECT_EQ(pet.collectionFrame, 1);
  EXPECT_TRUE(!pet.setCollectionFrame(2));

  for (int16_t dex = 14; dex <= 28; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), 25);
  EXPECT_EQ(pet.collectionRank(), 2);
  EXPECT_TRUE(pet.setCollectionFrame(2));
  EXPECT_EQ(pet.collectionFrame, 2);

  pet.registerCaught(28);  // bereits bekannt: kein doppelter Fortschritt
  EXPECT_EQ(pet.knownDexCount(), 25);
}

static void testSpeciesChirpProfilesAreValidAndIndividual() {
  uint16_t previousSignature = 0;
  for (int16_t dex = 1; dex <= 386; dex++) {
    SpeciesChirpProfile profile{};
    EXPECT_TRUE(speciesChirpProfile(dex, &profile));
    EXPECT_EQ(profile.count, 3);
    for (uint8_t i = 0; i < profile.count; i++) {
      EXPECT_TRUE(profile.notes[i].frequency >= 140 && profile.notes[i].frequency <= 2600);
      EXPECT_TRUE(profile.notes[i].durationMs >= 30 && profile.notes[i].durationMs <= 100);
      EXPECT_TRUE(profile.notes[i].volume <= 100);
      EXPECT_TRUE(profile.notes[i].wave <= CHIRP_NOISE);
    }
    uint16_t signature = profile.notes[2].frequency;
    EXPECT_TRUE(dex == 1 || signature != previousSignature);
    previousSignature = signature;
  }
  SpeciesChirpProfile invalid{};
  EXPECT_TRUE(!speciesChirpProfile(0, &invalid));
  EXPECT_TRUE(!speciesChirpProfile(387, &invalid));
  EXPECT_TRUE(!speciesChirpProfile(25, nullptr));
}

static void testPetInteractionCooldownAndPersonalityBonus() {
  Pet pet = hatchedPet(1);
  pet.ageMinutes = 20;
  pet.joy = 50;
  pet.bond = 10;

  uint8_t first = pet.interactPet(true);
  EXPECT_TRUE((first & PET_INTERACT_JOY) != 0);
  EXPECT_TRUE((first & PET_INTERACT_BOND) != 0);
  EXPECT_EQ(pet.joy, 52);
  EXPECT_EQ(pet.bond, 11);

  uint8_t again = pet.interactPet(true);
  EXPECT_EQ(again, PET_INTERACT_NONE);
  EXPECT_EQ(pet.joy, 52);
  EXPECT_EQ(pet.bond, 11);

  pet.ageMinutes = 30;
  pet.catchHi = 18;  // playful: more joy
  uint8_t later = pet.interactPet(false);
  EXPECT_TRUE((later & PET_INTERACT_JOY) != 0);
  EXPECT_EQ(pet.joy, 56);
}

static void testCatchChanceAndRolls() {
  Pet pet = hatchedPet(4);
  pet.bond = 40;

  uint8_t common = pet.catchChanceForWild(66, 5, 5, false);
  uint8_t rare = pet.catchChanceForWild(95, 5, 5, false);
  uint8_t highLevel = pet.catchChanceForWild(66, 12, 5, false);
  uint8_t close = pet.catchChanceForWild(66, 5, 5, true);
  uint8_t legendary = pet.catchChanceForWild(144, 5, 5, true);
  uint8_t legendaryHard = pet.catchChanceForWild(144, 25, 5, false);

  EXPECT_TRUE(common > rare);
  EXPECT_TRUE(highLevel < common);
  EXPECT_TRUE(close > common);
  EXPECT_TRUE(legendary >= 10 && legendary <= 14);
  EXPECT_TRUE(legendaryHard >= 5 && legendaryHard < legendary);

  EXPECT_TRUE(pet.tryCatchWild(66, 5, 5, false, common - 1));
  EXPECT_TRUE(pet.isCaught(66));
  EXPECT_TRUE(!pet.tryCatchWild(95, 5, 5, false, 99));
  EXPECT_TRUE(!pet.isCaught(95));
  EXPECT_TRUE(pet.tryCatchWild(144, 5, 5, true, legendary - 1));
  EXPECT_TRUE(pet.isCaught(144));
}

static void testRespectCatchIsLimitedAndHasNoCareReward() {
  Pet pet = hatchedPet(4);
  pet.bond = 40;
  pet.joy = 50;

  uint8_t normal = pet.catchChanceForWild(66, 5, 5, true);
  uint8_t respect = pet.respectCatchChanceForWild(66, 5, 5);

  EXPECT_TRUE(respect < normal);
  EXPECT_TRUE(respect >= 5);
  EXPECT_TRUE(respect <= 25);
  uint8_t legendaryRespect = pet.respectCatchChanceForWild(144, 5, 5);
  EXPECT_TRUE(legendaryRespect >= 5 && legendaryRespect <= 25);

  EXPECT_TRUE(pet.tryRespectCatchWild(66, 5, 5, respect - 1));
  EXPECT_TRUE(pet.isCaught(66));
  EXPECT_EQ(pet.joy, 50);
  EXPECT_EQ(pet.bond, 40);
}

static void testCareBonusCapsStreakContribution() {
  Pet pet;
  pet.streak = 99;
  pet.bond = 100;

  EXPECT_EQ(pet.careBonus(), 14);
}

static void testBattleRewardsAndProgression() {
  Pet pet = hatchedPet(25);
  pet.trDef = 99;
  pet.joy = 50;
  pet.energy = 25;
  pet.fullness = 12;
  pet.bond = 4;

  BattleReward common = pet.applyBattleWin(66, false);  // MACHOP: high ATK -> trains DEF

  EXPECT_EQ(common.stat, BATTLE_REWARD_DEF);
  EXPECT_EQ(common.amount, 1);
  EXPECT_EQ(pet.trDef, 100);
  EXPECT_EQ(pet.joy, 58);
  EXPECT_EQ(pet.energy, 20);
  EXPECT_EQ(pet.fullness, 10);
  EXPECT_TRUE(pet.bond >= 6);
  EXPECT_EQ(pet.battleWins, 1);
  EXPECT_EQ(pet.battleStreak, 1);
  EXPECT_EQ(pet.bestBattleStreak, 1);

  pet.trAtk = 98;
  BattleReward rare = pet.applyBattleWin(95, false);  // ONIX: rare, high DEF -> trains ATK

  EXPECT_EQ(rare.stat, BATTLE_REWARD_ATK);
  EXPECT_EQ(rare.amount, 2);
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.battleWins, 2);
  EXPECT_EQ(pet.battleStreak, 2);
  EXPECT_EQ(pet.bestBattleStreak, 2);

  BattleReward close = pet.applyBattleWin(100, true);  // VOLTORB: high SPE -> trains SPE
  EXPECT_EQ(close.stat, BATTLE_REWARD_SPE);
  EXPECT_EQ(close.amount, 2);
  EXPECT_EQ(pet.battleStreak, 3);
  EXPECT_EQ(pet.bestBattleStreak, 3);

  pet.joy = 21;
  pet.energy = 22;
  pet.fullness = 11;
  pet.applyBattleLoss();

  EXPECT_EQ(pet.battleLosses, 1);
  EXPECT_EQ(pet.battleStreak, 0);
  EXPECT_EQ(pet.bestBattleStreak, 3);
  EXPECT_EQ(pet.joy, 20);
  EXPECT_EQ(pet.energy, 20);
  EXPECT_EQ(pet.fullness, 10);
}

static void testExpeditionStartAndClaim() {
  Pet pet = hatchedPet(4);
  pet.energy = 100;

  EXPECT_TRUE(pet.canStartExpedition(15, 1000));
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 2));
  EXPECT_EQ(pet.energy, 88);
  EXPECT_EQ(pet.expeditionEndEpoch, 1900u);
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_CARE);
  EXPECT_TRUE(pet.expeditionActive(1899));
  EXPECT_TRUE(!pet.expeditionReady(1899));
  EXPECT_TRUE(!pet.startExpedition(30, 1100, 0));
  EXPECT_EQ(pet.claimExpedition(1899), EXP_ITEM_NONE);

  EXPECT_EQ(pet.claimExpedition(1900), EXP_ITEM_CARE);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_CARE], 1);
  EXPECT_EQ(pet.expeditionEndEpoch, 0u);
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_NONE);
}

static void testExpeditionRequirementsAndTrainingChances() {
  Pet egg;
  EXPECT_TRUE(!egg.canStartExpedition(15, 1000));
  EXPECT_EQ(egg.itemCounts[0], 0);

  Pet pet = hatchedPet(1);
  pet.energy = 100;
  EXPECT_EQ(Pet::expeditionEnergyCost(15), 12);
  EXPECT_EQ(Pet::expeditionEnergyCost(30), 20);
  EXPECT_EQ(Pet::expeditionEnergyCost(60), 32);
  EXPECT_EQ(Pet::expeditionEnergyCost(20), 255);
  EXPECT_EQ(pet.expeditionTrainingChance(15), 8);
  EXPECT_EQ(pet.expeditionTrainingChance(30), 15);
  EXPECT_EQ(pet.expeditionTrainingChance(60), 25);

  pet.fullness = pet.joy = pet.energy = pet.hygiene = 60;
  pet.bond = 20;
  EXPECT_EQ(pet.expeditionTrainingChance(15), 13);
  EXPECT_EQ(pet.expeditionTrainingChance(30), 22);
  EXPECT_EQ(pet.expeditionTrainingChance(60), 35);

  pet.fullness = pet.joy = pet.energy = pet.hygiene = 80;
  pet.bond = 50;
  EXPECT_EQ(pet.expeditionTrainingChance(15), 18);
  EXPECT_EQ(pet.expeditionTrainingChance(30), 30);
  EXPECT_EQ(pet.expeditionTrainingChance(60), 45);

  pet.sleeping = true;
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
  pet.sleeping = false;
  pet.energy = 11;
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
  pet.energy = 100;
  pet.ceremony = CER_FAREWELL;
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
  pet.ceremony = CER_NONE;
  for (uint8_t i = 0; i < EXP_ITEM_COUNT; i++) pet.itemCounts[i] = EXP_ITEM_MAX;
  EXPECT_TRUE(pet.expeditionInventoryFull());
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
}

static void testExpeditionItemsCapAndConsumeSafely() {
  Pet pet = hatchedPet(7);
  pet.itemCounts[EXP_ITEM_SNACK] = 1;
  pet.fullness = 90;
  pet.joy = 98;
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_SNACK));
  EXPECT_EQ(pet.fullness, 100);
  EXPECT_EQ(pet.joy, 100);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_SNACK], 0);

  pet.itemCounts[EXP_ITEM_ENERGY] = 1;
  pet.energy = 80;
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_ENERGY));
  EXPECT_EQ(pet.energy, 100);

  pet.itemCounts[EXP_ITEM_CARE] = 1;
  pet.hygiene = 80;
  pet.poops = 1;
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_CARE));
  EXPECT_EQ(pet.hygiene, 100);
  EXPECT_EQ(pet.poops, 0);

  pet.itemCounts[EXP_ITEM_TRAIN] = 1;
  pet.trAtk = 99;
  EXPECT_TRUE(!pet.useExpeditionItem(EXP_ITEM_TRAIN));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 1);
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_TRAIN, TRAIN_STAT_ATK));
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 0);

  pet.itemCounts[EXP_ITEM_TRAIN] = 1;
  pet.trAtk = pet.trDef = pet.trSpe = 100;
  EXPECT_TRUE(!pet.useExpeditionItem(EXP_ITEM_TRAIN, TRAIN_STAT_DEF));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 1);
}

static void testLevelIsCappedAtOneHundred() {
  Pet pet = hatchedPet(1);
  pet.ageMinutes = 98UL * MINUTES_PER_LEVEL;
  EXPECT_EQ(pet.level(), 99);
  pet.ageMinutes = 99UL * MINUTES_PER_LEVEL;
  EXPECT_EQ(pet.level(), MAX_LEVEL);
  pet.ageMinutes = 1000UL * MINUTES_PER_LEVEL;
  EXPECT_EQ(pet.level(), MAX_LEVEL);
}

static void testJohtoBadgesAreIndependentFromKanto() {
  Pet pet = hatchedPet(152);
  EXPECT_TRUE(!pet.hasKantoBadge(0));
  EXPECT_TRUE(!pet.hasJohtoBadge(0));
  pet.awardKantoBadge(0);
  EXPECT_TRUE(pet.hasKantoBadge(0));
  EXPECT_TRUE(!pet.hasJohtoBadge(0));
  pet.awardJohtoBadge(0);
  pet.awardJohtoBadge(7);
  EXPECT_TRUE(pet.hasJohtoBadge(0));
  EXPECT_TRUE(pet.hasJohtoBadge(7));
  EXPECT_TRUE(!pet.hasKantoBadge(7));
  pet.awardJohtoBadge(8);
  EXPECT_TRUE(!pet.hasJohtoBadge(8));
}

static void testHoennBadgesAreIndependentFromJohto() {
  Pet pet = hatchedPet(152);
  EXPECT_TRUE(!pet.hasJohtoBadge(0));
  EXPECT_TRUE(!pet.hasHoennBadge(0));
  pet.awardJohtoBadge(0);
  EXPECT_TRUE(pet.hasJohtoBadge(0));
  EXPECT_TRUE(!pet.hasHoennBadge(0));
  pet.awardHoennBadge(0);
  pet.awardHoennBadge(7);
  EXPECT_TRUE(pet.hasHoennBadge(0));
  EXPECT_TRUE(pet.hasHoennBadge(7));
  EXPECT_TRUE(!pet.hasJohtoBadge(7));
  pet.awardHoennBadge(8);
  EXPECT_TRUE(!pet.hasHoennBadge(8));
}

// ---------- sante ----------
static void minutes(Pet &pet, uint32_t n) { for (uint32_t i = 0; i < n; i++) { gMockMillis += PET_TICK_MS; pet.update(gMockMillis); } }

static void testSicknessNeedsLongNeglect() {
  gMockMillis = 0;
  Pet pet = hatchedPet(4);
  pet.fullness = 0;
  minutes(pet, SICK_AFTER_MIN - 1);
  EXPECT_EQ(pet.ailment, AIL_NONE);
  pet.fullness = 100; pet.clean();  // soigne a temps : le compteur repart de zero
  minutes(pet, 1);
  pet.fullness = 0;
  minutes(pet, SICK_AFTER_MIN - 1);
  EXPECT_EQ(pet.ailment, AIL_NONE);
  minutes(pet, 1);
  EXPECT_EQ(pet.ailment, AIL_SICK);
  EXPECT_TRUE(pet.tooSick());
  EXPECT_TRUE(!pet.canStartExpedition(15, 100000));
  minutes(pet, 3000);               // toujours neglige : il ne guerit pas, mais ne part jamais
  EXPECT_EQ(pet.ailment, AIL_SICK);
  EXPECT_TRUE(!pet.isEgg() && pet.speciesId == 4 && pet.joy <= 100);
  for (int i = 0; i < 480; i++) { pet.fullness = 80; pet.hygiene = 80; minutes(pet, 1); }
  EXPECT_EQ(pet.ailment, AIL_NONE); // bien nourri et propre : 8 h suffisent, meme eveille
}

static void testSleepHealsEverything() {
  const Ailment all[] = { AIL_SICK, AIL_POISON, AIL_TIRED };
  const uint16_t needed[] = { 120, 60, 32 };
  for (int i = 0; i < 3; i++) {
    gMockMillis = 0;
    Pet pet = hatchedPet(4);
    pet.setAilment(all[i]); pet.sleeping = true;
    EXPECT_EQ(pet.restMinutesLeft(), needed[i]);
    minutes(pet, needed[i] - 1);
    EXPECT_EQ(pet.ailment, all[i]);
    minutes(pet, 1);
    EXPECT_EQ(pet.ailment, AIL_NONE);
  }
}

static void testRemediesOnlyHealTheirAilment() {
  Pet pet = hatchedPet(4);
  EXPECT_EQ(pet.remedies[0], 1);    // un remede de chaque au depart
  EXPECT_TRUE(!pet.useRemedy(0));   // en forme : rien n'est gaspille
  pet.setAilment(AIL_POISON);
  EXPECT_TRUE(!pet.useRemedy(0)); EXPECT_TRUE(!pet.useRemedy(2)); EXPECT_TRUE(!pet.useRemedy(9));
  EXPECT_TRUE(pet.useRemedy(1));
  EXPECT_EQ(pet.ailment, AIL_NONE); EXPECT_EQ(pet.remedies[1], 0);
  pet.setAilment(AIL_POISON);
  EXPECT_TRUE(!pet.useRemedy(1));   // stock vide : reste le sommeil
  for (int i = 0; i < 20; i++) pet.addRemedy(1);
  EXPECT_EQ(pet.remedies[1], REMEDY_MAX);
}

static void testBattlesTireAndPoison() {
  Pet pet = hatchedPet(4);
  for (int i = 0; i < FATIGUE_LIMIT - 1; i++) pet.afterBattle(19, true, false, 99, 99);
  EXPECT_EQ(pet.ailment, AIL_NONE);
  EXPECT_EQ(pet.battleShape(), 100);
  pet.afterBattle(19, true, false, 0, 99);     // Rattata n'empoisonne jamais
  EXPECT_EQ(pet.ailment, AIL_TIRED);
  EXPECT_EQ(pet.battleShape(), 85);
  Pet loser = hatchedPet(4);
  for (int i = 0; i < 3; i++) loser.afterBattle(19, false, false, 99, 0);
  EXPECT_EQ(loser.ailment, AIL_NONE); EXPECT_EQ(loser.remedies[2], 1);  // pas de butin apres une defaite
  loser.afterBattle(19, false, false, 99, 0);
  EXPECT_EQ(loser.ailment, AIL_TIRED);
  Pet bitten = hatchedPet(4);
  bitten.afterBattle(23, true, false, 11, 0);  // Abo
  EXPECT_EQ(bitten.ailment, AIL_POISON); EXPECT_EQ(bitten.remedies[1], 2);
  Pet immune = hatchedPet(1);                  // Bulbizarre est de type Poison
  immune.afterBattle(23, false, false, 0, 99);
  EXPECT_EQ(immune.ailment, AIL_NONE);
}

static void testOfflineTimeOnlyHeals() {
  Pet pet = hatchedPet(4);
  pet.setClock(1000000);
  pet.setAilment(AIL_SICK);
  pet.syncClock(1000000 + 3600);
  EXPECT_EQ(pet.ailment, AIL_SICK); EXPECT_EQ(pet.restMinutesLeft(), 60);
  pet.syncClock(1000000 + 7200);
  EXPECT_EQ(pet.ailment, AIL_NONE);
  pet.syncClock(1000000 + 14 * 86400);         // deux semaines d'absence
  EXPECT_EQ(pet.ailment, AIL_NONE);
  EXPECT_TRUE(pet.fullness >= 15 && pet.hygiene >= 15);
}

static void testBoxRestoresEnergy() {
  Pet pet = hatchedPet(25);
  pet.registerCaught(4);
  pet.lastSeenEpoch = 86400UL * 20000;
  pet.energy = 10; pet.fullness = 40;
  EXPECT_TRUE(pet.switchToCaught(4));
  pet.lastSeenEpoch += 5 * 60;
  EXPECT_TRUE(pet.switchToCaught(25));
  EXPECT_EQ(pet.energy, 13);
  EXPECT_EQ(pet.interactPet(false), PET_INTERACT_NONE);   // changer ne donne pas de caresse en plus
  EXPECT_TRUE(pet.switchToCaught(4));
  pet.lastSeenEpoch += 60 * 60;
  EXPECT_TRUE(pet.switchToCaught(25));
  EXPECT_EQ(pet.energy, 58);
  EXPECT_EQ(pet.fullness, 40);                             // les autres jauges ne bougent pas
  EXPECT_TRUE(pet.switchToCaught(4));
  pet.lastSeenEpoch += 30UL * 86400;
  EXPECT_TRUE(pet.switchToCaught(25));
  EXPECT_EQ(pet.energy, 100);
}

static void testBoxedPokemonRests() {
  Pet pet = hatchedPet(4);
  pet.dexCaught[(25 - 1) >> 3] |= 1 << ((25 - 1) & 7);
  pet.setClock(2000000);
  pet.setAilment(AIL_POISON);
  EXPECT_TRUE(pet.switchToCaught(25));
  EXPECT_EQ(pet.ailment, AIL_NONE);            // l'etat reste a son Pokemon
  EXPECT_TRUE(pet.switchToCaught(4));
  EXPECT_EQ(pet.ailment, AIL_POISON);          // pas de guerison par aller-retour
  EXPECT_EQ(pet.restMinutesLeft(), 60);
  EXPECT_TRUE(pet.switchToCaught(25));
  pet.lastSeenEpoch += 59 * 60;
  EXPECT_TRUE(pet.switchToCaught(4));
  EXPECT_EQ(pet.ailment, AIL_POISON);
  EXPECT_TRUE(pet.switchToCaught(25));
  pet.lastSeenEpoch += 60 * 60;
  EXPECT_TRUE(pet.switchToCaught(4));
  EXPECT_EQ(pet.ailment, AIL_NONE);
  // La fatigue suit aussi son Pokemon.
  for (int i = 0; i < 6; i++) pet.afterBattle(19, true, false, 99, 99);
  EXPECT_TRUE(pet.switchToCaught(25)); EXPECT_EQ(pet.fatigue, 0);
  EXPECT_TRUE(pet.switchToCaught(4)); EXPECT_EQ(pet.fatigue, 6);
}

static void testExplorerLeavesHomeUntilBack() {
  gMockMillis = 0;
  Pet pet = hatchedPet(4);
  pet.dexCaught[(25 - 1) >> 3] |= 1 << ((25 - 1) & 7);
  pet.setClock(3000000);
  EXPECT_TRUE(!pet.away());
  EXPECT_TRUE(pet.startExpedition(30, pet.lastSeenEpoch, 99, 0));
  EXPECT_TRUE(pet.away());
  // Parti : aucun soin possible, l'etat ne change pas.
  pet.fullness = 40; pet.hygiene = 40;
  pet.feed(); pet.feedCandy(); pet.clean(); pet.toggleLight();
  EXPECT_EQ(pet.fullness, 40); EXPECT_EQ(pet.hygiene, 40); EXPECT_TRUE(!pet.sleeping);
  EXPECT_EQ(pet.interactPet(false), PET_INTERACT_NONE);
  // Un autre Pokemon prend sa place, puis on revient sur l'explorateur.
  EXPECT_TRUE(pet.switchToCaught(25)); EXPECT_TRUE(!pet.away());
  pet.fullness = 40; pet.feed(); EXPECT_TRUE(pet.fullness > 40);
  EXPECT_TRUE(!pet.startExpedition(15, pet.lastSeenEpoch, 99, 0));
  EXPECT_TRUE(pet.switchToCaught(4)); EXPECT_TRUE(pet.away());
  // L'heure passe : il est rentre, le butin attend.
  pet.lastSeenEpoch += 30 * 60;
  EXPECT_TRUE(!pet.away()); EXPECT_TRUE(pet.expeditionReady(pet.lastSeenEpoch));
  EXPECT_TRUE(pet.claimExpedition(pet.lastSeenEpoch) != EXP_ITEM_NONE);
  EXPECT_EQ(pet.explorerDex, 0);
}

static void testRecallBringsBackWithoutLoot() {
  gMockMillis = 0;
  Pet pet = hatchedPet(4);
  pet.setClock(3000000);
  EXPECT_TRUE(pet.startExpedition(60, pet.lastSeenEpoch, 99, 0));
  pet.recallExpedition();
  EXPECT_TRUE(!pet.away()); EXPECT_EQ(pet.expeditionEndEpoch, 0u);
  EXPECT_EQ(pet.claimExpedition(pet.lastSeenEpoch + 9999), EXP_ITEM_NONE);
  for (int i = 0; i < EXP_ITEM_COUNT; i++) EXPECT_EQ(pet.itemCounts[i], 0);
  EXPECT_TRUE(pet.canStartExpedition(15, pet.lastSeenEpoch));
  // Expedition lancee avant la mise a jour : personne ne disparait.
  EXPECT_TRUE(pet.startExpedition(15, pet.lastSeenEpoch, 99, 0));
  pet.explorerDex = 0;
  EXPECT_TRUE(!pet.away());
}

static void testBerriesGiveOneTimedBonus() {
  gMockMillis = 0;
  Pet pet = hatchedPet(4);
  EXPECT_EQ(pet.berries[BERRY_CALM], 1);           // une baie offerte
  EXPECT_TRUE(!pet.eatBerry(BERRY_CALM));          // sans horloge, on ne la gaspille pas
  EXPECT_EQ(pet.berries[BERRY_CALM], 1);
  pet.setClock(4000000);
  EXPECT_TRUE(!pet.eatBerry(BERRY_ATK));           // aucune en stock
  pet.addBerry(BERRY_ATK, 2);
  EXPECT_TRUE(pet.eatBerry(BERRY_ATK));
  EXPECT_TRUE(pet.berryOn(BERRY_ATK)); EXPECT_EQ(pet.berryMinutesLeft(), 30);
  EXPECT_TRUE(pet.eatBerry(BERRY_CALM));           // remplace la precedente
  EXPECT_TRUE(!pet.berryOn(BERRY_ATK)); EXPECT_TRUE(pet.berryOn(BERRY_CALM));
  EXPECT_EQ(pet.berryMinutesLeft(), 180);
  pet.fullness = 100; pet.hygiene = 100; pet.poops = 0;
  Pet plain = hatchedPet(4);
  plain.fullness = 100; plain.hygiene = 100;
  for (int i = 0; i < 180; i++) { gMockMillis += PET_TICK_MS; pet.update(gMockMillis); plain.update(gMockMillis); }
  EXPECT_EQ(100 - plain.fullness, 36);
  EXPECT_EQ(100 - pet.fullness, 18);               // deux fois moins vite
  pet.lastSeenEpoch += 180 * 60;
  EXPECT_TRUE(!pet.berryOn(BERRY_CALM)); EXPECT_EQ(pet.berryMinutesLeft(), 0);
  for (int i = 0; i < 20; i++) pet.addBerry(BERRY_LUCK);
  EXPECT_EQ(pet.berries[BERRY_LUCK], BERRY_MAX);
  // Sailak : les combats ne fatiguent plus.
  pet.addBerry(BERRY_FRESH); EXPECT_TRUE(pet.eatBerry(BERRY_FRESH));
  for (int i = 0; i < 20; i++) pet.afterBattle(19, false, false, 99, 99);
  EXPECT_EQ(pet.fatigue, 0); EXPECT_EQ(pet.ailment, AIL_NONE);
  // Enigma : le bonus se joue au depart, et rapporte toujours remede et baies.
  pet.addBerry(BERRY_FIND); EXPECT_TRUE(pet.eatBerry(BERRY_FIND));
  pet.energy = 100;
  EXPECT_TRUE(pet.startExpedition(15, pet.lastSeenEpoch, 99, 0)); EXPECT_TRUE(pet.expeditionLucky);
  EXPECT_TRUE(!pet.eatBerry(BERRY_LUCK));          // parti : il ne mange pas
  EXPECT_TRUE(pet.claimExpedition(pet.lastSeenEpoch + 900) != EXP_ITEM_NONE);
  EXPECT_EQ(pet.lastClaimBerries, 2); EXPECT_TRUE(pet.lastClaimRemedy < REMEDY_COUNT);
  EXPECT_TRUE(!pet.expeditionLucky);
}

int main() {
  {
    Pet pet = hatchedPet(7);
    EXPECT_TRUE(!pet.hasSeenShiny(25));
    pet.noteShinySeen(25);
    EXPECT_TRUE(pet.hasSeenShiny(25));
    EXPECT_TRUE(!pet.isCaught(25));
    EXPECT_TRUE(!pet.isShinyRegistered(25));
  }
  {
    Pet pet = hatchedPet(7);
    EXPECT_EQ(Pet::boostedCatchChance(25,1),50);
    EXPECT_EQ(Pet::boostedCatchChance(25,2),75);
    EXPECT_EQ(Pet::boostedCatchChance(60,2),95);
    EXPECT_EQ(Pet::boostedCatchChance(10,3),100);
    EXPECT_EQ(Pet::boostedCatchChance(0,3),0);
    EXPECT_TRUE(!pet.throwCaptureBall(3,25,false,10,0,false));
    pet.captureBalls[0]=1;
    EXPECT_TRUE(!pet.throwCaptureBall(1,25,false,20,99,false));
    EXPECT_EQ(pet.captureBalls[0],0);
    pet.captureBalls[2]=1;
    EXPECT_TRUE(pet.throwCaptureBall(3,25,false,10,99,false));
    EXPECT_EQ(pet.captureBalls[2],0);
    EXPECT_TRUE(pet.isCaught(25));
  }
  testEggHatchesChosenStarter();
  testAllNineFirstBootStartersHatch();
  testBattleStatsUseBaseGenesLevelAndTraining();
  testEvolutionRequiresOnlyFixedLevel();
  testEvolutionAlwaysReplacesTheBoxForm();
  testEeveeEvolvesIntoTheChosenForm();
  testStoredCharizardReturnsWhenNoLongerActive();
  testIndependentEarlierFormsSurviveRepair();
  testRepairRestoresProfilesWithoutShrinkingBox();
  testAllEvolutionPairsRemainWhenCaughtSeparately();
  testRepeatedBootsNeverShrinkBoxOrDex();
  testGengarDoesNotLockActivePokemonAfterBoot();
  testManySelectionsKeepLatestPokemonAndCollection();
  testEvolutionDeletesOnlyItsOwnOldProfile();
  testFullDexSurvivesRepeatedBoots();
  testCareMistakeNeverDelaysEvolution();
  testTrainingRewardsClampAndAffectNeeds();
  testCatchRewardTrainsSpeedAndRecord();
  testMemoRewardTrainsDefenseAndRecord();
  testCleanRewardImprovesHygieneAndRecord();
  testTypeRewardTrainsAttackAndRecord();
  testPetEventsRewardAndClamp();
  testPetEventsBlockedForEggAndCeremony();
  testPersonalityIsDerivedWithoutMutating();
  testDailyGoalsProgressAndReset();
  testDailyBattleGoalCompletesOnWinOnly();
  testCaughtDexIsSeparateFromRaisedDex();
  testCaughtPokemonAdvanceDailyCatchGoal();
  testDexRewardsApplyOnceAndCap();
  testCollectionRanksAndFrameSelection();
  testSpeciesChirpProfilesAreValidAndIndividual();
  testPetInteractionCooldownAndPersonalityBonus();
  testCatchChanceAndRolls();
  testRespectCatchIsLimitedAndHasNoCareReward();
  testCareBonusCapsStreakContribution();
  testBattleRewardsAndProgression();
  testExpeditionStartAndClaim();
  testExpeditionRequirementsAndTrainingChances();
  testExpeditionItemsCapAndConsumeSafely();
  testLevelIsCappedAtOneHundred();
  testJohtoBadgesAreIndependentFromKanto();
  testHoennBadgesAreIndependentFromJohto();
  testSicknessNeedsLongNeglect();
  testSleepHealsEverything();
  testRemediesOnlyHealTheirAilment();
  testBattlesTireAndPoison();
  testOfflineTimeOnlyHeals();
  testBoxedPokemonRests();
  testBoxRestoresEnergy();
  testExplorerLeavesHomeUntilBack();
  testRecallBringsBackWithoutLoot();
  testBerriesGiveOneTimedBonus();
  testStarterCanBeShiny();

  if (failures) {
    std::cerr << failures << " Testfehler\n";
    return EXIT_FAILURE;
  }

  std::cout << "Alle pet.cpp-Tests bestanden\n";
  return EXIT_SUCCESS;
}
