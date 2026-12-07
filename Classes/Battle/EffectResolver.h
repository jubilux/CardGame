#pragma once

#include "Common/BattleSnapshot.h"

// 阶段 0 空壳：无状态纯函数，实现见阶段 1 的 EffectResolver.cpp

namespace effect_resolver
{

	// 直接伤害：先扣护盾，溢出扣 HP；护盾与 HP 下限均为 0
	void ApplyDamage(Vitals& target, int amount);

	// 中毒结算：绕过护盾直接扣 HP（数值 = 当前层数），随后层数 -1（最低 0）
	void TickPoison(Vitals& target);

}  // namespace effect_resolver