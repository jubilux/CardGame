#pragma once

#include "Common/GameTypes.h"

#include <memory>
#include <vector>

class Card;
class IBattleEffects;

class Character {
public:
    virtual int Id() const = 0;
    virtual const char* Name() const = 0;
    virtual const char* PassiveDescription() const = 0;
    virtual int MaxHp() const = 0;
    virtual int MaxRetainedBlock() const { return 0; }
    virtual std::vector<CardId> StarterDeck() const = 0;
    virtual void OnCardPlayed(IBattleEffects& fx, PlayerId owner,
                              const Card& card, EntityId target) = 0;
    static std::unique_ptr<Character> Create(int id);
    virtual ~Character() = default;
};
