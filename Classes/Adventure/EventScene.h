#pragma once

#include <cstddef>
#include <functional>

#include "Adventure/AdventureEvent.h"
#include "cocos2d.h"

class AdventureManager;
class GameSession;

struct EventSceneData {
  EventSnapshot event;
  int hp = 0;
  int max_hp = 0;
  std::size_t deck_size = 0;
  std::size_t relic_count = 0;
};

struct EventSceneCallbacks {
  std::function<void(std::size_t)> on_choose_option;
  std::function<void()> on_return_menu;
};

// 单机冒险随机事件场景：展示事件背景、叙事与选项（含不可选原因），
// 严格只消费锁存快照，不触发任何规则随机数。
class EventScene : public cocos2d::Scene {
 public:
  static EventScene* CreateScene(GameSession* session);
  static EventSceneData BuildDataFromAdventure(
      const AdventureManager& adventure);
  static EventScene* CreateWithData(const EventSceneData& data,
                                    EventSceneCallbacks callbacks);

  bool InitWithData(const EventSceneData& data, EventSceneCallbacks callbacks);

 private:
  EventSceneData data_;
  EventSceneCallbacks callbacks_;
};
