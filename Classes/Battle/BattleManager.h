#pragma once

#include"Adventure/Enemy.h"
#include"Battle/BattleLog.h"
#include"Battle/DeckPile.h"
#include"Battle/IBattleEffects.h"
#include"Cards/Character.h"
#include"Cards/RelicManager.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameConfig.h"

#include<cstddef>
#include<memory>
#include<random>
#include<vector>
// 阶段 0 空壳：只冻结公开命令入口与私有继承关系。
// 11 个 IBattleEffects 的 override 声明 + 全部实现见阶段 1 的 BattleManager.cpp。
// 注意：阶段 0 该类仍为抽象类（不可实例化），这是刻意的，防止提前误用。

class BattleManager : private IBattleEffects
{
public:
    ActionResult StartBattle(const BattleSetup& setup);
    ActionResult SubmitPlayCard(const PlayCardCommand& cmd);
    ActionResult SubmitEndTurn(PlayerId player_id);
    BattleSnapshot GetSnapshot() const;
    bool IsFinished() const;
private:
    struct Loadout
    {
        Deck deck;
        Hand hand;
        DiscardPile discard;
        std::unique_ptr<Character> role;
        RelicManager relics;
    };

    BattleSnapshot state_;
    std::vector<Loadout> gear_;
    std::vector<std::unique_ptr<Enemy>>strategies_;
    std::mt19937 rng_;
    BattleLog log_;

    void BeginRound();
    void Advance(PlayerId after);
    void EnemyTurn();
    void RefreshIntent(std::size_t index);
    void CheckOutcome();
    ActionResult CheckActor(PlayerId id)const;
    const Vitals* FindVitals(EntityId id)const;
    Vitals* FindVitals(EntityId id);

    void DealDamage(EntityId target, int amount, EntityId source)override;
    void  DealDamageAllEnemies(int amount, EntityId source)override;
    void  DealDamageAllPlayers(int amount, EntityId source)override;
    void GainBlock(EntityId target, int amount)override;
    void ApplyPoison(EntityId target, int stacks)override;
    int GetPoison(EntityId target)const override;
    void ConsumePoison(EntityId target, int stacks)override;
    int GetBlock(EntityId target)const override;
    bool IsAlive(EntityId target)const override;
    void DrawCards(PlayerId owner, int count)override;
    void GainEnergy(PlayerId owner, int amount)override;
};