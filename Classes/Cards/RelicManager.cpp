#include "RelicManager.h"

#include <algorithm>
#include <utility>

bool RelicManager::Add(RelicId id) {
    if (id < 1 || id > Relic::MaxRelicId() ||
        std::find(ids_.begin(), ids_.end(), id) != ids_.end()) return false;
    auto relic = Relic::Create(id);
    // Reserve before changing either sequence so allocation failure keeps them aligned.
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
