#pragma once

#include "Potion.h"

#include <memory>
#include <vector>

namespace potion_factory {

bool Exists(PotionId id);
// Returns nullptr for an empty slot or an unknown ID.
std::unique_ptr<Potion> Create(PotionId id);
// UI callers can read the catalog independently of the effect implementation.
inline const std::vector<PotionInfo>& AllSpecs() {
    static const std::vector<PotionInfo> specs = {
        {1, "钢铁药剂", TargetType::Self, "战斗中使用：获得 12 点护盾"},
        {2, "剧毒药剂", TargetType::SingleEnemy, "战斗中使用：对单体敌人施加 5 层中毒"},
        {3, "能量药剂", TargetType::Self, "战斗中使用：本回合获得 2 点能量"},
    };
    return specs;
}

}  // namespace potion_factory
