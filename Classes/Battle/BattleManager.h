#pragma once

#include "Common/BattleSnapshot.h"
#include "Common/GameConfig.h"
#include "Common/GameTypes.h"
#include "IBattleEffects.h"

// 阶段 0 空壳：只冻结公开命令入口与私有继承关系。
// 11 个 IBattleEffects 的 override 声明 + 全部实现见阶段 1 的 BattleManager.cpp。
// 注意：阶段 0 该类仍为抽象类（不可实例化），这是刻意的，防止提前误用。

class BattleManager : private IBattleEffects
{
public:
    ActionResult StartBattle(const BattleSetup& setup);
    ActionResult SubmitPlayCard(const PlayCardCommand& cmd);
    ActionResult SubmitEndTurn(PlayerId player_id);
    BattleSnapshot GetSnapshot() const;
    bool IsFinished() const;
};