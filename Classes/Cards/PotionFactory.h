#pragma once

#include "Potion.h"

#include <memory>
#include <vector>

// 药水工厂与配置目录查询接口。
namespace potion_factory {

// 检查指定药水编号是否有效。
bool Exists(PotionId id);

// 根据药水编号创建药水实例；若为空槽位（0）或未知编号则返回 nullptr。
std::unique_ptr<Potion> Create(PotionId id);

// 返回全部药水的静态配置目录。
// 以内联形式提供，使 UI 层可直接读取名称与描述，无需耦合具体效果实现。
inline const std::vector<PotionInfo>& AllSpecs() {
    static const std::vector<PotionInfo> specs = {
        {1, "钢铁药剂", TargetType::Self, "战斗中使用：获得 12 点护盾"},
        {2, "剧毒药剂", TargetType::SingleEnemy, "战斗中使用：对单体敌人施加 5 层中毒"},
        {3, "能量药剂", TargetType::Self, "战斗中使用：本回合获得 2 点能量"},
    };
    return specs;
}

}  // namespace potion_factory
