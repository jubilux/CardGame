#pragma once

#include <functional>

#include "cocos2d.h"

#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"

// 阶段 0 空壳：顶部 HUD（回合数 / 当前行动方 / P1·P2 状态 / 菜单·重开）
// 实现见阶段 2 的 BattleHUDLayer.cpp

class BattleHUDLayer : public cocos2d::Layer
{
public:
    void Refresh(const BattleSnapshot& snapshot, PlayerId local_player_id);

    void SetCallbacks(std::function<void()> on_end_turn,
        std::function<void()> on_menu,
        std::function<void()> on_restart);
};