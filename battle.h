#pragma once

#include <stdint.h>

struct BattleStats {
  uint16_t hp;
  uint16_t atk;
  uint16_t def;
  uint16_t spe;
  uint8_t level;
  uint8_t type1 = 0;
  uint8_t type2 = 0;
  uint8_t baseHp = 0;   // PV de base de l'espece, 0 = ignores
};

struct BattleOptions {
  // 0..99. Keeps ties and damage variation deterministic in tests.
  uint8_t luckRoll;
};

struct BattleResult {
  bool playerWon;
  uint8_t rounds;
  uint16_t playerDamage;
  uint16_t enemyDamage;
  uint16_t playerHpLeft;
  uint16_t enemyHpLeft;
};

enum BattleAction : uint8_t {
  BATTLE_ATTACK = 0,
  BATTLE_ATTACK_QUICK,
  BATTLE_ATTACK_HEAVY,
  BATTLE_DODGE,
  BATTLE_REST,
};

// Ce que l'adversaire fera au prochain tour. Le joueur le voit venir et peut y
// repondre : esquiver un coup puissant, percer une garde avec l'attaque forte.
enum EnemyPlan : uint8_t { ENEMY_ATTACK = 0, ENEMY_CHARGE, ENEMY_POWER, ENEMY_GUARD, ENEMY_HEAL };
// Difficulte : 0 = ancien moteur neutre, 1 debutant, 2 confirme, 3 expert, 4 arene.
constexpr uint8_t BATTLE_TIER_ARENA = 4;

struct BattleRuntime {
  BattleStats player;
  BattleStats enemy;
  uint16_t playerHp;
  uint16_t enemyHp;
  uint16_t playerMaxHp;
  uint16_t enemyMaxHp;
  uint8_t round;
  uint16_t playerDamageTotal;
  uint16_t enemyDamageTotal;
  uint8_t restUsesLeft;
  bool counterReady;
  uint8_t tier;
  EnemyPlan enemyPlan;
  uint8_t enemyHealsLeft;
  uint8_t dodgeStreak;
};

struct BattleTurnResult {
  uint16_t playerDamage;
  uint16_t enemyDamage;
  uint16_t playerHeal;
  bool playerDodged;
  bool enemyDodged;
  bool playerRested;
  bool playerGuarded;
  bool quickGuard;
  bool heavyRisk;
  bool counterReady;
  bool counterUsed;
  bool restFailed;
  bool battleEnded;
  bool playerWon;
  uint8_t playerTypePct;
  uint8_t enemyTypePct;
  EnemyPlan enemyDid;
  uint16_t enemyHeal;
  bool guardPierced;
};

bool canStartWildBattle(bool isEgg, bool sleeping, uint8_t ceremony);
uint8_t wildLevelFor(uint8_t petLevel, uint8_t luckRoll);
int16_t pickWildSpecies(uint32_t roll);
int16_t pickWildSpeciesForBiome(uint8_t biome, uint32_t roll);
uint8_t regionOfDex(int16_t dex);
bool livesInBiome(int16_t dex, uint8_t biome);
int16_t pickWildSpeciesInRegion(uint8_t region, uint8_t biome, uint32_t roll);
BattleStats wildBattleStats(int16_t dex, uint8_t level);
uint8_t battleTypeEffectPct(uint8_t attackType, uint8_t defendType1, uint8_t defendType2);
uint8_t battleTierFor(uint8_t level, bool arena);
// Renforce un adversaire selon l'entrainement moyen (0..100) du Pokemon du joueur.
void trainOpponent(BattleStats &enemy, uint8_t playerTraining, uint8_t minimum);
BattleRuntime beginBattleRuntime(const BattleStats &player, const BattleStats &enemy, uint8_t tier = 0);
BattleTurnResult stepBattle(BattleRuntime &battle, BattleAction action, uint8_t luckRoll);

// Combat local : memes regles, calculees a l'identique sur les deux appareils.
uint16_t duelMaxHp(int16_t dex, uint8_t level);
uint16_t duelSpeed(int16_t dex, uint8_t level);
uint16_t duelDamage(int16_t attackerDex, uint8_t attackerLevel, int16_t defenderDex, uint8_t defenderLevel,
                    uint32_t seed, bool counter, bool &critical, uint8_t &typePct);

BattleResult resolveBattle(const BattleStats &player,
                           const BattleStats &enemy,
                           const BattleOptions &options);
