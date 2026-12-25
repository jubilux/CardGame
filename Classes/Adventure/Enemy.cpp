#include "Adventure/Enemy.h"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "Adventure/Intent.h"

namespace {

// 保持战斗快照中的玩家顺序。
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
  if (self.hp <= 0 || self.intent.skip_action) {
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
    EnemySnapshot& self, int round,
    const std::vector<PlayerSnapshot>& players) const {
  // 幂等保护：仅在首领存活、尚未狂暴且生命首次降至 <= 50% 时即时变招。
  if (self.hp <= 0 || self.enraged || self.hp * 2 > self.max_hp) {
    return std::nullopt;
  }
  self.enraged = true;
  // 双人时需要完整快照中的行动者。返回空值让本次刷新继续调用阵容回调。
  if (players.size() > 1) return std::nullopt;
  return ChooseIntent(self, round, players);
}

std::optional<IntentSnapshot> BossEnemy::OnFormationChanged(
    const EnemySnapshot& self, const BattleSnapshot& battle) const {
  if (self.hp <= 0 || !self.enraged || self.intent.type == IntentType::BuffAttack) {
    return std::nullopt;
  }
  // 只在变招时锁定出牌者。敌方阶段由毒伤触发时沿用首个存活目标。
  auto intent = ChooseIntent(self, battle.round, battle.players);
  if (battle.phase == BattlePhase::PlayerTurn) {
    for (const auto& player : battle.players) {
      if (player.id == battle.active_player_id && player.hp > 0) {
        intent.target_player_id = player.id;
        break;
      }
    }
  }
  return intent;
}

IntentSnapshot LurkerEnemy::ChooseIntent(
    const EnemySnapshot&, int round,
    const std::vector<PlayerSnapshot>& players) const {
  const int safe_round = std::max(1, round);
  const auto target = SelectRotatingAlive(players, safe_round);
  if (safe_round % 2 != 0) {
    return enemy_ai::MakeAttack(kStrike, target);
  }
  auto intent = enemy_ai::MakeBuffAttack(kCrush, target, "Abyssal Crush");
  intent.interrupt.threshold = kBreakDamage;
  return intent;
}

std::optional<IntentSnapshot> LurkerEnemy::OnStatusChanged(
    EnemySnapshot& self, int, const std::vector<PlayerSnapshot>&) const {
  // 出牌和中毒结算都可能触发刷新。重击取消后不重复发出变招日志。
  if (self.hp <= 0 || self.intent.value == 0 || !self.intent.interrupt.IsBroken()) {
    return std::nullopt;
  }
  auto cancelled = self.intent;
  cancelled.value = 0;
  cancelled.target_player_id = 0;
  cancelled.description = "蓄力被打断";
  return cancelled;
}

void LurkerEnemy::ExecuteIntent(const EnemySnapshot& self, IBattleEffects& fx) const {
  // 被打断后跳过整个动作，避免目标回退和零伤害攻击。
  if (!self.intent.interrupt.IsBroken()) {
    Enemy::ExecuteIntent(self, fx);
  }
}

namespace {
IntentSnapshot WaitIntent(const std::string& reason) {
  IntentSnapshot result;
  result.skip_action = true;
  result.description = reason;
  return result;
}

// 祭司和幼体从同一份存活列表推导意图，不依赖当前正在刷新的敌人顺序。
std::vector<EnemyId> RitualOfferings(const BattleSnapshot& battle) {
  std::vector<EnemyId> ids;
  for (const auto& ally : battle.enemies) {
    if (ally.kind == TideSpawnEnemy::kKind && ally.hp > 0) {
      ids.push_back(ally.id);
      if (ids.size() == 2) {
        break;
      }
    }
  }
  return ids;
}
}  // namespace

IntentSnapshot MirrorKnightEnemy::ChooseIntent(
    const EnemySnapshot&, int round, const std::vector<PlayerSnapshot>& players) const {
  const int safe_round = std::max(1, round);
  const auto target = SelectRotatingAlive(players, safe_round);
  if (safe_round % 2 != 0) {
    return enemy_ai::MakeAttack(8, target);
  }
  auto intent = enemy_ai::MakeBuffAttack(kCounter, target, "镜甲反击");
  intent.opening_block = kShell;
  intent.reflect_damage = kReflect;
  return intent;
}

std::optional<IntentSnapshot> MirrorKnightEnemy::OnFormationChanged(
    const EnemySnapshot& self, const BattleSnapshot& battle) const {
  // 只响应玩家破盾。敌方行动前按规则清盾不能取消已经锁定的反击。
  if (battle.phase == BattlePhase::PlayerTurn && self.hp > 0 &&
      self.intent.reflect_damage > 0 && self.block == 0) {
    return WaitIntent("镜甲破碎");
  }
  return std::nullopt;
}

IntentSnapshot TidePriestEnemy::ChooseIntent(
    const EnemySnapshot&, int round, const std::vector<PlayerSnapshot>& players) const {
  return enemy_ai::MakeAttack(4, SelectRotatingAlive(players, round));
}

std::optional<IntentSnapshot> TidePriestEnemy::OnFormationChanged(
    const EnemySnapshot& self, const BattleSnapshot& battle) const {
  if (self.hp <= 0 || battle.round <= 0) {
    return std::nullopt;
  }
  // 前一轮也按实时阵容刷新。最后一只幼体死亡时只撤销预警，保留本轮攻击。
  if (battle.round % kPeriod == kPeriod - 1) {
    const bool can_sacrifice = !RitualOfferings(battle).empty();
    const bool warned = !self.intent.warning.empty();
    if (can_sacrifice == warned) {
      return std::nullopt;
    }
    auto updated = self.intent;
    updated.warning = can_sacrifice ? "下轮献祭" : "";
    return updated;
  }
  if (battle.round % kPeriod != 0) {
    return std::nullopt;
  }
  auto offerings = RitualOfferings(battle);
  if (offerings.empty()) {
    if (self.intent.skip_action) {
      return std::nullopt;
    }
    return WaitIntent("献祭失败");
  }
  if (self.intent.sacrifices == offerings) {
    return std::nullopt;
  }
  auto ritual = enemy_ai::MakeBuffAttack(
      offerings.size() == 2 ? kDouble : kSingle,
      SelectRotatingAlive(battle.players, battle.round), "引潮献祭");
  ritual.description += " ×" + std::to_string(offerings.size());
  ritual.sacrifices = std::move(offerings);
  return ritual;
}

IntentSnapshot TideSpawnEnemy::ChooseIntent(
    const EnemySnapshot&, int round, const std::vector<PlayerSnapshot>& players) const {
  return enemy_ai::MakeAttack(3, SelectRotatingAlive(players, round));
}

std::optional<IntentSnapshot> TideSpawnEnemy::OnFormationChanged(
    const EnemySnapshot& self, const BattleSnapshot& battle) const {
  if (self.hp <= 0 || battle.round <= 0 ||
      battle.round % TidePriestEnemy::kPeriod != 0) {
    return std::nullopt;
  }
  const auto ids = RitualOfferings(battle);
  const bool waiting = std::find(ids.begin(), ids.end(), self.id) != ids.end() &&
      std::any_of(battle.enemies.begin(), battle.enemies.end(), [](const EnemySnapshot& e) {
        return e.kind == TidePriestEnemy::kKind && e.hp > 0;
      });
  if (waiting == self.intent.skip_action) {
    return std::nullopt;
  }
  if (waiting) {
    return WaitIntent("等待献祭");
  }
  return ChooseIntent(self, battle.round, battle.players);
}
