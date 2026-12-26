#pragma once

#include "GameTypes.h"  // 游戏公共数据类型、枚举及编号
#include <vector>       // 动态数组，用于存储玩家、敌人及卡牌等数据

/*
 * 战斗状态快照
 * 使用结构体保存当前战斗中的各项状态数据，
 * 为战斗逻辑、界面刷新和联机同步提供统一的数据结构。
 *
 * 快照不依赖 Cocos2d-x 的图形组件，
 * 使战斗数据与界面表现相互分离。
 */

 /*
  * 卡牌快照结构体
  * 保存卡牌的种类编号和实例编号，
  * 用于区分牌组中属于相同种类的不同卡牌。
  */
struct CardSnapshot
{
    CardInstanceId instance_id = 0;  // 卡牌实例编号
    CardId card_id = 0;              // 卡牌种类编号
};

/*
 * 战斗实体基础属性结构体
 * 提取玩家和敌人共有的生命值、护盾以及中毒属性。
 *
 * 作为 PlayerSnapshot 和 EnemySnapshot 的基类，
 * 通过继承实现公共属性的复用，减少重复定义。
 */
struct Vitals
{
    int hp = 0;       // 当前生命值
    int max_hp = 0;   // 最大生命值
    int block = 0;    // 当前护盾值
    int poison = 0;   // 当前中毒层数
};

/*
 * 敌人行动打断进度结构体
 * 保存打断敌人当前行动所需的伤害阈值及累计进度，
 * 并将打断条件判断和进度更新封装在结构体内部。
 *
 * 打断进度随当前回合的敌人意图创建和重置，
 * 阈值为零时表示该行动不可被打断。
 */
struct InterruptGauge
{
    int threshold = 0;  // 打断所需的伤害阈值
    int progress = 0;   // 当前累计的打断进度

    // 判断当前行动是否已被打断
    bool IsBroken() const
    {
        return threshold > 0 && progress >= threshold;
    }

    // 累计有效伤害，保证进度不超过打断阈值
    void AddDamage(int damage)
    {
        if (damage > 0 && progress < threshold)
        {
            const int remaining = threshold - progress;
            progress += (damage < remaining ? damage : remaining);
        }
    }
};

/*
 * 敌人行动意图快照
 * 保存敌人当前回合准备执行的行动及相关参数，
 * 用于敌人意图展示和行动结算。
 *
 * 通过组合方式包含打断进度对象，
 * 将打断机制与具体的敌人行动关联起来。
 */
struct IntentSnapshot
{
    // 基础行动信息
    IntentType type = IntentType::Attack;  // 行动类型
    int value = 0;                         // 主要效果数值
    int secondary_value = 0;               // 附加效果数值，如施毒层数

    // 0 表示群体或自身，1、2 表示对应的玩家
    PlayerId target_player_id = 0;

    std::string description;  // 行动意图描述
    InterruptGauge interrupt; // 当前行动的打断进度

    // 回合开始时获得的护盾及护盾反伤效果
    int opening_block = 0;
    int reflect_damage = 0;

    // 按照敌人实体编号记录本次行动的牺牲对象
    std::vector<EnemyId> sacrifices;

    bool skip_action = false;  // 是否跳过当前行动
    std::string warning;       // 特殊行动警告信息
};

/*
 * 玩家状态快照
 * 公有继承 Vitals，复用生命值、护盾和中毒等基础属性。
 *
 * 在基础属性上扩展玩家特有的能量、手牌、
 * 牌堆数量、遗物及药水等信息。
 * 通过组合方式管理玩家持有的卡牌和道具数据。
 */
struct PlayerSnapshot : Vitals
{
    PlayerId id = 0;          // 玩家编号
    int character_id = 0;    // 所选角色编号
    int energy = 0;          // 当前剩余能量
    int draw_count = 0;      // 抽牌堆剩余数量
    int discard_count = 0;   // 弃牌堆卡牌数量

    std::vector<CardSnapshot> hand;  // 当前手牌
    std::vector<RelicId> relics;     // 玩家持有的遗物
    PotionSlots potions{};           // 玩家药水槽位
};

/*
 * 敌人状态快照
 * 公有继承 Vitals，复用战斗实体的公共属性。
 *
 * 包含敌人种类、狂暴状态和当前行动意图，
 * 通过组合方式将敌人与对应的行动意图关联。
 */
struct EnemySnapshot : Vitals
{
    EnemyId id = 0;         // 敌人实体编号
    int kind = 0;           // 敌人种类编号
    bool enraged = false;   // 首领是否已触发半血狂暴，防止重复触发

    IntentSnapshot intent;  // 当前回合的行动意图
};

/*
 * 战斗整体状态快照
 * 保存当前回合、战斗阶段、行动玩家及随机种子等信息。
 *
 * 通过组合方式统一管理玩家快照、敌人快照和战斗日志，
 * 为界面显示、战斗状态查询及联机同步提供数据。
 */
struct BattleSnapshot
{
    int round = 0;                              // 当前回合数
    BattlePhase phase = BattlePhase::Preparing; // 当前战斗阶段
    PlayerId active_player_id = 0;              // 当前行动玩家编号
    unsigned seed = 0;                          // 战斗随机种子

    std::vector<PlayerSnapshot> players;  // 所有玩家状态
    std::vector<EnemySnapshot> enemies;   // 所有敌人状态
    std::vector<std::string> log;         // 战斗日志

    // 查询战斗是否已经结束
    bool IsFinished() const;
};