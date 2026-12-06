#pragma once
#include "Common/GameTypes.h"

class IBattleEffects   
{
public:
	virtual void DealDamage(EntityId target, int amount, EntityId source) = 0;
	virtual void DealDamageAllEnemies(int amount, EntityId source) = 0;
	virtual void DealDamageAllPlayers(int amount, EntityId source) = 0;
	virtual void GainBlock(EntityId target, int amount) = 0;
	virtual void ApplyPoison(EntityId target, int stacks) = 0;
	virtual int GetPoison(EntityId target) const = 0;
	virtual void ConsumePoison(EntityId target, int stacks) = 0;
	virtual int GetBlock(EntityId target)const = 0;
	virtual bool IsAlive(EntityId target) const = 0;
	virtual void DrawCards(PlayerId owner, int count) = 0;
	virtual void GainEnergy(PlayerId owner, int amount) = 0;
	virtual~IBattleEffects() = default;
};