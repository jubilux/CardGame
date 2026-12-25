#pragma once
#include "cocos2d.h"
class GameSession;
class MainMenuScene {
 public:
  static cocos2d::Scene* CreateScene(GameSession* session);
};
