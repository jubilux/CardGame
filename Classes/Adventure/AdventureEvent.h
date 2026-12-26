#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "Common/GameConfig.h"
#include "Common/GameTypes.h"

struct EventOptionSnapshot {
  std::string title;
  std::string detail;
  bool enabled = true;
  std::string disabled_reason;
};

struct EventSnapshot {
  int event_id = 0;
  std::string title;
  std::string narrative;
  std::vector<EventOptionSnapshot> options;

  // 进入事件时一次性锁存的确定性标的，防止 UI 重建导致结果漂移。
  RelicId offered_relic_id = 0;
  CardId offered_card_id = 0;
  CardId target_basic_card_id = 0;
  PotionId offered_potion_id = 0;
};

struct EventResolution {
  bool applied = false;
  std::string feedback;
  int next_battle_enemy_hp_penalty = 0;
};

// 原创随机事件抽象基类（无状态策略，满足开闭原则 OCP）。
class AdventureEvent {
 public:
  virtual int Id() const = 0;
  virtual EventSnapshot BuildSnapshot(unsigned event_seed,
                                      const PlayerSetup& hero,
                                      int max_hp) const = 0;
  virtual EventResolution ResolveOption(std::size_t option_index,
                                        const EventSnapshot& locked,
                                        PlayerSetup& hero,
                                        int max_hp) const = 0;
  virtual ~AdventureEvent() = default;
};

class ShipwreckEvent final : public AdventureEvent {
 public:
  static constexpr int kId = 1;
  static constexpr int kHpCost = 6;
  static constexpr int kSafeHeal = 6;

  int Id() const override { return kId; }
  EventSnapshot BuildSnapshot(unsigned event_seed, const PlayerSetup& hero,
                              int max_hp) const override;
  EventResolution ResolveOption(std::size_t option_index,
                                const EventSnapshot& locked, PlayerSetup& hero,
                                int max_hp) const override;
};

class MistMerchantEvent final : public AdventureEvent {
 public:
  static constexpr int kId = 2;
  static constexpr std::size_t kMinDeckSize = 5;

  int Id() const override { return kId; }
  EventSnapshot BuildSnapshot(unsigned event_seed, const PlayerSetup& hero,
                              int max_hp) const override;
  EventResolution ResolveOption(std::size_t option_index,
                                const EventSnapshot& locked, PlayerSetup& hero,
                                int max_hp) const override;
};

class CursedLighthouseEvent final : public AdventureEvent {
 public:
  static constexpr int kId = 3;
  static constexpr int kHealAmount = 15;
  static constexpr int kEnemyHpPenaltyPercent = 20;

  int Id() const override { return kId; }
  EventSnapshot BuildSnapshot(unsigned event_seed, const PlayerSetup& hero,
                              int max_hp) const override;
  EventResolution ResolveOption(std::size_t option_index,
                                const EventSnapshot& locked, PlayerSetup& hero,
                                int max_hp) const override;
};

namespace event_factory {

std::unique_ptr<AdventureEvent> Create(int event_id);
EventSnapshot CreateSnapshotForNode(unsigned adventure_seed, NodeId node_id,
                                    const PlayerSetup& hero, int max_hp);

}  // namespace event_factory
