#pragma once

#include "Common/GameTypes.h"

#include <string>

class IBattleEffects;

struct PotionInfo {
    PotionId id;
    std::string name;
    TargetType target;
    std::string description;
};

class Potion {
public:
    virtual ~Potion() = default;
    virtual const PotionInfo& Info() const = 0;

    // The caller validates the use and manages the inventory.
    virtual void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const = 0;
};
