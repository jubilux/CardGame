#include "RelicManager.h"

#include <algorithm>
#include <utility>

bool RelicManager::Add(RelicId id) {
    // 拒绝越界编号以及玩家已拥有的重复遗物
    if (id < 1 || id > Relic::MaxRelicId() ||
        std::find(ids_.begin(), ids_.end(), id) != ids_.end()) return false;
    auto relic = Relic::Create(id);
    // 先预留 ids_ 容量，确保任一步骤内存分配失败时两个容器仍保持一致
    ids_.reserve(ids_.size() + 1);
    relics_.push_back(std::move(relic));
    ids_.push_back(id);
    return true;
}

void RelicManager::OnBattleStart(IBattleEffects& fx, PlayerId owner) {
    for (const auto& relic : relics_) relic->OnBattleStart(fx, owner);
}

void RelicManager::OnTurnStart() {
    for (const auto& relic : relics_) relic->OnTurnStart();
}

void RelicManager::OnCardPlayed(IBattleEffects& fx, PlayerId owner,
                                const Card& card, EntityId target) {
    for (const auto& relic : relics_) relic->OnCardPlayed(fx, owner, card, target);
}

void RelicManager::OnTurnEnd(IBattleEffects& fx, PlayerId owner) {
    for (const auto& relic : relics_) relic->OnTurnEnd(fx, owner);
}

const std::vector<RelicId>& RelicManager::Ids() const {
    return ids_;
}
