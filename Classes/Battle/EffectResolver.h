#pragma once

// 引入战斗快照，使用其中定义的 Vitals 结构体
#include "Common/BattleSnapshot.h"

/*
 * 战斗效果结算模块
 * 负责直接伤害和中毒效果的数值计算，
 * 供玩家和敌人共用，避免重复编写结算逻辑。
 *
 * 使用命名空间统一管理相关函数，避免命名冲突。
 * 由于结算过程不需要保存独立的对象状态，
 * 因此不需要定义类或创建对象。
 * 通过引用传递目标的战斗属性，直接修改原始数据。
 */
namespace effect_resolver
{
    // 直接伤害结算：优先扣除护盾，剩余伤害扣除生命值
    void ApplyDamage(Vitals& target, int amount);

    // 中毒结算：无视护盾，按中毒层数扣除生命值，随后减少一层
    void TickPoison(Vitals& target);

}  // namespace effect_resolver