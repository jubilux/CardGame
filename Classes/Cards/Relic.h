#pragma once

#include "Common/GameTypes.h"

#include <memory>
#include <string>

class Card;
class IBattleEffects;

class Relic {
public:
    virtual RelicId Id() const = 0;
    virtual std::string Name() const = 0;
    virtual std::string Description() const = 0;
    virtual void OnBattleStart(IBattleEffects&, PlayerId) {}
    virtual void OnTurnStart() {}
    virtual void OnCardPlayed(IBattleEffects&, PlayerId, const Card&, EntityId) {}
    virtual void OnTurnEnd(IBattleEffects&, PlayerId) {}
    static std::unique_ptr<Relic> Create(RelicId id);
    static RelicId MaxRelicId();
    virtual ~Relic() = default;
};
