#pragma once

#include <cstddef>
#include <functional>
#include <string>

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

class AdventureManager;
class GameSession;

struct ResultSceneData {
  bool victory = false;
  bool is_coop = false;
  int final_round = 0;
  int remaining_hp = 0;
  int max_hp = 0;
  std::size_t final_deck_size = 0;
  unsigned seed = 0;
  std::string final_node_title;
};

struct ResultSceneCallbacks {
  std::function<void()> on_restart;
  std::function<void()> on_return_menu;
};

// 单机冒险与双人局域网合作通用胜负结算场景：
// 展示胜负结果、最终关卡/回合、剩余生命、永久牌组规模与复盘随机种子，
// 胜利时播放烟花粒子与胜利音效，并提供重新开始与返回主菜单按钮。
class ResultScene : public cocos2d::Scene {
 public:
  // 冻结跨模块入口（待成员四合入 GameSession 后接入）。
  static ResultScene* CreateScene(GameSession* session);

  // 从单机战役状态或联机终局快照组装结算数据。
  static ResultSceneData BuildDataFromAdventure(
      const AdventureManager& adventure);
  static ResultSceneData BuildDataFromCoopSnapshot(
      const BattleSnapshot& snapshot);

  static ResultScene* CreateWithData(const ResultSceneData& data,
                                     ResultSceneCallbacks callbacks);

  bool InitWithData(const ResultSceneData& data,
                    ResultSceneCallbacks callbacks);

 private:
  ResultSceneData data_;
  ResultSceneCallbacks callbacks_;
};
