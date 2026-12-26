#pragma once

#include <vector>  // 动态数组，用于存储玩家快照

// 引入玩家战斗快照及玩家编号类型
#include "Common/BattleSnapshot.h"

/*
 * 回合顺序管理模块
 * 负责根据玩家编号及存活状态确定下一名行动的玩家，
 * 支持单人战斗和双人合作战斗中的回合流转。
 *
 * 使用命名空间组织回合管理函数，避免命名冲突。
 * 通过常量引用接收玩家快照，避免数据复制，
 * 同时保证查找过程中不会修改玩家的战斗状态。
 */
namespace turn_manager
{
    // 查找当前玩家之后的下一名存活玩家
    // 若本轮没有剩余的可行动玩家，则返回 0，交由敌方行动
    PlayerId NextAlivePlayer(
        const std::vector<PlayerSnapshot>& players,
        PlayerId after);

}  // namespace turn_manager