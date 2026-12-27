#pragma once

#include "Common/GameTypes.h"

#include <string>

class IBattleEffects;

// 药水静态配置信息，供规则判定与药水栏 UI 展示使用。
struct PotionInfo {
    PotionId id;              // 药水编号（0 通常表示空槽位）
    std::string name;         // 药水名称
    TargetType target;        // 使用时的目标类型
    std::string description;  // 效果说明文本
};

// 药水抽象基类。
// 与卡牌类似，通过 IBattleEffects 提交具体战斗效果，不直接持有战斗状态。
class Potion {
public:
    virtual ~Potion() = default;

    // 返回药水的静态配置信息。
    virtual const PotionInfo& Info() const = 0;

    // 结算药水效果；调用方负责校验使用条件、目标合法性及扣减药水槽库存。
    virtual void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const = 0;
};
