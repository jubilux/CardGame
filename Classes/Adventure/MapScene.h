#pragma once

#include <cstddef>
#include <functional>
#include <string>

#include "Adventure/MapManager.h"
#include "Common/GameTypes.h"
#include "cocos2d.h"

class AdventureManager;
class GameSession;

// 分支地图界面只读展示数据（与 GameSession 解耦，便于独立测试与复用）。
struct MapSceneData {
  const MapManager* route = nullptr;
  int hp = 0;
  int max_hp = 0;
  std::size_t deck_size = 0;
  std::size_t relic_count = 0;
  unsigned seed = 0;
  std::string hero_name;
  std::string difficulty_name;
  Difficulty difficulty = Difficulty::Trial;
  int camp_heal_amount = 12;
};

// 分支地图界面交互回调集合。
struct MapSceneCallbacks {
  std::function<void(NodeId)> on_enter_node;
  std::function<void()> on_restart;
  std::function<void()> on_return_menu;
};

// 单机冒险第 1 章《雾港》分支地图场景：
// 绘制 8 节点有向分支连线、当前位置黄色标记、可进入节点绿色呼吸缩放动画，
// 并提供顶部角色状态栏及返回主菜单/重新开始入口。
class MapScene : public cocos2d::Scene {
 public:
  // 冻结跨模块入口（待成员四合入 GameSession 与成员二合入 UIHelper 后接入）。
  static MapScene* CreateScene(GameSession* session);

  // 从单机战役状态与成员二角色工厂组装地图展示数据。
  static MapSceneData BuildDataFromAdventure(const AdventureManager& adventure);

  // 独立数据/回调驱动入口（零跨成员实现依赖，可直接验证界面渲染）。
  static MapScene* CreateWithData(const MapSceneData& data,
                                  MapSceneCallbacks callbacks);

  bool InitWithData(const MapSceneData& data, MapSceneCallbacks callbacks);

 private:
  void BuildHeaderBar(const cocos2d::Size& visible_size,
                      const cocos2d::Vec2& origin);
  void BuildMapBoard(const cocos2d::Size& visible_size,
                     const cocos2d::Vec2& origin);
  void BuildLegendBar(const cocos2d::Size& visible_size,
                      const cocos2d::Vec2& origin);

  MapSceneData data_;
  MapSceneCallbacks callbacks_;
};
