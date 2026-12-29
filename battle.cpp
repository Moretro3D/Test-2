#include "battle.h"
#include "dex.h"

namespace {
constexpr uint8_t MAX_BATTLE_ROUNDS = 50;
constexpr uint8_t MAX_TURN_ROUNDS = 20;
constexpr uint8_t MAX_TIER_ROUNDS = 40;

uint16_t hpFor(const BattleStats &stats) {
  if (stats.hp > 0) return stats.hp;
  return (uint16_t)(18 + stats.level * 3 + stats.def / 2);
}

uint8_t clampedLuck(uint8_t luck) {
  return luck > 99 ? 99 : luck;
}

int8_t typeRelation(uint8_t attackType, uint8_t defendType) {
  if (attackType == TYPE_NONE || defendType == TYPE_NONE) return 0;
  switch (attackType) {
    case TYPE_NORMAL:
      if (defendType == TYPE_ROCK || defendType == TYPE_STEEL) return -1;
      if (defendType == TYPE_GHOST) return -2;
      return 0;
    case TYPE_FIRE:
      if (defendType == TYPE_BUG || defendType == TYPE_STEEL || defendType == TYPE_GRASS || defendType == TYPE_ICE) return 1;
      if (defendType == TYPE_ROCK || defendType == TYPE_FIRE || defendType == TYPE_WATER || defendType == TYPE_DRAGON) return -1;
      return 0;
    case TYPE_WATER:
      if (defendType == TYPE_GROUND || defendType == TYPE_ROCK || defendType == TYPE_FIRE) return 1;
      if (defendType == TYPE_WATER || defendType == TYPE_GRASS || defendType == TYPE_DRAGON) return -1;
      return 0;
    case TYPE_ELECTRIC:
      if (defendType == TYPE_FLYING || defendType == TYPE_WATER) return 1;
      if (defendType == TYPE_GRASS || defendType == TYPE_ELECTRIC || defendType == TYPE_DRAGON) return -1;
      if (defendType == TYPE_GROUND) return -2;
      return 0;
    case TYPE_GRASS:
      if (defendType == TYPE_GROUND || defendType == TYPE_ROCK || defendType == TYPE_WATER) return 1;
      if (defendType == TYPE_FLYING || defendType == TYPE_POISON || defendType == TYPE_BUG ||
          defendType == TYPE_STEEL || defendType == TYPE_FIRE || defendType == TYPE_GRASS ||
          defendType == TYPE_DRAGON) return -1;
      return 0;
    case TYPE_ICE:
      if (defendType == TYPE_FLYING || defendType == TYPE_GROUND || defendType == TYPE_GRASS || defendType == TYPE_DRAGON) return 1;
      if (defendType == TYPE_STEEL || defendType == TYPE_FIRE || defendType == TYPE_WATER || defendType == TYPE_ICE) return -1;
      return 0;
    case TYPE_FIGHTING:
      if (defendType == TYPE_NORMAL || defendType == TYPE_ROCK || defendType == TYPE_STEEL ||
          defendType == TYPE_ICE || defendType == TYPE_DARK) return 1;
      if (defendType == TYPE_FLYING || defendType == TYPE_POISON || defendType == TYPE_BUG ||
          defendType == TYPE_PSYCHIC || defendType == TYPE_FAIRY) return -1;
      if (defendType == TYPE_GHOST) return -2;
      return 0;
    case TYPE_POISON:
      if (defendType == TYPE_GRASS || defendType == TYPE_FAIRY) return 1;
      if (defendType == TYPE_POISON || defendType == TYPE_GROUND || defendType == TYPE_ROCK || defendType == TYPE_GHOST) return -1;
      if (defendType == TYPE_STEEL) return -2;
      return 0;
    case TYPE_GROUND:
      if (defendType == TYPE_POISON || defendType == TYPE_ROCK || defendType == TYPE_STEEL ||
          defendType == TYPE_FIRE || defendType == TYPE_ELECTRIC) return 1;
      if (defendType == TYPE_BUG || defendType == TYPE_GRASS) return -1;
      if (defendType == TYPE_FLYING) return -2;
      return 0;
    case TYPE_FLYING:
      if (defendType == TYPE_FIGHTING || defendType == TYPE_BUG || defendType == TYPE_GRASS) return 1;
      if (defendType == TYPE_ROCK || defendType == TYPE_STEEL || defendType == TYPE_ELECTRIC) return -1;
      return 0;
    case TYPE_PSYCHIC:
      if (defendType == TYPE_FIGHTING || defendType == TYPE_POISON) return 1;
      if (defendType == TYPE_STEEL || defendType == TYPE_PSYCHIC) return -1;
      if (defendType == TYPE_DARK) return -2;
      return 0;
    case TYPE_BUG:
      if (defendType == TYPE_GRASS || defendType == TYPE_PSYCHIC || defendType == TYPE_DARK) return 1;
      if (defendType == TYPE_FIGHTING || defendType == TYPE_FLYING || defendType == TYPE_POISON ||
          defendType == TYPE_GHOST || defendType == TYPE_STEEL || defendType == TYPE_FIRE ||
          defendType == TYPE_FAIRY) return -1;
      return 0;
    case TYPE_ROCK:
      if (defendType == TYPE_FLYING || defendType == TYPE_BUG || defendType == TYPE_FIRE || defendType == TYPE_ICE) return 1;
      if (defendType == TYPE_FIGHTING || defendType == TYPE_GROUND || defendType == TYPE_STEEL) return -1;
      return 0;
    case TYPE_GHOST:
      if (defendType == TYPE_GHOST || defendType == TYPE_PSYCHIC) return 1;
      if (defendType == TYPE_DARK) return -1;
      if (defendType == TYPE_NORMAL) return -2;
      return 0;
    case TYPE_DRAGON:
      if (defendType == TYPE_DRAGON) return 1;
      if (defendType == TYPE_STEEL) return -1;
      if (defendType == TYPE_FAIRY) return -2;
      return 0;
    case TYPE_DARK:
      if (defendType == TYPE_GHOST || defendType == TYPE_PSYCHIC) return 1;
      if (defendType == TYPE_FIGHTING || defendType == TYPE_DARK || defendType == TYPE_FAIRY) return -1;
      return 0;
    case TYPE_STEEL:
      if (defendType == TYPE_ROCK || defendType == TYPE_ICE || defendType == TYPE_FAIRY) return 1;
      if (defendType == TYPE_STEEL || defendType == TYPE_FIRE || defendType == TYPE_WATER || defendType == TYPE_ELECTRIC) return -1;
      return 0;
    case TYPE_FAIRY:
      if (defendType == TYPE_FIGHTING || defendType == TYPE_DRAGON || defendType == TYPE_DARK) return 1;
      if (defendType == TYPE_POISON || defendType == TYPE_STEEL || defendType == TYPE_FIRE) return -1;
      return 0;
  }
  return 0;
}

uint8_t effectPctFor(uint8_t attackType, uint8_t defendType1, uint8_t defendType2) {
  uint32_t pct = 100;
  const uint8_t defendTypes[2] = { defendType1, defendType2 };
  for (uint8_t i = 0; i < 2; i++) {
    int8_t relation = typeRelation(attackType, defendTypes[i]);
    if (relation > 0) pct = pct * 150 / 100;
    else if (relation == -1) pct = pct * 67 / 100;
    else if (relation == -2) pct = pct * 40 / 100;
  }
  if (pct < 1) pct = 1;
  return pct > 255 ? 255 : (uint8_t)pct;
}

// Un Pokemon a double type attaque avec le plus efficace des deux.
uint8_t bestEffectPct(const BattleStats &attacker, const BattleStats &defender) {
  uint8_t first = effectPctFor(attacker.type1, defender.type1, defender.type2);
  if (attacker.type2 == TYPE_NONE) return first;
  uint8_t second = effectPctFor(attacker.type2, defender.type1, defender.type2);
  return second > first ? second : first;
}

uint16_t applyTypeMultiplier(uint16_t damage, const BattleStats &attacker, const BattleStats &defender) {
  uint32_t scaled = (uint32_t)damage * bestEffectPct(attacker, defender) / 100;
  if (scaled < 1) scaled = 1;
  return scaled > 65535 ? 65535 : (uint16_t)scaled;
}

uint16_t damageFor(const BattleStats &attacker, const BattleStats &defender, uint8_t luck) {
  uint16_t level = attacker.level > 0 ? attacker.level : 1;
  uint32_t pressure = (uint32_t)attacker.atk * (10 + level / 4);
  uint32_t guard = (uint32_t)defender.def + 35;
  uint32_t base = 1 + pressure / guard;
  uint32_t variation = 90 + (clampedLuck(luck) % 21);  // 90..110 %
  uint32_t damage = base * variation / 100;
  if (damage == 0) damage = 1;
  if (damage > 65535) damage = 65535;
  return applyTypeMultiplier((uint16_t)damage, attacker, defender);
}

void applyHit(uint16_t &hpLeft, uint16_t damage, uint16_t &damageTotal) {
  uint16_t dealt = damage > hpLeft ? hpLeft : damage;
  hpLeft -= dealt;
  damageTotal += dealt;
}

uint16_t turnHpFor(const BattleStats &stats) {
  uint16_t level = stats.level > 0 ? stats.level : 1;
  int32_t scaled = 30 + (int32_t)level * 5 + stats.def;
  if (stats.baseHp) {
    scaled += ((int32_t)stats.baseHp - 65) * (20 + level) / 60;
    if (scaled < 20 + level) scaled = 20 + level;
    return (uint16_t)scaled;
  }
  int32_t legacy = hpFor(stats);
  if (scaled < legacy) scaled = legacy;
  return scaled > 65535 ? 65535 : (uint16_t)scaled;
}

uint16_t cappedTurnDamage(const BattleStats &attacker,
                          const BattleStats &defender,
                          uint16_t defenderMaxHp,
                          uint8_t luck,
                          bool counter,
                          uint16_t powerPct,
                          uint8_t capPct = 35) {
  uint16_t damage = damageFor(attacker, defender, luck);
  damage = (uint16_t)((uint32_t)damage * powerPct / 100);
  if (damage == 0) damage = 1;
  if (counter) damage = (uint16_t)((uint32_t)damage * 3 / 2);
  uint16_t cap = (uint16_t)((uint32_t)defenderMaxHp * capPct / 100);
  if (cap < 1) cap = 1;
  if (damage > cap) damage = cap;
  return damage;
}

bool finished(const BattleRuntime &battle) {
  return battle.playerHp == 0 || battle.enemyHp == 0 || battle.round >= (battle.tier ? MAX_TIER_ROUNDS : MAX_TURN_ROUNDS);
}

bool winner(const BattleRuntime &battle) {
  if (battle.enemyHp == 0) return true;
  if (battle.playerHp == 0) return false;
  if (battle.tier) return (uint32_t)battle.playerHp * battle.enemyMaxHp >= (uint32_t)battle.enemyHp * battle.playerMaxHp;
  return battle.playerHp >= battle.enemyHp;
}

bool isAttackAction(BattleAction action) {
  return action == BATTLE_ATTACK || action == BATTLE_ATTACK_QUICK || action == BATTLE_ATTACK_HEAVY;
}

uint8_t attackPowerPct(BattleAction action) {
  if (action == BATTLE_ATTACK_QUICK) return 85;
  if (action == BATTLE_ATTACK_HEAVY) return 125;
  return 100;
}

uint8_t enemyDodgeChance(const BattleRuntime &battle, BattleAction action) {
  int chance = battle.enemy.spe > battle.player.spe ? 18 : 10;
  if (action == BATTLE_ATTACK_QUICK) chance -= 9;
  else if (action == BATTLE_ATTACK_HEAVY) chance += 22;
  if (chance < 0) chance = 0;
  if (chance > 45) chance = 45;
  return (uint8_t)chance;
}

// Tirage independant de luckRoll, reproductible dans les tests.
uint8_t planRoll(const BattleRuntime &battle, uint8_t luck) {
  uint32_t x = (uint32_t)luck * 2654435761u ^ ((uint32_t)battle.round * 40503u + battle.playerHp * 97u + battle.enemyHp);
  x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 13;
  return (uint8_t)(x % 100);
}

EnemyPlan nextEnemyPlan(const BattleRuntime &battle, EnemyPlan done, uint8_t luck) {
  if (battle.tier == 0) return ENEMY_ATTACK;
  if (done == ENEMY_CHARGE) return ENEMY_POWER;
  static const uint8_t charge[5] = { 0, 14, 20, 24, 26 };
  static const uint8_t guard[5]  = { 0, 0, 10, 14, 14 };
  uint8_t roll = planRoll(battle, luck);
  if (battle.enemyHealsLeft && battle.enemyHp * 100UL <= battle.enemyMaxHp * 35UL && roll < 55) return ENEMY_HEAL;
  if (done == ENEMY_GUARD || done == ENEMY_POWER) return ENEMY_ATTACK;
  if (roll < charge[battle.tier]) return ENEMY_CHARGE;
  if (roll < charge[battle.tier] + guard[battle.tier]) return ENEMY_GUARD;
  return ENEMY_ATTACK;
}
}  // namespace

uint8_t battleTierFor(uint8_t level, bool arena) {
  if (arena) return BATTLE_TIER_ARENA;
  return level < 12 ? 1 : level < 40 ? 2 : 3;
}

void trainOpponent(BattleStats &enemy, uint8_t playerTraining, uint8_t minimum) {
  uint8_t bonus = (uint16_t)(playerTraining > 100 ? 100 : playerTraining) * 65 / 100;
  if (bonus < minimum) bonus = minimum;
  enemy.atk += bonus; enemy.def += bonus; enemy.spe += bonus;
}

uint16_t duelMaxHp(int16_t dex, uint8_t level) { return turnHpFor(wildBattleStats(dex, level)); }
uint16_t duelSpeed(int16_t dex, uint8_t level) { return wildBattleStats(dex, level).spe; }

uint16_t duelDamage(int16_t attackerDex, uint8_t attackerLevel, int16_t defenderDex, uint8_t defenderLevel,
                    uint32_t seed, bool counter, bool &critical, uint8_t &typePct) {
  seed ^= seed >> 16; seed *= 0x7FEB352Du; seed ^= seed >> 15; seed *= 0x846CA68Bu; seed ^= seed >> 16;
  BattleStats attacker = wildBattleStats(attackerDex, attackerLevel);
  BattleStats defender = wildBattleStats(defenderDex, defenderLevel);
  typePct = bestEffectPct(attacker, defender);
  critical = (seed >> 8) % 100 < 7;
  uint16_t power = critical ? 290 : 195;
  return cappedTurnDamage(attacker, defender, turnHpFor(defender), seed % 100, counter, power, critical ? 55 : 45);
}

uint8_t battleTypeEffectPct(uint8_t attackType, uint8_t defendType1, uint8_t defendType2) {
  return effectPctFor(attackType, defendType1, defendType2);
}

bool canStartWildBattle(bool isEgg, bool sleeping, uint8_t ceremony) {
  return !isEgg && !sleeping && ceremony == 0;
}

uint8_t wildLevelFor(uint8_t petLevel, uint8_t luckRoll) {
  int base = (int)(petLevel ? petLevel : 1);
  int delta;
  if (luckRoll < 55) delta = (int)(luckRoll % 3) - 1;       // -1..+1, most common
  else if (luckRoll < 85) delta = -2 - (int)(luckRoll % 3); // -2..-4, fair catch-up fights
  else delta = 2 + (int)(luckRoll % 2);                     // +2..+3, occasional danger
  int level = base + delta;
  if (level < 1) level = 1;
  return level > 100 ? 100 : (uint8_t)level;
}

int16_t pickWildSpecies(uint32_t roll) {
  // Trois tirages decorreles : generation, rarete, puis espece. Les 386
  // Pokemon sont accessibles, au lieu de reutiliser le meme nombre 0..99.
  uint32_t x = roll + 0x9E3779B9u;
  x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
  uint8_t generation = (uint8_t)(x % 3); // 1G/2G/3G a parts quasi egales
  uint8_t rarityRoll = (uint8_t)((x >> 8) % 100);
  uint8_t targetRarity = rarityRoll < 55 ? R_COMUN
                         : rarityRoll < 80 ? R_EVO
                         : rarityRoll < 98 ? R_RARO : R_LEGENDARIO;
  const int16_t first = generation == 0 ? 1 : (generation == 1 ? 152 : 252);
  const int16_t last  = generation == 0 ? 151 : (generation == 1 ? 251 : 386);
  int16_t pool[151];
  int count = 0;
  for (int16_t dex = first; dex <= last; dex++) {
    if (DEX_TBL[dex].rarity == targetRarity) pool[count++] = dex;
  }
  if (count == 0) {
    for (int16_t dex = first; dex <= last; dex++) pool[count++] = dex;
  }
  return count > 0 ? pool[(x >> 16) % count] : first;
}

int16_t pickWildSpeciesForBiome(uint8_t biome, uint32_t roll) {
  if (biome > 6) biome = 0;
  uint32_t x = roll + 0x6D2B79F5u + (uint32_t)biome * 0x9E3779B9u;
  x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
  uint8_t generation = (uint8_t)(x % 3);
  uint8_t rarityRoll = (uint8_t)((x >> 8) % 100);
  uint8_t targetRarity = rarityRoll < 55 ? R_COMUN
                         : rarityRoll < 80 ? R_EVO
                         : rarityRoll < 98 ? R_RARO : R_LEGENDARIO;
  int16_t pool[386];
  int count = 0;
  const int16_t first = generation == 0 ? 1 : (generation == 1 ? 152 : 252);
  const int16_t last  = generation == 0 ? 151 : (generation == 1 ? 251 : 386);
  for (int16_t dex = first; dex <= last; dex++) {
    bool matches = biome == 6
      ? (DEX_TBL[dex].type1 == TYPE_FLYING || DEX_TBL[dex].type2 == TYPE_FLYING)
      : DEX_TBL[dex].biome == biome;
    if (matches && DEX_TBL[dex].rarity == targetRarity) pool[count++] = dex;
  }
  if (count == 0) {
    for (int16_t dex = 1; dex <= DEX_COUNT; dex++)
      if ((biome == 6
           ? (DEX_TBL[dex].type1 == TYPE_FLYING || DEX_TBL[dex].type2 == TYPE_FLYING)
           : DEX_TBL[dex].biome == biome) && DEX_TBL[dex].rarity == targetRarity) pool[count++] = dex;
  }
  if (count == 0) {
    for (int16_t dex = 1; dex <= DEX_COUNT; dex++)
      if (biome == 6
          ? (DEX_TBL[dex].type1 == TYPE_FLYING || DEX_TBL[dex].type2 == TYPE_FLYING)
          : DEX_TBL[dex].biome == biome) pool[count++] = dex;
  }
  return count ? pool[(x >> 16) % count] : pickWildSpecies(x);
}

// ---- regions : Kanto 1-151, Johto 152-251, Hoenn 252-386 ----
uint8_t regionOfDex(int16_t dex) { return dex <= 151 ? 0 : dex <= 251 ? 1 : 2; }

// Lieux de vie d'apres les jeux, quand le type seul ne suffit pas : sans cette
// table, la Prairie recevait tous les Pokemon sans habitat evident.
namespace {
enum : uint8_t { P = 1, L = 2, F = 4, V = 8, M = 16, N = 32, C = 64 };   // prairie, plage, foret, feu, montagne, neige, ciel
const struct { int16_t first, last; uint8_t places; } HOMES[] = {
  { 25, 26, P|F },   // Pikachu : Foret de Jade
  { 35, 36, M },   // Melofee : Mont Selenite
  { 41, 42, M|C },   // Nosferapti
  { 46, 47, P|F|M },   // Paras
  { 48, 49, P|F },   // Mimitoss : Parc Safari
  { 66, 68, M },   // Machoc
  { 79, 80, L|N },   // Ramoloss : Iles Ecume
  { 86, 87, L|N },   // Otaria
  { 88, 89, V },   // Tadmorv : Manoir
  { 90, 91, L|N },   // Kokiyas
  { 92, 94, V },   // Fantominus : Manoir hante
  { 102, 103, P|F },   // Noeunoeuf : Parc Safari
  { 104, 105, P|M },   // Osselait : Parc Safari
  { 106, 107, M },   // Kicklee, Tygnon
  { 109, 110, V },   // Smogo : Manoir
  { 111, 112, P|M },   // Rhinocorne : Parc Safari
  { 114, 114, P|F },   // Saquedeneu : Parc Safari
  { 123, 123, P|F },   // Insecateur : Parc Safari
  { 127, 127, P|F },   // Scarabrute : Parc Safari
  { 132, 132, P|V },   // Metamorph
  { 144, 144, N },   // Artikodin : Iles Ecume
  { 145, 145, C },   // Electhor
  { 150, 150, V|M },   // Mewtwo : cree au Manoir, retire dans une grotte
  { 151, 151, V },   // Mew : journaux du Manoir
  { 163, 164, F|C },   // Hoothoot : Bois aux Chenes
  { 169, 169, M|C },   // Nostenfer
  { 172, 172, P|F },   // Pichu
  { 173, 173, M },   // Melo
  { 185, 185, P|F },   // Simularbre
  { 190, 190, F },   // Capumain
  { 197, 197, F },   // Noctali
  { 198, 198, F|C },   // Cornebre
  { 200, 200, M },   // Feuforeve : Mont Argente
  { 201, 202, M },   // Zarbi, Qulbutoke
  { 206, 206, M },   // Insolourdo
  { 208, 208, M },   // Steelix
  { 215, 215, M|N },   // Farfuret
  { 216, 217, M },   // Teddiursa
  { 227, 227, M|C },   // Airmure
  { 228, 229, V },   // Malosse : Tour Cendree
  { 236, 237, M },   // Debugant
  { 243, 244, V },   // Raikou, Entei : reveilles dans la Tour Cendree
  { 245, 245, L|V },   // Suicune
  { 249, 249, L },   // Lugia : Tourb'Iles
  { 250, 250, C },   // Ho-Oh : sommet de la Tour Carillon
  { 251, 251, F },   // Celebi : autel du Bois aux Chenes
  { 261, 264, P|F },   // Medhyena, Zigzaton : Bois Clementi
  { 276, 277, F|C },   // Nirondelle : Bois Clementi
  { 287, 289, F },   // Parecool : Bois Clementi
  { 293, 297, M },   // Chuchmur, Makuhita
  { 298, 298, L },   // Azurill
  { 302, 303, M|C },   // Tenefix, Mysdibule : Pilier Celeste
  { 304, 308, M },   // Galekid, Meditikka
  { 313, 315, P|F },   // Muciole, Lumivole, Roselia
  { 320, 321, L|N },   // Wailmer : Grotte Trefonds
  { 325, 327, V },   // Spoink, Spinda : flancs du Mont Chimnee
  { 328, 330, V|M },   // Kraknoix : desert
  { 331, 332, V },   // Cacnea : desert
  { 343, 344, M|C },   // Balbuto, Kaorine
  { 353, 356, C },   // Polichombr, Skelenox
  { 358, 358, C },   // Eoko
  { 371, 372, M },   // Draby : Site Meteore
  { 373, 373, M|C },   // Drattak
  { 374, 376, M },   // Terhal : Site Meteore
  { 379, 379, M },   // Registeel
  { 380, 381, C },   // Latias, Latios
  { 384, 384, C },   // Rayquaza : Pilier Celeste
  { 385, 385, M },   // Jirachi
  { 386, 386, M|C },   // Deoxys : meteorites et Pilier Celeste
};
}  // namespace

bool livesInBiome(int16_t dex, uint8_t biome) {
  const DexEntry &e = DEX_TBL[dex];
  for (const auto &home : HOMES) if (dex >= home.first && dex <= home.last) return home.places >> biome & 1;
  if (biome == 6) return e.type1 == TYPE_FLYING || e.type2 == TYPE_FLYING;
  // La neige accueille aussi les types Glace ranges ailleurs (Lokhlass, Lamantine...),
  // sinon celle de Kanto n'aurait que deux especes.
  if (biome == 5 && (e.type1 == TYPE_ICE || e.type2 == TYPE_ICE)) return true;
  return e.biome == biome;
}

// biome 0-6, ou 255 pour toute la region (rencontres de l'accueil). Jamais un
// Pokemon d'une autre region.
int16_t pickWildSpeciesInRegion(uint8_t region, uint8_t biome, uint32_t roll) {
  static const int16_t FIRST[3] = { 1, 152, 252 }, LAST[3] = { 151, 251, 386 };
  if (region > 2) region = 0;
  uint32_t x = roll + 0x6D2B79F5u + (uint32_t)(biome + 7u * region) * 0x9E3779B9u;
  x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
  const uint8_t r = (uint8_t)((x >> 8) % 100);
  const uint8_t wanted = r < 55 ? R_COMUN : r < 80 ? R_EVO : r < 98 ? R_RARO : R_LEGENDARIO;
  // Rarete absente du biome : la plus proche, sans jamais offrir un legendaire
  // plus souvent que prevu.
  static const uint8_t ORDER[4][4] = {
    { R_COMUN, R_EVO, R_RARO, R_LEGENDARIO }, { R_EVO, R_COMUN, R_RARO, R_LEGENDARIO },
    { R_RARO, R_EVO, R_COMUN, R_LEGENDARIO }, { R_LEGENDARIO, R_RARO, R_EVO, R_COMUN } };
  const uint8_t row = wanted == R_COMUN ? 0 : wanted == R_EVO ? 1 : wanted == R_RARO ? 2 : 3;
  for (uint8_t step = 0; step < 4; step++) {
    int16_t pool[151]; int count = 0;
    for (int16_t dex = FIRST[region]; dex <= LAST[region]; dex++)
      if (DEX_TBL[dex].rarity == ORDER[row][step] && (biome > 6 || livesInBiome(dex, biome))) pool[count++] = dex;
    if (count) return pool[(x >> 16) % count];
  }
  return FIRST[region];
}

BattleStats wildBattleStats(int16_t dex, uint8_t level) {
  if (dex < 1 || dex > DEX_COUNT) dex = 1;
  const DexEntry &entry = DEX_TBL[dex];
  uint8_t lvl = level ? level : 1;
  BattleStats stats = {};
  stats.hp = 0;
  stats.atk = entry.bAtk + lvl;
  stats.def = entry.bDef + lvl;
  stats.spe = entry.bSpe + lvl;
  stats.level = lvl;
  stats.type1 = entry.type1;
  stats.type2 = entry.type2;
  stats.baseHp = entry.bHp;
  return stats;
}

BattleRuntime beginBattleRuntime(const BattleStats &player, const BattleStats &enemy, uint8_t tier) {
  BattleRuntime battle = {};
  battle.player = player;
  battle.enemy = enemy;
  battle.playerMaxHp = turnHpFor(player);
  battle.enemyMaxHp = turnHpFor(enemy);
  battle.tier = tier > BATTLE_TIER_ARENA ? BATTLE_TIER_ARENA : tier;
  battle.enemyPlan = ENEMY_ATTACK;
  battle.enemyHealsLeft = tier >= 4 && enemy.level >= 40 ? 2 : tier >= 2 ? 1 : 0;
  // Les champions tiennent un peu plus longtemps au fil des arenes.
  if (tier >= 4) battle.enemyMaxHp = (uint16_t)((uint32_t)battle.enemyMaxHp * (100 + enemy.level / 8) / 100);
  battle.playerHp = battle.playerMaxHp;
  battle.enemyHp = battle.enemyMaxHp;
  battle.restUsesLeft = 2;
  battle.counterReady = false;
  return battle;
}

BattleTurnResult stepBattle(BattleRuntime &battle, BattleAction action, uint8_t luckRoll) {
  BattleTurnResult turn = {};
  if (finished(battle)) {
    turn.battleEnded = true;
    turn.playerWon = winner(battle);
    return turn;
  }

  uint8_t luck = clampedLuck(luckRoll);
  turn.playerTypePct = bestEffectPct(battle.player, battle.enemy);
  turn.enemyTypePct = bestEffectPct(battle.enemy, battle.player);
  if (action == BATTLE_REST && battle.restUsesLeft == 0) {
    turn.playerRested = true;
    turn.restFailed = true;
    return turn;
  }

  battle.round++;
  const EnemyPlan plan = battle.enemyPlan;
  turn.enemyDid = plan;
  // Combats plus courts et plus tranchants que l'ancien moteur.
  const uint8_t pace = battle.tier ? 145 : 100;
  const uint8_t dodgeChance = !battle.tier || battle.dodgeStreak == 0 ? 85 : battle.dodgeStreak == 1 ? 50 : 25;
  battle.dodgeStreak = action == BATTLE_DODGE ? battle.dodgeStreak + 1 : 0;

  if (action == BATTLE_REST) {
    turn.playerRested = true;
    battle.restUsesLeft--;
    uint16_t heal = (uint16_t)((uint32_t)battle.playerMaxHp * 28 / 100);
    if (heal < 6) heal = 6;
    uint16_t missing = battle.playerMaxHp - battle.playerHp;
    turn.playerHeal = heal > missing ? missing : heal;
    battle.playerHp += turn.playerHeal;
  } else if (isAttackAction(action)) {
    // Occupe a se concentrer, se soigner ou se proteger, il ne peut pas esquiver.
    uint8_t evade = plan == ENEMY_ATTACK || plan == ENEMY_POWER ? enemyDodgeChance(battle, action) : 0;
    if (battle.tier && action == BATTLE_ATTACK_HEAVY && evade > 12) evade -= 12;
    turn.enemyDodged = ((uint16_t)luck + battle.enemy.spe / 2) % 100 < evade;
    if (!turn.enemyDodged) {
      turn.counterUsed = battle.counterReady;
      turn.playerDamage = cappedTurnDamage(battle.player, battle.enemy, battle.enemyMaxHp,
                                           luck, battle.counterReady,
                                           (uint16_t)attackPowerPct(action) * pace / 100, battle.tier ? 45 : 35);
      if (plan == ENEMY_GUARD) {
        turn.guardPierced = action == BATTLE_ATTACK_HEAVY;
        if (!turn.guardPierced) turn.playerDamage = turn.playerDamage > 2 ? turn.playerDamage * 2 / 5 : 1;
      }
      // Le nombre affiché doit être exactement le nombre de PV réellement retirés.
      if (turn.playerDamage > battle.enemyHp) turn.playerDamage = battle.enemyHp;
      battle.counterReady = false;
      applyHit(battle.enemyHp, turn.playerDamage, battle.playerDamageTotal);
    }
  }

  if (battle.enemyHp > 0 && plan == ENEMY_HEAL && battle.enemyHealsLeft) {
    battle.enemyHealsLeft--;
    uint16_t heal = (uint16_t)((uint32_t)battle.enemyMaxHp * 25 / 100);
    uint16_t missing = battle.enemyMaxHp - battle.enemyHp;
    turn.enemyHeal = heal > missing ? missing : heal;
    battle.enemyHp += turn.enemyHeal;
  }
  const bool strikes = plan == ENEMY_ATTACK || plan == ENEMY_POWER;
  bool enemyActs = strikes && battle.enemyHp > 0 &&
                   (!turn.enemyDodged || action == BATTLE_ATTACK_HEAVY || battle.tier);
  if (enemyActs) {
    uint16_t enemyHit = cappedTurnDamage(battle.enemy, battle.player, battle.playerMaxHp, 99 - luck, false,
                                         plan == ENEMY_POWER ? pace * 19 / 10 : pace, plan == ENEMY_POWER ? 60 : battle.tier ? 40 : 35);
    if (action == BATTLE_DODGE) {
      if (luck < dodgeChance) {
        turn.playerDodged = true;
        battle.counterReady = true;
        turn.counterReady = true;
        enemyHit = 0;
      } else {
        enemyHit = enemyHit > 2 ? enemyHit / 3 : 1;
      }
    } else if (action == BATTLE_ATTACK_QUICK) {
      turn.quickGuard = true;
      enemyHit = (uint16_t)((uint32_t)enemyHit * 85 / 100);
      if (enemyHit == 0) enemyHit = 1;
    } else if (action == BATTLE_ATTACK_HEAVY) {
      turn.heavyRisk = true;
      enemyHit = (uint16_t)((uint32_t)enemyHit * 120 / 100);
      if (enemyHit == 0) enemyHit = 1;
    } else if (action == BATTLE_REST) {
      turn.playerGuarded = true;
      enemyHit = (uint16_t)((uint32_t)enemyHit * 70 / 100);
      if (enemyHit == 0) enemyHit = 1;
    }
    if (enemyHit > 0) {
      turn.enemyDamage = enemyHit > battle.playerHp ? battle.playerHp : enemyHit;
      applyHit(battle.playerHp, turn.enemyDamage, battle.enemyDamageTotal);
    }
  }

  battle.enemyPlan = nextEnemyPlan(battle, plan, luck);
  turn.battleEnded = finished(battle);
  turn.playerWon = turn.battleEnded ? winner(battle) : false;
  return turn;
}

BattleResult resolveBattle(const BattleStats &player,
                           const BattleStats &enemy,
                           const BattleOptions &options) {
  BattleResult result = {};
  result.playerHpLeft = hpFor(player);
  result.enemyHpLeft = hpFor(enemy);

  const uint8_t luck = clampedLuck(options.luckRoll);
  const bool playerFirst = player.spe == enemy.spe ? luck >= 50 : player.spe > enemy.spe;
  const uint16_t playerHit = damageFor(player, enemy, luck);
  const uint16_t enemyHit = damageFor(enemy, player, 99 - luck);

  for (uint8_t round = 0; round < MAX_BATTLE_ROUNDS; round++) {
    result.rounds = round + 1;
    if (playerFirst) {
      applyHit(result.enemyHpLeft, playerHit, result.playerDamage);
      if (result.enemyHpLeft == 0) break;
      applyHit(result.playerHpLeft, enemyHit, result.enemyDamage);
      if (result.playerHpLeft == 0) break;
    } else {
      applyHit(result.playerHpLeft, enemyHit, result.enemyDamage);
      if (result.playerHpLeft == 0) break;
      applyHit(result.enemyHpLeft, playerHit, result.playerDamage);
      if (result.enemyHpLeft == 0) break;
    }
  }

  if (result.enemyHpLeft == 0) {
    result.playerWon = true;
  } else if (result.playerHpLeft == 0) {
    result.playerWon = false;
  } else if (result.enemyHpLeft != result.playerHpLeft) {
    result.playerWon = result.enemyHpLeft < result.playerHpLeft;
  } else {
    result.playerWon = playerFirst;
  }

  return result;
}
