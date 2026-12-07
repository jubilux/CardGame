#pragma once

#include "cocos2d.h"

#include "Common/BattleSnapshot.h"

class GameSession;  // 前向声明：不反向依赖 Network/

// 阶段 0 空壳：1280x720 分区战斗主场景，实现见阶段 2 的 BattleScene.cpp

class BattleScene : public cocos2d::Scene
{
public:
    static BattleScene* CreateScene(GameSession* session);

    // 单向数据流：读取快照后局部刷新各子视图，不暴露可变内部容器
    void RefreshFromSnapshot();
};