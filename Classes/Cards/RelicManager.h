#pragma once

#include "Relic.h"

#include <vector>

// Each player owns a manager. Both vectors follow acquisition order.
class RelicManager {
public:
    bool Add(RelicId id);
    void OnBattleStart(IBattleEffects& fx, PlayerId owner);
    void OnTurnStart();
    void OnCardPlayed(IBattleEffects& fx, PlayerId owner, const Card& card, EntityId target);
    void OnTurnEnd(IBattleEffects& fx, PlayerId owner);
    const std::vector<RelicId>& Ids() const;

private:
    std::vector<std::unique_ptr<Relic>> relics_;
    std::vector<RelicId> ids_;
};
