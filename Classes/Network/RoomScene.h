#pragma once
#include "cocos2d.h"
class GameSession;
class RoomScene {
 public:
  static cocos2d::Scene* CreateScene(GameSession* session);
};
