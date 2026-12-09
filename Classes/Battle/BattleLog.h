#pragma once

#include <string>
#include <vector>

#include "Common/GameConfig.h"  // config::kMaxLogLines = 64

// 阶段 0 空壳：环形保留最近 64 条，实现见阶段 1 的 BattleLog.cpp

class BattleLog
{
public:
    void Add(std::string event);
    const std::vector<std::string>& View() const;
    void Clear();
private:
    std::vector<std::string> events_;
};