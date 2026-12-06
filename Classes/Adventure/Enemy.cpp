#include "Adventure/Enemy.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "Adventure/Intent.h"

namespace {

// 返回按玩家 ID 排序后当前所有存活玩家的 ID 列表。
std::vector<PlayerId> AlivePlayerIds(
    const std::vector<PlayerSnapshot>& players) {
  std::vector<PlayerId> alive;
  for (const auto& player : players) {
    if (player.hp > 0) {
      alive.push_back(player.id);
    }
  }
  return alive;
}

// 选取第一位存活玩家（无存活玩家时返回 0）。
PlayerId SelectFirstAlive(const std::vector<PlayerSnapshot>& players) {
  for (const auto& player : players) {
    if (player.hp > 0) {
      return player.id;
    }
  }
  return 0;
}

// 双人合作下按回合奇偶轮换瞄准存活玩家；单人或仅剩 1 人时直接锁定该玩家。
PlayerId SelectRotatingAlive(const std::vector<PlayerSnapshot>& players,
                             int round) {
  const auto alive = AlivePlayerIds(players);
  if (alive.empty()) {
    return 0;
  }
  const int safe_round = std::max(1, round);
  const std::size_t index =
      static_cast<std::size_t>(safe_round - 1) % alive.size();
  return alive[index];
}

// 选取当前生命最高的存活玩家（同血量时优先先出现的玩家）。
PlayerId SelectHighestHpAlive(const std::vector<PlayerSnapshot>& players) {
  PlayerId chosen = 0;
  int best_hp = -1;
  for (const auto& player : players) {
    if (player.hp > 0 && player.hp > best_hp) {
      best_hp = player.hp;
      chosen = player.id;
    }
  }
  return chosen;
}

// 执行单体意图时，若预告锁定的玩家已阵亡，则回退至另一名存活玩家。
PlayerId ResolveLiveTarget(PlayerId locked_target, const IBattleEffects& fx) {
  if (locked_target > 0 && fx.IsAlive(locked_target)) {
    return locked_target;
  }
  for (PlayerId candidate : {1, 2}) {
    if (fx.IsAlive(candidate)) {
      return candidate;
    }
  }
  return 0;
}

}  // namespace

namespace enemy_ai {

IntentSnapshot MakeAttack(int damage, PlayerId target_player_id) {
  IntentSnapshot intent;
  intent.type = IntentType::Attack;
  intent.value = std::max(0, damage);
  intent.secondary_value = 0;
  intent.target_player_id = target_player_id;
  intent.description = "Attack";
  return intent;
}

IntentSnapshot MakeDefend(int block) {
  IntentSnapshot intent;
  intent.type = IntentType::Defend;
  intent.value = std::max(0, block);
  intent.secondary_value = 0;
  intent.target_player_id = 0;
  intent.description = "Defend";
  return intent;
}

IntentSnapshot MakePoisonAttack(int damage, int poison_stacks,
                                PlayerId target_player_id) {
  IntentSnapshot intent;
  intent.type = IntentType::PoisonAttack;
  intent.value = std::max(0, damage);
  intent.secondary_value = std::max(0, poison_stacks);
  intent.target_player_id = target_player_id;
  intent.description = "Venom Strike";
  return intent;
}

IntentSnapshot MakeAoeAttack(int damage, int self_block) {
  IntentSnapshot intent;
  intent.type = IntentType::AoeAttack;
  intent.value = std::max(0, damage);
  intent.secondary_value = std::max(0, self_block);
  intent.target_player_id = 0;
  intent.description = self_block > 0 ? "Bell Shockwave + Block" : "Sweep AOE";
  return intent;
}

IntentSnapshot MakeBuffAttack(int damage, PlayerId target_player_id,
                              const std::string& description) {
  IntentSnapshot intent;
  intent.type = IntentType::BuffAttack;
  intent.value = std::max(0, damage);
  intent.secondary_value = 0;
  intent.target_player_id = target_player_id;
  intent.description = description;
  return intent;
}

}  // namespace enemy_ai

void Enemy::ExecuteIntent(const EnemySnapshot& self, IBattleEffects& fx) const {
  if (self.hp <= 0) {
    return;
  }
  const auto& intent = self.intent;
  switch (intent.type) {
    case IntentType::Defend:
      fx.GainBlock(self.id, intent.value);
      break;
    case IntentType::Attack:
    case IntentType::BuffAttack: {
      const PlayerId target = ResolveLiveTarget(intent.target_player_id, fx);
      if (target > 0) {
        fx.DealDamage(target, intent.value, self.id);
      }
      break;
    }
    case IntentType::PoisonAttack: {
      const PlayerId target = ResolveLiveTarget(intent.target_player_id, fx);
      if (target > 0) {
        fx.DealDamage(target, intent.value, self.id);
        if (intent.secondary_value > 0 && fx.IsAlive(target)) {
          fx.ApplyPoison(target, intent.secondary_value);
        }
      }
      break;
    }
    case IntentType::AoeAttack:
      fx.DealDamageAllPlayers(intent.value, self.id);
      if (intent.secondary_value > 0) {
        fx.GainBlock(self.id, intent.secondary_value);
      }
      break;
  }
}

IntentSnapshot SlimeEnemy::ChooseIntent(
    const EnemySnapshot& /*self*/, int round,
    const std::vector<PlayerSnapshot>& players) const {
  constexpr int kSlimeDamage = 5;
  return enemy_ai::MakeAttack(kSlimeDamage, SelectRotatingAlive(players, round));
}

IntentSnapshot CultistEnemy::ChooseIntent(
    const EnemySnapshot& /*self*/, int round,
    const std::vector<PlayerSnapshot>& players) const {
  constexpr int kCultistDamage = 4;
  constexpr int kCultistPoison = 2;
  constexpr int kCultistBlock = 7;
  const int safe_round = std::max(1, round);
  if (safe_round % 3 == 0) {
    return enemy_ai::MakeDefend(kCultistBlock);
  }
  return enemy_ai::MakePoisonAttack(kCultistDamage, kCultistPoison,
                                    SelectHighestHpAlive(players));
}

IntentSnapshot WraithEnemy::ChooseIntent(
    const EnemySnapshot& /*self*/, int round,
    const std::vector<PlayerSnapshot>& players) const {
  constexpr int kWraithAoeDamage = 4;
  constexpr int kWraithHeavyDamage = 7;
  const int safe_round = std::max(1, round);
  if (safe_round % 2 == 1) {
    return enemy_ai::MakeAoeAttack(kWraithAoeDamage, 0);
  }
  return enemy_ai::MakeAttack(kWraithHeavyDamage,
                              SelectRotatingAlive(players, safe_round));
}

IntentSnapshot BossEnemy::ChooseIntent(
    const EnemySnapshot& self, int round,
    const std::vector<PlayerSnapshot>& players) const {
  constexpr int kBossNormalDamage = 6;
  constexpr int kBossAoeDamage = 4;
  constexpr int kBossAoeBlock = 4;
  constexpr int kBossEnragedDamage = 10;

  if (self.enraged || (self.hp > 0 && self.hp * 2 <= self.max_hp)) {
    return enemy_ai::MakeBuffAttack(kBossEnragedDamage,
                                    SelectFirstAlive(players),
                                    "Enraged Strike");
  }
  const int safe_round = std::max(1, round);
  if (safe_round % 2 == 1) {
    return enemy_ai::MakeAttack(kBossNormalDamage,
                                SelectRotatingAlive(players, safe_round));
  }
  return enemy_ai::MakeAoeAttack(kBossAoeDamage, kBossAoeBlock);
}

std::optional<IntentSnapshot> BossEnemy::OnStatusChanged(
    EnemySnapshot& self, int /*round*/,
    const std::vector<PlayerSnapshot>& players) const {
  constexpr int kBossEnragedDamage = 10;
  // 幂等保护：仅在首领存活、尚未狂暴且生命首次降至 <= 50% 时即时变招。
  if (self.hp <= 0 || self.enraged || self.hp * 2 > self.max_hp) {
    return std::nullopt;
  }
  self.enraged = true;
  return enemy_ai::MakeBuffAttack(kBossEnragedDamage,
                                  SelectFirstAlive(players), "Enraged Strike");
}
