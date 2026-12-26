#pragma once

#include "Adventure/Enemy.h"         // 敌人行为与意图决策
#include "Battle/BattleLog.h"        // 战斗日志管理
#include "Battle/DeckPile.h"         // 抽牌堆、手牌与弃牌堆管理
#include "Battle/IBattleEffects.h"   // 战斗效果抽象接口
#include "Cards/Character.h"         // 角色属性及专属被动
#include "Cards/RelicManager.h"      // 遗物管理与效果触发
#include "Common/BattleSnapshot.h"   // 战斗状态快照
#include "Common/GameConfig.h"       // 游戏配置及战斗初始化参数

#include <cstddef>   // 提供 std::size_t
#include <memory>    // 智能指针与对象生命周期管理
#include <random>    // 随机数生成及洗牌
#include <optional>  // 表示可能不存在的返回结果
#include <vector>    // 动态数组，存储玩家、敌人及战斗事件

/*
 * 战斗事件类型
 *
 * 使用强类型枚举区分战斗过程中产生的各类事件，
 * 为战斗动画、状态更新及日志记录提供依据。
 */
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

/*
 * 战斗事件结构体
 *
 * 记录战斗过程中产生的事件及其相关数据，
 * 用于向界面层传递实际发生的战斗行为，
 * 使战斗逻辑与动画表现相互独立。
 */
struct BattleEvent
{
    // 事件类型
    BattleEventType type = BattleEventType::Damage;

    // 事件来源实体编号
    EntityId source_id = 0;

    // 事件目标实体编号
    EntityId target_id = 0;

    // 事件对应的数值，如伤害量、护盾值或中毒层数
    int value = 0;

    // 与事件相关的卡牌编号
    CardId card_id = 0;
};

/*
 * 战斗管理类
 *
 * 负责战斗初始化、玩家操作校验、回合推进、卡牌效果结算、
 * 敌人行动、战斗事件记录及胜负判定。
 *
 * 私有继承 IBattleEffects，实现统一的战斗效果接口，
 * 供卡牌、角色、遗物和敌人在结算过程中调用，
 * 同时限制外部直接修改战斗状态。
 *
 * 通过组合管理牌堆、角色、遗物及战斗日志等对象，
 * 利用智能指针管理不同派生类对象的生命周期，
 * 通过虚函数实现不同角色与敌人行为的多态调用。
 *
 * 对外提供战斗操作接口、状态快照及事件列表，
 * 不直接依赖 Cocos2d-x 的界面组件。
 */
class BattleManager : private IBattleEffects
{
public:
    // 根据战斗配置初始化玩家、敌人、牌组及遗物
    ActionResult StartBattle(const BattleSetup& setup);

    // 提交出牌指令，校验通过后执行卡牌效果
    ActionResult SubmitPlayCard(const PlayCardCommand& cmd);

    // 提交药剂使用指令
    ActionResult SubmitUsePotion(const UsePotionCommand& cmd);

    // 提交药剂丢弃指令，校验槽位及药剂编号
    ActionResult SubmitDiscardPotion(
        PlayerId player,
        int slot_index,
        PotionId expected);

    // 结束指定玩家的回合并推进战斗流程
    ActionResult SubmitEndTurn(PlayerId player_id);

    // 获取当前战斗状态的快照副本
    BattleSnapshot GetSnapshot() const;

    // 查询指定玩家的牌堆内容
    // 使用 optional 区分查询失败与牌堆为空两种情况
    std::optional<std::vector<CardId>> GetPileCards(
        PlayerId id, PileType type) const
    {
        // 仅允许单机模式下当前存活的行动玩家查看牌堆
        if (gear_.size() != 1 ||
            !CheckActor(id).IsOk() ||
            !IsAlive(id))
        {
            return std::nullopt;
        }

        const auto& gear = gear_.front();

        // 返回用于界面展示的卡牌编号列表
        if (type == PileType::Draw)
            return gear.deck.GetDisplayCards();

        if (type == PileType::Discard)
            return gear.discard.GetDisplayCards();

        return std::nullopt;
    }

    // 判断当前战斗是否已经结束
    bool IsFinished() const;

    // 取出尚未处理的战斗事件，供界面层播放对应动画
    std::vector<BattleEvent> TakeEvents();

private:
    // 按发生顺序保存尚未被界面层取出的战斗事件
    std::vector<BattleEvent> events_;

    // 记录战斗事件及其相关参数
    void EmitEvent(
        BattleEventType type,
        EntityId source = 0,
        EntityId target = 0,
        int value = 0,
        CardId card_id = 0);

    // 结算中毒伤害并记录对应的战斗事件
    void TickPoisonWithEvent(
        EntityId id,
        Vitals& target);

    /*
     * 玩家战斗资源结构体
     *
     * 作为 BattleManager 的私有嵌套结构体，
     * 将每名玩家独立持有的牌堆、角色及遗物组合管理，
     * 保证双人合作模式下双方的战斗资源相互独立。
     */
    struct Loadout
    {
        Deck deck;                         // 抽牌堆
        Hand hand;                         // 当前手牌
        DiscardPile discard;               // 弃牌堆

        // 独占式智能指针，管理具体角色派生类对象
        std::unique_ptr<Character> role;

        // 管理玩家持有的遗物及其触发顺序
        RelicManager relics;
    };

    // 当前战斗状态，包括回合、玩家及敌人信息
    BattleSnapshot state_;

    // 校验药剂槽位、药剂编号及玩家操作权限
    ActionResult CheckPotionSlot(
        PlayerId player,
        int index,
        PotionId expected) const;

    // 当前游戏模式，默认为单人模式
    GameMode mode_ = GameMode::SinglePlayer;

    // 当前战斗难度，默认为试玩难度
    Difficulty difficulty_ = Difficulty::Trial;

    // 各玩家独立的战斗资源
    std::vector<Loadout> gear_;

    // 通过基类智能指针统一管理不同类型的敌人行为对象
    std::vector<std::unique_ptr<Enemy>> strategies_;

    // 随机数生成器，用于牌组洗牌及随机序列复现
    std::mt19937 rng_;

    // 战斗日志管理对象
    BattleLog log_;

    // 开始新一轮战斗
    void BeginRound();

    // 根据游戏难度调整敌人意图中的数值
    void ApplyDifficultyToIntent(
        int enemy_kind,
        IntentSnapshot& intent) const;

    // 推进行动顺序，跳过已经阵亡的玩家
    void Advance(PlayerId after);

    // 处理敌方回合及敌人行动
    void EnemyTurn();

    // 根据当前战斗状态刷新指定敌人的行动意图
    void RefreshIntent(std::size_t index);

    // 检查战斗胜负条件
    void CheckOutcome();

    // 校验玩家身份、战斗阶段及当前行动权限
    ActionResult CheckActor(PlayerId id) const;

    // 利用成员函数重载分别提供只读和可修改的实体属性访问
    const Vitals* FindVitals(EntityId id) const;
    Vitals* FindVitals(EntityId id);

    /*
     * IBattleEffects 抽象接口的具体实现
     *
     * 通过 override 重写基类虚函数，统一处理战斗效果。
     * 卡牌、角色、遗物和敌人通过抽象接口发起效果请求，
     * 无需了解 BattleManager 内部的数据存储方式。
     */

     // 单体伤害结算
    void DealDamage(
        EntityId target,
        int amount,
        EntityId source) override;

    // 对所有存活敌人造成伤害
    void DealDamageAllEnemies(
        int amount,
        EntityId source) override;

    // 对所有存活玩家造成伤害
    void DealDamageAllPlayers(
        int amount,
        EntityId source) override;

    // 为指定目标增加护盾
    void GainBlock(
        EntityId target,
        int amount) override;

    // 为指定目标叠加中毒层数
    void ApplyPoison(
        EntityId target,
        int stacks) override;

    // 查询目标当前的中毒层数
    int GetPoison(EntityId target) const override;

    // 消耗目标已有的中毒层数
    void ConsumePoison(
        EntityId target,
        int stacks) override;

    // 查询目标当前的护盾值
    int GetBlock(EntityId target) const override;

    // 判断指定实体是否存活
    bool IsAlive(EntityId target) const override;

    // 为指定玩家抽取卡牌
    void DrawCards(
        PlayerId owner,
        int count) override;

    // 为指定玩家增加能量
    void GainEnergy(
        PlayerId owner,
        int amount) override;
};