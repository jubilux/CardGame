#pragma once

#include "Common/GameTypes.h"

#include <memory>
#include <string>
#include <vector>

class IBattleEffects;

struct CardInfo {
    CardId id = 0;
    std::string name;
    int cost = 0;
    CardType type = CardType::Attack;
    TargetType target = TargetType::SingleEnemy;
    std::vector<CardTag> tags;
    std::string description;
};

class Card {
public:
    const CardInfo& Info() const;
    bool HasTag(CardTag tag) const;
    // BattleManager has already validated the target and paid the cost.
    virtual void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const = 0;
    virtual std::unique_ptr<Card> Clone() const = 0;
    virtual ~Card() = default;

protected:
    explicit Card(CardInfo info);

private:
    CardInfo info_;
};
