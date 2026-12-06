#pragma once

#include <vector>

#include "Common/GameTypes.h"

namespace reward_manager {

// 基于冒险种子与节点编号，确定性地生成 3 张互不重复的战后候选牌。
std::vector<CardId> GetCardOffers(unsigned seed, NodeId node_id);

// 校验所选牌属于本次候选列表后加入永久牌组；非法选择返回 false 且无副作用。
bool TakeCard(CardId chosen, const std::vector<CardId>& offers,
              std::vector<CardId>& permanent_deck);

// 返回灯塔营地可供领取的未拥有遗物列表（从 {3, 4} 中过滤已拥有项）。
std::vector<RelicId> GetAvailableCampRelics(
    const std::vector<RelicId>& owned_relics);

}  // namespace reward_manager
