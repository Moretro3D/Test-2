#pragma once
#include "battle.h"
// Combat 2 contre 2 (Levy et Tatia). Le moteur reste un duel : a chaque tour, la
// paire suivante passe devant, et un Pokemon K.O. est remplace par son allie.
struct BattleDuo {
  struct Mine { BattleStats stats; uint16_t hp, maxHp; uint8_t rests, dodges; bool counter; } mine[2];
  struct Foe { BattleStats stats; uint16_t hp, maxHp; uint8_t heals; EnemyPlan plan; uint8_t round; } foes[2];
  uint8_t me, foe, turn;   // paire en train de jouer
  bool on;

  void load(BattleRuntime &run) const {
    const Mine &m = mine[me]; const Foe &f = foes[foe];
    run.player = m.stats; run.playerHp = m.hp; run.playerMaxHp = m.maxHp;
    run.restUsesLeft = m.rests; run.dodgeStreak = m.dodges; run.counterReady = m.counter;
    run.enemy = f.stats; run.enemyHp = f.hp; run.enemyMaxHp = f.maxHp;
    run.enemyHealsLeft = f.heals; run.enemyPlan = f.plan;
    run.round = f.round & 31;    // rythme propre a chacun, jamais arrete par la limite de tours
  }
  void store(const BattleRuntime &run) {
    mine[me] = { run.player, run.playerHp, run.playerMaxHp, run.restUsesLeft, run.dodgeStreak, run.counterReady };
    foes[foe] = { run.enemy, run.enemyHp, run.enemyMaxHp, run.enemyHealsLeft, run.enemyPlan, run.round };
  }
  // `run` contient deja le Pokemon du joueur face au second adversaire.
  void start(BattleRuntime &run, const BattleStats &partner, const BattleStats &firstFoe) {
    on = true; turn = 0;
    me = 0; foe = 1; store(run);
    BattleRuntime other = beginBattleRuntime(partner, firstFoe, run.tier);
    me = 1; foe = 0; store(other);
    // Quatre barres a vider : un peu plus courtes, pour un combat qui reste vif.
    for (int i = 0; i < 2; i++) {
      mine[i].hp = mine[i].maxHp = (uint32_t)mine[i].maxHp * 7 / 10;
      foes[i].hp = foes[i].maxHp = (uint32_t)foes[i].maxHp * 7 / 10;
    }
    me = 0; load(run);
  }
  // Apres stepBattle : corrige la fin du combat, puis appelle la paire suivante.
  void next(BattleRuntime &run, BattleTurnResult &result) {
    store(run);
    const bool lost = !mine[0].hp && !mine[1].hp, won = !foes[0].hp && !foes[1].hp;
    result.battleEnded = lost || won;
    result.playerWon = won && !lost;
    if (result.battleEnded || result.restFailed) return;
    turn ^= 1;
    me = mine[turn].hp ? turn : turn ^ 1;
    foe = foes[turn].hp ? turn : turn ^ 1;
    load(run);
  }
};
