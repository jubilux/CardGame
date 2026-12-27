#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Common/GameTypes.h"
#include "cocos2d.h"

class AdventureManager;
class GameSession;

enum class RewardSceneMode { CardReward, CampRest, PotionReward };

struct RewardCardOption {
  CardId id = 0;
  std::string name;
  int cost = 0;
  CardType type = CardType::Attack;
  std::string description;
};

struct CampRelicOption {
  RelicId id = 0;
  std::string name;
  std::string description;
};

struct RewardSceneData {
  RewardSceneMode mode = RewardSceneMode::CardReward;
  int hp = 0;
  int max_hp = 0;
  int camp_heal_amount = 12;
  std::vector<RewardCardOption> card_offers;
  std::vector<CampRelicOption> relic_offers;
  bool elite = false;
  PotionId potion_offer = 0;
  PotionSlots potions{};
};

struct RewardSceneCallbacks {
  std::function<void(CardId)> on_pick_card;
  std::function<void()> on_skip_card;
  std::function<void()> on_camp_heal;
  std::function<void(RelicId)> on_camp_relic;
  std::function<void()> on_return_menu;
  std::function<void(int)> on_take_potion;
  std::function<void()> on_skip_potion;
};

// 战后 3 选 1 选牌奖励与灯塔营地休整二选一场景：
// 选牌模式展示 3 张候选牌的名称、费用、类型与效果，支持领牌入永久牌组或跳过；
// 营地模式提供回血或领取未拥有遗物二选一，并保留返回主菜单入口。
class RewardScene : public cocos2d::Scene {
 public:
  // 冻结跨模块入口（待成员二合入 CardFactory/Relic/UIHelper 及成员四合入
  // GameSession 后接入）。
  static RewardScene* CreateScene(GameSession* session);

  // 从单机战役状态与成员二 CardFactory / Relic 组装真实名称、费用与效果说明。
  static RewardSceneData BuildDataFromAdventure(
      const AdventureManager& adventure);

  static RewardScene* CreateWithData(const RewardSceneData& data,
                                     RewardSceneCallbacks callbacks);

  bool InitWithData(const RewardSceneData& data,
                    RewardSceneCallbacks callbacks);

 private:
  void BuildCardRewardView(const cocos2d::Size& visible_size,
                           const cocos2d::Vec2& origin);
  void BuildCampRestView(const cocos2d::Size& visible_size,
                         const cocos2d::Vec2& origin);
  void BuildPotionRewardView(const cocos2d::Size& visible_size,
                             const cocos2d::Vec2& origin);

  RewardSceneData data_;
  RewardSceneCallbacks callbacks_;
};
