#pragma once

#include <vector>

#include "Common/BattleSnapshot.h"

// 阶段 0 空壳：双人回合流转，实现见阶段 1 的 TurnManager.cpp

namespace turn_manager
{

	// 返回 after 之后下一个存活玩家的 PlayerId；无人存活返回 0
	PlayerId NextAlivePlayer(const std::vector<PlayerSnapshot>& players, PlayerId after);

}  // namespace turn_manager