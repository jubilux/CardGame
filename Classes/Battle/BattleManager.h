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
#include <optional>
#include<vector>

// 战斗事件类型
enum class BattleEventType
{
    CardPlayed,         // 打出卡牌
    Damage,             // 实际生命伤害
    BlockAbsorbed,      // 护盾抵消伤害
    GainBlock,          // 获得护盾
    ApplyPoison,        // 施加中毒
    PoisonDamage,       // 中毒伤害
    ConsumePoison,      // 消耗中毒
    DrawCard,           // 抽牌
    DiscardCard,        // 弃牌
    GainEnergy,         // 获得能量
    EnemyAction,        // 敌人行动
    EntityDeath,        // 角色或敌人死亡
    BossEnrage,         // 首领狂暴
    PlayerTurnStart,    // 玩家回合开始
    PlayerTurnEnd,      // 玩家回合结束
    EnemyTurnStart,     // 敌方回合开始
    Victory,            // 战斗胜利
    Defeat              // 战斗失败
};

// 单次战斗事件
struct BattleEvent
{
    BattleEventType type = BattleEventType::Damage;

    EntityId source_id = 0;

    EntityId target_id = 0;

    int value = 0;

    CardId card_id = 0;
};

class BattleManager : private IBattleEffects
{
public:
    ActionResult StartBattle(const BattleSetup& setup);
    ActionResult SubmitPlayCard(const PlayCardCommand& cmd);
    ActionResult SubmitUsePotion(const UsePotionCommand& cmd);
    ActionResult SubmitDiscardPotion(PlayerId player, int slot_index, PotionId expected);
    ActionResult SubmitEndTurn(PlayerId player_id);
    BattleSnapshot GetSnapshot() const;
    std::optional<std::vector<CardId>> GetPileCards(
        PlayerId id, PileType type) const
    {
        // StartBattle 保证单机恰有一名玩家，合作模式恰有两名。
        if (gear_.size() != 1 || !CheckActor(id).IsOk() || !IsAlive(id))
            return std::nullopt;
        const auto& gear = gear_.front();
        if (type == PileType::Draw) return gear.deck.GetDisplayCards();
        if (type == PileType::Discard) return gear.discard.GetDisplayCards();
        return std::nullopt;
    }
    bool IsFinished() const;
    // 取出当前已经产生的全部战斗事件
    std::vector<BattleEvent> TakeEvents();
private:
    // 尚未被界面取走的战斗事件
    std::vector<BattleEvent> events_;

    // 记录战斗事件
    void EmitEvent(
        BattleEventType type,
        EntityId source = 0,
        EntityId target = 0,
        int value = 0,
        CardId card_id = 0);

    // 处理具有事件记录的中毒结算
    void TickPoisonWithEvent(
        EntityId id,
        Vitals& target);
    struct Loadout
    {
        Deck deck;
        Hand hand;
        DiscardPile discard;
        std::unique_ptr<Character> role;
        RelicManager relics;
    };

    BattleSnapshot state_;
    ActionResult CheckPotionSlot(PlayerId player, int index, PotionId expected) const;
    GameMode mode_ = GameMode::SinglePlayer;
    Difficulty difficulty_ = Difficulty::Trial;
    std::vector<Loadout> gear_;
    std::vector<std::unique_ptr<Enemy>>strategies_;
    std::mt19937 rng_;
    BattleLog log_;

    void BeginRound();
    void ApplyDifficultyToIntent(int enemy_kind, IntentSnapshot& intent) const;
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
