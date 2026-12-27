#pragma once

#include "Common/GameTypes.h"

#include <memory>
#include <string>

class Card;
class IBattleEffects;

// 遗物抽象基类。
// 提供战斗各关键节点的默认空钩子，具体遗物按需覆写对应的触发时机。
class Relic {
public:
    // 遗物唯一编号。
    virtual RelicId Id() const = 0;

    // 遗物中文名称。
    virtual std::string Name() const = 0;

    // 遗物效果描述文本。
    virtual std::string Description() const = 0;

    // 战斗开始时触发（仅整场战斗首轮调用一次）。
    virtual void OnBattleStart(IBattleEffects&, PlayerId) {}

    // 玩家回合开始时触发（可用于重置每回合计数状态）。
    virtual void OnTurnStart() {}

    // 玩家成功打出一张卡牌后触发。
    virtual void OnCardPlayed(IBattleEffects&, PlayerId, const Card&, EntityId) {}

    // 玩家回合结束时触发。
    virtual void OnTurnEnd(IBattleEffects&, PlayerId) {}

    // 根据遗物编号创建对应遗物实例；未知编号将抛出 std::invalid_argument。
    static std::unique_ptr<Relic> Create(RelicId id);

    // 返回当前已实现遗物的最大编号。
    static RelicId MaxRelicId();

    virtual ~Relic() = default;
};
