#pragma once

#include "cocos2d.h"

class GameSession;

class CharacterSelectScene : public cocos2d::Scene {
public:
    static CharacterSelectScene* CreateScene(GameSession* session);
};
