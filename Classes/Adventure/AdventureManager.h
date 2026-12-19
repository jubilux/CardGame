#pragma once

#include <vector>

#include "Adventure/MapManager.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameConfig.h"
#include "Common/GameTypes.h"

enum class AdventureStep { Map, Battle, Camp, Reward, Won, Lost };

// 单机冒险战役状态机：
// 负责维护第 1 章分支进度、角色跨战生命值、永久牌组、遗物与随机种子，
// 与 BattleManager 之间仅通过 BattleSetup（入参）和 BattleSnapshot（回传）交互。
class AdventureManager {
 public:
  explicit AdventureManager(int character_id, unsigned seed = 1);
  AdventureManager(PlayerSetup initial_hero, int max_hp, unsigned seed = 1);

  AdventureStep Step() const { return step_; }
  unsigned Seed() const { return seed_; }
  int MaxHp() const { return max_hp_; }
  const MapManager& Route() const { return map_; }
  const PlayerSetup& Hero() const { return hero_; }
  const std::vector<CardId>& CurrentRewardOffers() const {
    return current_offers_;
  }
  std::vector<RelicId> AvailableCampRelics() const;

  // 从 Map 状态进入相邻节点；若为战斗/首领节点则填充 out_setup 并切至 Battle，
  // 若为营地节点则切至 Camp；非法状态或非相邻节点返回 false 且无副作用。
  bool EnterNode(NodeId id, BattleSetup& out_setup);

  // 两处休整均只接受 kRestHeal。满血时有遗物则选遗物，无遗物则允许离开。
  static constexpr int kRestHeal = 12;
  bool ChooseCampHeal(int heal_amount = kRestHeal);
  bool ChooseCampRelic(RelicId relic_id);

  // 战斗结束后同步剩余生命并根据胜负与节点类型推进状态机。
  void FinishBattle(const BattleSnapshot& result);

  // 选牌和跳过都结束本次选牌，精英战随后进入补给阶段。
  bool TakeRewardCard(CardId id);
  bool SkipReward();

 private:
  void FinishCardReward();

  MapManager map_;
  PlayerSetup hero_;
  int max_hp_ = 0;
  unsigned seed_ = 1;
  AdventureStep step_ = AdventureStep::Map;
  std::vector<CardId> current_offers_;
};
