#pragma once

#include <string>
#include <vector>

#include "cocos2d.h"

// 阶段 0 空壳：可折叠侧边战斗日志面板，实现见阶段 2 的 BattleLogPanel.cpp

class BattleLogPanel : public cocos2d::Node
{
public:
    void Refresh(const std::vector<std::string>& lines);
    void ToggleCollapsed();
};