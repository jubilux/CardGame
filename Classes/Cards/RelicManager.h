#pragma once

#include "Relic.h"

#include <vector>

// 单个玩家的遗物管理器。
// 负责遗物的去重添加，并严格按照玩家获得顺序依次派发战斗生命周期钩子。
class RelicManager {
public:
    // 添加指定编号的遗物；若编号非法或玩家已拥有该遗物则返回 false。
    bool Add(RelicId id);

    // 按获得顺序触发所有遗物的战斗开始钩子。
    void OnBattleStart(IBattleEffects& fx, PlayerId owner);

    // 按获得顺序触发所有遗物的回合开始钩子。
    void OnTurnStart();

    // 按获得顺序触发所有遗物的出牌后钩子。
    void OnCardPlayed(IBattleEffects& fx, PlayerId owner, const Card& card, EntityId target);

    // 按获得顺序触发所有遗物的回合结束钩子。
    void OnTurnEnd(IBattleEffects& fx, PlayerId owner);

    // 返回已拥有遗物的编号列表（按获得顺序排列），供快照与 UI 展示使用。
    const std::vector<RelicId>& Ids() const;

private:
    std::vector<std::unique_ptr<Relic>> relics_;  // 遗物实例列表（与 ids_ 一一对应）
    std::vector<RelicId> ids_;                    // 遗物编号缓存，便于快速查重和对外只读暴露
};
