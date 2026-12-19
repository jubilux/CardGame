#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Common/BattleSnapshot.h"
#include "Battle/IBattleEffects.h"

// 敌人行为策略抽象基类：
// 敌人对象仅持有无状态策略逻辑，战斗中的可变生命/护盾/毒层/狂暴标记
// 统一由 BattleManager 中的 EnemySnapshot 维护，蓄力进度属于本轮意图。
class Enemy {
 public:
  virtual int Kind() const = 0;
  virtual std::string Name() const = 0;
  virtual int MaxHp() const = 0;

  // 轮初决策下一回合行动意图及目标。
  virtual IntentSnapshot ChooseIntent(
      const EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const = 0;

  // 本回合受击或状态变化后检查是否立即变招（幂等；无变化返回 std::nullopt）。
  virtual std::optional <IntentSnapshot> OnStatusChanged(
      EnemySnapshot& /*self*/, int /*round*/,
      const std::vector<PlayerSnapshot>& /*players*/) const {
    return std::nullopt;
  }

  // 对完整阵容做只读决策。轮初、出牌后及全体结毒后刷新，不持有队友指针。
  virtual std::optional<IntentSnapshot> OnFormationChanged(
      const EnemySnapshot&, const BattleSnapshot&) const {
    return std::nullopt;
  }

  // 按快照中已锁定的意图执行效果，确保界面预告与实际结算数值完全一致。
  virtual void ExecuteIntent(const EnemySnapshot& self,
                             IBattleEffects& fx) const;

  virtual ~Enemy() = default;
};

// Kind 1：凝胶史莱姆（22 HP），固定攻击 5，双人模式下按回合奇偶轮换目标。
class SlimeEnemy final : public Enemy {
 public:
  static constexpr int kKind = 1;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Slime"; }
  int MaxHp() const override { return 22; }
  IntentSnapshot ChooseIntent(
      const EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
};

// Kind 2：灰袍祭司（26 HP），第 1/2 轮攻击 4 + 施毒 2 层，每第 3 轮护盾 7。
class CultistEnemy final : public Enemy {
 public:
  static constexpr int kKind = 2;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Cultist"; }
  int MaxHp() const override { return 26; }
  IntentSnapshot ChooseIntent(
      const EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
};

// Kind 3：雾港幽影（30 HP），奇数轮全体 AOE 4，偶数轮单体高伤 7。
class WraithEnemy final : public Enemy {
 public:
  static constexpr int kKind = 3;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Harbor Wraith"; }
  int MaxHp() const override { return 30; }
  IntentSnapshot ChooseIntent(
      const EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
};

// Kind 4：断钟守卫首领（44 HP），常规阶段轮换攻击 6 与全体 4+护盾 4；
// 本回合生命首次跌至 <= 50%（<= 22 HP）时立即变招为狂暴重击 10 并刷新意图。
class BossEnemy final : public Enemy {
 public:
  static constexpr int kKind = 4;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Bell Warden"; }
  int MaxHp() const override { return 44; }
  IntentSnapshot ChooseIntent(
      const EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
  std::optional<IntentSnapshot> OnStatusChanged(
      EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
  std::optional<IntentSnapshot> OnFormationChanged(
      const EnemySnapshot& self, const BattleSnapshot& battle) const override;
};

// 哨站精英：奇数轮试探，偶数轮蓄力。策略无状态，多个敌人各自维护进度。
class LurkerEnemy final : public Enemy {
 public:
  static constexpr int kKind = 5;
  static constexpr int kStrike = 6;
  static constexpr int kCrush = 24;
  static constexpr int kBreakDamage = 12;

  int Kind() const override { return kKind; }
  std::string Name() const override { return "Abyss Lurker"; }
  int MaxHp() const override { return 42; }
  IntentSnapshot ChooseIntent(
      const EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
  std::optional<IntentSnapshot> OnStatusChanged(
      EnemySnapshot& self, int round,
      const std::vector<PlayerSnapshot>& players) const override;
  void ExecuteIntent(const EnemySnapshot& self, IBattleEffects& fx) const override;
};

class MirrorKnightEnemy final : public Enemy {
 public:
  static constexpr int kKind = 6;
  static constexpr int kShell = 8;
  static constexpr int kReflect = 3;
  static constexpr int kCounter = 14;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Mirror Knight"; }
  int MaxHp() const override { return 46; }
  IntentSnapshot ChooseIntent(const EnemySnapshot&, int round,
                              const std::vector<PlayerSnapshot>& players) const override;
  std::optional<IntentSnapshot> OnFormationChanged(
      const EnemySnapshot& self, const BattleSnapshot& battle) const override;
};

class TidePriestEnemy final : public Enemy {
 public:
  static constexpr int kKind = 7;
  static constexpr int kPeriod = 3;
  static constexpr int kSingle = 11;
  static constexpr int kDouble = 18;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Tide Priest"; }
  int MaxHp() const override { return 34; }
  IntentSnapshot ChooseIntent(const EnemySnapshot&, int round,
                              const std::vector<PlayerSnapshot>& players) const override;
  std::optional<IntentSnapshot> OnFormationChanged(
      const EnemySnapshot& self, const BattleSnapshot& battle) const override;
};

class TideSpawnEnemy final : public Enemy {
 public:
  static constexpr int kKind = 8;
  int Kind() const override { return kKind; }
  std::string Name() const override { return "Tide Spawn"; }
  int MaxHp() const override { return 10; }
  IntentSnapshot ChooseIntent(const EnemySnapshot&, int round,
                              const std::vector<PlayerSnapshot>& players) const override;
  std::optional<IntentSnapshot> OnFormationChanged(
      const EnemySnapshot& self, const BattleSnapshot& battle) const override;
};
