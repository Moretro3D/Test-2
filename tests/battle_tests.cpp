#include <cstdlib>
#include <iostream>

#include "battle.h"
#include "battle_duo.h"
#include "dex.h"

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

static void testStrongerPlayerWins() {
  BattleStats player = { 0, 90, 70, 80, 20 };
  BattleStats enemy = { 0, 45, 35, 40, 18 };

  BattleResult result = resolveBattle(player, enemy, { 60 });

  EXPECT_TRUE(result.playerWon);
  EXPECT_TRUE(result.playerHpLeft > 0);
  EXPECT_EQ(result.enemyHpLeft, 0);
  EXPECT_TRUE(result.playerDamage > result.enemyDamage);
}

static void testStrongerEnemyWins() {
  BattleStats player = { 0, 35, 30, 30, 12 };
  BattleStats enemy = { 0, 95, 75, 80, 20 };

  BattleResult result = resolveBattle(player, enemy, { 40 });

  EXPECT_TRUE(!result.playerWon);
  EXPECT_EQ(result.playerHpLeft, 0);
  EXPECT_TRUE(result.enemyHpLeft > 0);
}

static void testFasterPokemonHitsFirst() {
  BattleStats slowPlayer = { 8, 100, 40, 20, 20 };
  BattleStats fastEnemy = { 8, 100, 40, 90, 20 };

  BattleResult result = resolveBattle(slowPlayer, fastEnemy, { 80 });

  EXPECT_TRUE(!result.playerWon);
  EXPECT_EQ(result.playerHpLeft, 0);
  EXPECT_TRUE(result.enemyHpLeft > 0);
  EXPECT_EQ(result.playerDamage, 0);
}

static void testSpeedTieUsesLuckRoll() {
  BattleStats player = { 8, 100, 40, 50, 20 };
  BattleStats enemy = { 8, 100, 40, 50, 20 };

  BattleResult playerFirst = resolveBattle(player, enemy, { 50 });
  BattleResult enemyFirst = resolveBattle(player, enemy, { 49 });

  EXPECT_TRUE(playerFirst.playerWon);
  EXPECT_TRUE(!enemyFirst.playerWon);
}

static void testMinimumDamagePreventsStall() {
  BattleStats player = { 12, 1, 250, 50, 1 };
  BattleStats enemy = { 12, 1, 250, 40, 1 };

  BattleResult result = resolveBattle(player, enemy, { 60 });

  EXPECT_TRUE(result.playerWon);
  EXPECT_EQ(result.rounds, 12);
  EXPECT_EQ(result.playerDamage, 12);
  EXPECT_EQ(result.enemyDamage, 11);
}

static void testRoundLimitEndsDefensiveCase() {
  BattleStats player = { 1000, 1, 250, 50, 1 };
  BattleStats enemy = { 1000, 1, 250, 40, 1 };

  BattleResult result = resolveBattle(player, enemy, { 60 });

  EXPECT_TRUE(result.playerWon);
  EXPECT_EQ(result.rounds, 50);
  EXPECT_EQ(result.playerDamage, 50);
  EXPECT_EQ(result.enemyDamage, 50);
  EXPECT_EQ(result.playerHpLeft, 950);
  EXPECT_EQ(result.enemyHpLeft, 950);
}

static void testDerivedHpUsesLevelAndDefense() {
  BattleStats stats = { 0, 80, 64, 40, 10 };
  BattleStats weakEnemy = { 1, 1, 1, 1, 1 };

  BattleResult result = resolveBattle(stats, weakEnemy, { 50 });

  EXPECT_EQ(result.playerHpLeft, 80);
}

static void testWildBattleStartGate() {
  EXPECT_TRUE(canStartWildBattle(false, false, 0));
  EXPECT_TRUE(!canStartWildBattle(true, false, 0));
  EXPECT_TRUE(!canStartWildBattle(false, true, 0));
  EXPECT_TRUE(!canStartWildBattle(false, false, 1));
}

static void testWildLevelStaysNearPetLevel() {
  EXPECT_EQ(wildLevelFor(1, 0), 1);
  EXPECT_EQ(wildLevelFor(10, 0), 9);
  EXPECT_EQ(wildLevelFor(10, 1), 10);
  EXPECT_EQ(wildLevelFor(10, 2), 11);
  EXPECT_EQ(wildLevelFor(10, 55), 7);
  EXPECT_EQ(wildLevelFor(10, 56), 6);
  EXPECT_EQ(wildLevelFor(10, 57), 8);
  EXPECT_EQ(wildLevelFor(10, 85), 13);
  EXPECT_EQ(wildLevelFor(10, 86), 12);
}

static void testWildSpeciesUsesAllGenerationsAndRarities() {
  bool seen[DEX_COUNT + 1] = {};
  bool gen[3] = {}, rarity[4] = {};
  for (uint32_t roll = 0; roll < 500000; roll++) {
    int16_t dex = pickWildSpecies(roll);
    EXPECT_TRUE(dex >= 1 && dex <= DEX_COUNT);
    seen[dex] = true;
    gen[dex <= 151 ? 0 : (dex <= 251 ? 1 : 2)] = true;
    rarity[DEX_TBL[dex].rarity] = true;
  }
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) EXPECT_TRUE(seen[dex]);
  EXPECT_TRUE(gen[0] && gen[1] && gen[2]);
  EXPECT_TRUE(rarity[R_EVO] && rarity[R_COMUN] && rarity[R_RARO] && rarity[R_LEGENDARIO]);
}

static void testBiomeSelectionAlwaysMatchesChosenBiome() {
  for (uint8_t biome = 0; biome < 7; biome++) {
    bool sawGeneration[3] = {false, false, false};
    for (uint32_t roll = 0; roll < 1200; roll++) {
      int16_t dex = pickWildSpeciesForBiome(biome, roll * 2654435761UL);
      EXPECT_TRUE(dex >= 1 && dex <= DEX_COUNT);
      if (biome == 6)
        EXPECT_TRUE(DEX_TBL[dex].type1 == TYPE_FLYING || DEX_TBL[dex].type2 == TYPE_FLYING);
      else
        EXPECT_EQ(DEX_TBL[dex].biome, biome);
      sawGeneration[dex <= 151 ? 0 : (dex <= 251 ? 1 : 2)] = true;
    }
    EXPECT_TRUE(sawGeneration[0] || sawGeneration[1] || sawGeneration[2]);
  }
}

static void testWildStatsUseDexBaseAndLevel() {
  BattleStats stats = wildBattleStats(4, 7);
  EXPECT_EQ(stats.level, 7);
  EXPECT_EQ(stats.atk, DEX_TBL[4].bAtk + 7);
  EXPECT_EQ(stats.def, DEX_TBL[4].bDef + 7);
  EXPECT_EQ(stats.spe, DEX_TBL[4].bSpe + 7);
  EXPECT_EQ(stats.type1, TYPE_FIRE);
  EXPECT_EQ(stats.type2, TYPE_NONE);
}

static void testBattleRuntimeStartsWithScaledHp() {
  BattleRuntime battle = beginBattleRuntime({ 0, 60, 40, 50, 10 },
                                            { 0, 58, 42, 48, 10 });

  EXPECT_EQ(battle.round, 0);
  EXPECT_EQ(battle.playerMaxHp, 30 + 10 * 5 + 40);
  EXPECT_EQ(battle.enemyMaxHp, 30 + 10 * 5 + 42);
  EXPECT_EQ(battle.playerHp, battle.playerMaxHp);
  EXPECT_EQ(battle.enemyHp, battle.enemyMaxHp);
  EXPECT_EQ(battle.restUsesLeft, 2);
  EXPECT_TRUE(!battle.counterReady);
}

static void testAttackStepsOneRoundAndAvoidsNormalOneHit() {
  BattleRuntime battle = beginBattleRuntime({ 0, 120, 55, 70, 20 },
                                            { 0, 45, 45, 40, 19 });

  BattleTurnResult turn = stepBattle(battle, BATTLE_ATTACK, 50);

  EXPECT_EQ(battle.round, 1);
  EXPECT_TRUE(turn.playerDamage > 0);
  EXPECT_TRUE(battle.enemyHp > 0);
  EXPECT_TRUE(!turn.battleEnded);
}

static void testDodgePreventsEnemyDamageDeterministically() {
  BattleRuntime battle = beginBattleRuntime({ 0, 50, 40, 60, 10 },
                                            { 0, 90, 40, 50, 10 });
  uint16_t before = battle.playerHp;

  BattleTurnResult turn = stepBattle(battle, BATTLE_DODGE, 20);

  EXPECT_TRUE(turn.playerDodged);
  EXPECT_EQ(turn.enemyDamage, 0);
  EXPECT_EQ(battle.playerHp, before);
  EXPECT_TRUE(turn.counterReady);
  EXPECT_TRUE(battle.counterReady);
}

static void testDodgePartialFailureStillMitigatesDamage() {
  BattleStats player = { 0, 50, 40, 60, 10 };
  BattleStats enemy = { 0, 90, 40, 50, 10 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime dodged = beginBattleRuntime(player, enemy);

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 95);
  BattleTurnResult dodgeTurn = stepBattle(dodged, BATTLE_DODGE, 95);

  EXPECT_TRUE(!dodgeTurn.playerDodged);
  EXPECT_TRUE(dodgeTurn.enemyDamage > 0);
  EXPECT_TRUE(dodgeTurn.enemyDamage < normalTurn.enemyDamage);
  EXPECT_TRUE(dodgeTurn.enemyDamage <= normalTurn.enemyDamage / 3 + 1);
}

static void testRestHealsOnlyToMaxHpAndConsumesUse() {
  BattleRuntime battle = beginBattleRuntime({ 0, 50, 60, 50, 10 },
                                            { 0, 1, 40, 40, 10 });
  battle.playerHp = battle.playerMaxHp - 3;

  BattleTurnResult turn = stepBattle(battle, BATTLE_REST, 50);

  EXPECT_TRUE(turn.playerRested);
  EXPECT_EQ(turn.playerHeal, 3);
  EXPECT_EQ(battle.restUsesLeft, 1);
  EXPECT_TRUE(battle.playerHp <= battle.playerMaxHp);
  EXPECT_TRUE(battle.playerHp >= battle.playerMaxHp - 1);
}

static void testRestHealsMoreAndGuardsIncomingDamage() {
  BattleStats player = { 0, 50, 60, 50, 10 };
  BattleStats enemy = { 0, 120, 40, 40, 10 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime resting = beginBattleRuntime(player, enemy);
  resting.playerHp = resting.playerMaxHp / 2;

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult restTurn = stepBattle(resting, BATTLE_REST, 50);

  EXPECT_TRUE(restTurn.playerRested);
  EXPECT_TRUE(restTurn.playerGuarded);
  EXPECT_TRUE(restTurn.playerHeal >= resting.playerMaxHp / 4);
  EXPECT_TRUE(restTurn.enemyDamage < normalTurn.enemyDamage);
}

static void testRestIsLimitedToTwoUses() {
  BattleRuntime battle = beginBattleRuntime({ 0, 50, 60, 50, 10 },
                                            { 0, 1, 40, 40, 10 });
  battle.playerHp = battle.playerMaxHp / 2;

  BattleTurnResult first = stepBattle(battle, BATTLE_REST, 50);
  battle.playerHp = battle.playerMaxHp / 2;
  BattleTurnResult second = stepBattle(battle, BATTLE_REST, 50);
  battle.playerHp = battle.playerMaxHp / 2;
  BattleTurnResult third = stepBattle(battle, BATTLE_REST, 50);

  EXPECT_TRUE(first.playerHeal > 0);
  EXPECT_TRUE(second.playerHeal > 0);
  EXPECT_TRUE(third.restFailed);
  EXPECT_EQ(third.playerHeal, 0);
  EXPECT_EQ(battle.restUsesLeft, 0);
  EXPECT_EQ(third.enemyDamage, 0);
  EXPECT_EQ(battle.round, 2);
}

static void testCounterBoostsNextAttackDamage() {
  BattleStats player = { 0, 80, 45, 70, 20 };
  BattleStats enemy = { 0, 50, 35, 40, 20 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime counter = beginBattleRuntime(player, enemy);
  counter.counterReady = true;

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult counterTurn = stepBattle(counter, BATTLE_ATTACK, 50);

  EXPECT_TRUE(counterTurn.counterUsed);
  EXPECT_TRUE(!counter.counterReady);
  EXPECT_TRUE(counterTurn.playerDamage > normalTurn.playerDamage);
  EXPECT_EQ(counterTurn.playerDamage, (uint16_t)(normalTurn.playerDamage * 3 / 2));
}

static void testQuickAndHeavyAttackDamageTradeoff() {
  BattleStats player = { 0, 90, 45, 70, 20 };
  BattleStats enemy = { 0, 50, 35, 40, 20 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime quick = beginBattleRuntime(player, enemy);
  BattleRuntime heavy = beginBattleRuntime(player, enemy);

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult quickTurn = stepBattle(quick, BATTLE_ATTACK_QUICK, 50);
  BattleTurnResult heavyTurn = stepBattle(heavy, BATTLE_ATTACK_HEAVY, 50);

  EXPECT_TRUE(quickTurn.playerDamage < normalTurn.playerDamage);
  EXPECT_TRUE(heavyTurn.playerDamage > normalTurn.playerDamage);
}

static void testHeavyAttackCanBeDodgedWhenQuickWouldHit() {
  BattleStats player = { 0, 90, 45, 70, 20 };
  BattleStats enemy = { 0, 50, 35, 40, 20 };
  BattleRuntime quick = beginBattleRuntime(player, enemy);
  BattleRuntime heavy = beginBattleRuntime(player, enemy);

  BattleTurnResult quickTurn = stepBattle(quick, BATTLE_ATTACK_QUICK, 0);
  BattleTurnResult heavyTurn = stepBattle(heavy, BATTLE_ATTACK_HEAVY, 0);

  EXPECT_TRUE(!quickTurn.enemyDodged);
  EXPECT_TRUE(heavyTurn.enemyDodged);
  EXPECT_TRUE(quickTurn.playerDamage > 0);
  EXPECT_EQ(heavyTurn.playerDamage, 0);
  EXPECT_TRUE(heavyTurn.enemyDamage > 0);
  EXPECT_TRUE(heavyTurn.heavyRisk);
}

static void testQuickAttackReducesIncomingDamageRisk() {
  BattleStats player = { 0, 90, 45, 70, 20 };
  BattleStats enemy = { 0, 100, 35, 40, 20 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime quick = beginBattleRuntime(player, enemy);

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult quickTurn = stepBattle(quick, BATTLE_ATTACK_QUICK, 50);

  EXPECT_TRUE(quickTurn.quickGuard);
  EXPECT_TRUE(quickTurn.enemyDamage < normalTurn.enemyDamage);
}

static void testTypeAdvantageLightlyChangesDamage() {
  BattleStats neutral = { 0, 80, 50, 50, 20, TYPE_NORMAL, TYPE_NONE };
  BattleStats fire = { 0, 80, 50, 50, 20, TYPE_FIRE, TYPE_NONE };
  BattleStats grass = { 0, 80, 50, 50, 20, TYPE_GRASS, TYPE_NONE };

  BattleRuntime normalVsGrass = beginBattleRuntime(neutral, grass);
  BattleRuntime fireVsGrass = beginBattleRuntime(fire, grass);
  BattleRuntime grassVsFire = beginBattleRuntime(grass, fire);

  BattleTurnResult neutralTurn = stepBattle(normalVsGrass, BATTLE_ATTACK, 50);
  BattleTurnResult fireTurn = stepBattle(fireVsGrass, BATTLE_ATTACK, 50);
  BattleTurnResult resistedTurn = stepBattle(grassVsFire, BATTLE_ATTACK, 50);

  EXPECT_TRUE(fireTurn.playerDamage > neutralTurn.playerDamage);
  EXPECT_TRUE(resistedTurn.playerDamage < neutralTurn.playerDamage);
}

static void testTypeEffectHelperHandlesDualTypes() {
  EXPECT_EQ(battleTypeEffectPct(TYPE_FIRE, TYPE_GRASS, TYPE_NONE), 150);
  EXPECT_EQ(battleTypeEffectPct(TYPE_GRASS, TYPE_FIRE, TYPE_NONE), 67);
  EXPECT_EQ(battleTypeEffectPct(TYPE_FIRE, TYPE_GRASS, TYPE_ICE), 225);
}

static void testCounterDamageStillUsesTurnCap() {
  BattleRuntime battle = beginBattleRuntime({ 0, 650, 60, 70, 30 },
                                            { 0, 10, 20, 20, 30 });
  battle.counterReady = true;

  BattleTurnResult turn = stepBattle(battle, BATTLE_ATTACK, 50);
  uint16_t cap = (uint16_t)((uint32_t)battle.enemyMaxHp * 35 / 100);
  if (cap < 1) cap = 1;

  EXPECT_TRUE(turn.counterUsed);
  EXPECT_TRUE(turn.playerDamage <= cap);
  EXPECT_TRUE(battle.enemyHp > 0);
}

static void testTurnBattleEndsAtRoundLimitByRemainingHp() {
  BattleRuntime battle = beginBattleRuntime({ 0, 1, 250, 50, 1 },
                                            { 0, 1, 250, 40, 1 });

  BattleTurnResult turn = {};
  for (int i = 0; i < 20; i++) {
    turn = stepBattle(battle, BATTLE_DODGE, 20);
  }

  EXPECT_TRUE(turn.battleEnded);
  EXPECT_TRUE(turn.playerWon);
  EXPECT_EQ(battle.round, 20);
}


static void testStressHpAndDamageInvariants() {
  for (int dexA = 1; dexA <= DEX_COUNT; dexA += 7) {
    for (int dexB = 1; dexB <= DEX_COUNT; dexB += 11) {
      for (uint8_t level = 1; level <= 100; level += 11) {
        BattleStats a = wildBattleStats(dexA, level);
        BattleStats d = wildBattleStats(dexB, level);
        BattleRuntime battle = beginBattleRuntime(a, d);
        EXPECT_TRUE(battle.playerHp <= battle.playerMaxHp);
        EXPECT_TRUE(battle.enemyHp <= battle.enemyMaxHp);

        const BattleAction actions[] = {
          BATTLE_ATTACK, BATTLE_ATTACK_QUICK, BATTLE_ATTACK_HEAVY,
          BATTLE_DODGE, BATTLE_REST
        };
        for (uint8_t turn = 0; turn < 20 && battle.playerHp && battle.enemyHp; turn++) {
          BattleAction action = actions[(dexA + dexB + level + turn) % 5];
          uint16_t prevP = battle.playerHp;
          uint16_t prevE = battle.enemyHp;
          BattleTurnResult r = stepBattle(battle, action, (uint8_t)((dexA * 3 + dexB + turn * 17) % 100));

          EXPECT_TRUE(battle.playerHp <= battle.playerMaxHp);
          EXPECT_TRUE(battle.enemyHp <= battle.enemyMaxHp);
          EXPECT_TRUE(r.playerDamage <= prevE);
          uint16_t hpAfterHeal = prevP + r.playerHeal;
          if (hpAfterHeal > battle.playerMaxHp) hpAfterHeal = battle.playerMaxHp;
          EXPECT_TRUE(r.enemyDamage <= hpAfterHeal);
          EXPECT_EQ(battle.playerHp, (uint16_t)(hpAfterHeal - r.enemyDamage));
          EXPECT_TRUE(r.playerHeal <= battle.playerMaxHp);
          if (r.battleEnded) break;
        }
      }
    }
  }
}

static void testEnemyTelegraphsPowerHitAndDodgeBeatsIt() {
  BattleStats a = wildBattleStats(25, 30), b = wildBattleStats(143, 30);
  BattleRuntime open = beginBattleRuntime(a, b, 2);
  open.enemyPlan = ENEMY_CHARGE;
  BattleTurnResult charge = stepBattle(open, BATTLE_ATTACK, 50);
  EXPECT_EQ(charge.enemyDamage, 0);
  EXPECT_EQ(open.enemyPlan, ENEMY_POWER);
  BattleRuntime dodge = open, plain = beginBattleRuntime(a, b, 2);
  BattleTurnResult power = stepBattle(open, BATTLE_ATTACK, 50);
  BattleTurnResult normal = stepBattle(plain, BATTLE_ATTACK, 50);
  EXPECT_TRUE(power.enemyDamage > normal.enemyDamage);
  EXPECT_TRUE(open.playerHp > 0);
  EXPECT_EQ(stepBattle(dodge, BATTLE_DODGE, 50).enemyDamage, 0);
}

static void testHeavyAttackPiercesGuard() {
  BattleRuntime heavy = beginBattleRuntime(wildBattleStats(6, 40), wildBattleStats(9, 40), 3);
  heavy.enemyPlan = ENEMY_GUARD;
  BattleRuntime light = heavy;
  BattleTurnResult pierced = stepBattle(heavy, BATTLE_ATTACK_HEAVY, 50);
  BattleTurnResult blocked = stepBattle(light, BATTLE_ATTACK, 50);
  EXPECT_TRUE(pierced.guardPierced && !blocked.guardPierced);
  EXPECT_TRUE(pierced.playerDamage > blocked.playerDamage * 2);
}

static void testRepeatedDodgeGetsUnreliable() {
  BattleRuntime battle = beginBattleRuntime(wildBattleStats(25, 30), wildBattleStats(143, 30), 2);
  EXPECT_TRUE(stepBattle(battle, BATTLE_DODGE, 60).playerDodged);
  battle.enemyPlan = ENEMY_ATTACK;
  EXPECT_TRUE(!stepBattle(battle, BATTLE_DODGE, 60).playerDodged);
}

static void testEnemyHealsAreLimited() {
  for (uint8_t luck = 0; luck < 100; luck++) {
    BattleRuntime battle = beginBattleRuntime(wildBattleStats(143, 60), wildBattleStats(242, 60), BATTLE_TIER_ARENA);
    int heals = 0;
    BattleTurnResult turn = {};
    for (int i = 0; i < 60 && !turn.battleEnded; i++) {
      turn = stepBattle(battle, i % 3 ? BATTLE_ATTACK : BATTLE_ATTACK_QUICK, (luck + i * 37) % 100);
      if (turn.enemyHeal) heals++;
      EXPECT_TRUE(battle.enemyHp <= battle.enemyMaxHp);
    }
    EXPECT_TRUE(turn.battleEnded);
    EXPECT_TRUE(heals <= 2);
  }
}

static void testDuelUsesSpeciesStatsAndTypes() {
  bool critical = false;
  uint8_t type = 0;
  uint16_t strong = duelDamage(150, 50, 143, 50, 7, false, critical, type);
  uint16_t weak = duelDamage(129, 50, 143, 50, 7, false, critical, type);
  EXPECT_TRUE(strong > weak * 2);
  duelDamage(7, 50, 4, 50, 7, false, critical, type);
  EXPECT_TRUE(type > 100);
  EXPECT_TRUE(duelMaxHp(143, 50) > duelMaxHp(25, 50));
  EXPECT_TRUE(duelSpeed(25, 50) > duelSpeed(143, 50));
  for (int a = 1; a <= DEX_COUNT; a += 5)
    for (int b = 1; b <= DEX_COUNT; b += 7) {
      uint16_t damage = duelDamage(a, 100, b, 1, a * 977 + b, true, critical, type);
      EXPECT_TRUE(damage > 0 && damage < duelMaxHp(b, 1));
    }
}

static void testDuoAlternatesAndEnds() {
  auto make = [](int16_t dex, uint8_t lvl) { return wildBattleStats(dex, lvl); };
  BattleRuntime run = beginBattleRuntime(make(254, 100), make(338, 100), BATTLE_TIER_ARENA);
  BattleDuo duo = {};
  duo.start(run, make(260, 100), make(337, 100));
  EXPECT_EQ(duo.me, 0); EXPECT_EQ(duo.foe, 0);
  EXPECT_EQ(run.playerMaxHp, duo.mine[0].maxHp); EXPECT_EQ(run.enemyMaxHp, duo.foes[0].maxHp);
  const uint16_t waiting = duo.mine[1].hp, second = duo.foes[1].hp;
  BattleTurnResult r = stepBattle(run, BATTLE_ATTACK, 60);
  duo.next(run, r);
  EXPECT_EQ(duo.me, 1); EXPECT_EQ(duo.foe, 1);
  EXPECT_EQ(duo.mine[1].hp, waiting); EXPECT_EQ(duo.foes[1].hp, second);   // les autres sont intacts
  // Un K.O. ne termine pas le combat : l'allie prend tous les tours.
  duo.foes[1].hp = 0; duo.load(run); run.enemyHp = 0; r = {}; r.battleEnded = r.playerWon = true;
  duo.next(run, r);
  EXPECT_TRUE(!r.battleEnded); EXPECT_EQ(duo.foe, 0);
  duo.next(run, r); EXPECT_EQ(duo.foe, 0); EXPECT_EQ(duo.me, 1);
  run.playerHp = 0; duo.next(run, r); EXPECT_TRUE(!r.battleEnded); EXPECT_EQ(duo.me, 0);
  run.enemyHp = 0; duo.next(run, r); EXPECT_TRUE(r.battleEnded); EXPECT_TRUE(r.playerWon);
  // Meme en ne faisant que se proteger tres longtemps, le combat ne se fige pas.
  BattleRuntime g = beginBattleRuntime(make(254, 100), make(338, 100), BATTLE_TIER_ARENA);
  BattleDuo h = {}; h.start(g, make(260, 100), make(337, 100));
  int steps = 0; r = {};
  for (; steps < 3000 && !r.battleEnded; steps++) { r = stepBattle(g, steps % 5 ? BATTLE_DODGE : BATTLE_ATTACK, (steps * 37) % 100); h.next(g, r); }
  EXPECT_TRUE(r.battleEnded);
  EXPECT_TRUE((!h.mine[0].hp && !h.mine[1].hp) || (!h.foes[0].hp && !h.foes[1].hp));
  // Un repos refuse ne fait pas passer le tour.
  BattleRuntime b = beginBattleRuntime(make(254, 100), make(338, 100), BATTLE_TIER_ARENA);
  BattleDuo d = {}; d.start(b, make(260, 100), make(337, 100)); b.restUsesLeft = 0;
  r = stepBattle(b, BATTLE_REST, 50); d.next(b, r);
  EXPECT_TRUE(r.restFailed); EXPECT_EQ(d.me, 0);
}

int main() {
  testDuoAlternatesAndEnds();
  testStrongerPlayerWins();
  testStrongerEnemyWins();
  testFasterPokemonHitsFirst();
  testSpeedTieUsesLuckRoll();
  testMinimumDamagePreventsStall();
  testRoundLimitEndsDefensiveCase();
  testDerivedHpUsesLevelAndDefense();
  testWildBattleStartGate();
  testWildLevelStaysNearPetLevel();
  testWildSpeciesUsesAllGenerationsAndRarities();
  testBiomeSelectionAlwaysMatchesChosenBiome();
  testWildStatsUseDexBaseAndLevel();
  testBattleRuntimeStartsWithScaledHp();
  testAttackStepsOneRoundAndAvoidsNormalOneHit();
  testDodgePreventsEnemyDamageDeterministically();
  testDodgePartialFailureStillMitigatesDamage();
  testRestHealsOnlyToMaxHpAndConsumesUse();
  testRestHealsMoreAndGuardsIncomingDamage();
  testRestIsLimitedToTwoUses();
  testCounterBoostsNextAttackDamage();
  testQuickAndHeavyAttackDamageTradeoff();
  testHeavyAttackCanBeDodgedWhenQuickWouldHit();
  testQuickAttackReducesIncomingDamageRisk();
  testTypeAdvantageLightlyChangesDamage();
  testTypeEffectHelperHandlesDualTypes();
  testCounterDamageStillUsesTurnCap();
  testTurnBattleEndsAtRoundLimitByRemainingHp();
  testStressHpAndDamageInvariants();
  testEnemyTelegraphsPowerHitAndDodgeBeatsIt();
  testHeavyAttackPiercesGuard();
  testRepeatedDodgeGetsUnreliable();
  testEnemyHealsAreLimited();
  testDuelUsesSpeciesStatsAndTypes();

  if (failures) {
    std::cerr << failures << " Testfehler\n";
    return EXIT_FAILURE;
  }

  std::cout << "Alle battle.cpp-Tests bestanden\n";
  return EXIT_SUCCESS;
}
