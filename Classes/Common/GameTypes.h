#pragma once

#include <array>    // 固定长度数组，用于存储药水槽位
#include <cstdint>  // 固定宽度整数类型，用于操作序列号
#include <string>   // 字符串，用于存储操作结果信息

/*
 * 游戏公共数据类型
 * 使用 using 为基础数据类型定义别名，
 * 区分不同编号的实际含义，提高代码的可读性和可维护性。
 */
using PlayerId = int;        // 玩家编号
using EnemyId = int;         // 敌人编号
using EntityId = int;        // 战斗实体编号，统一表示玩家和敌人
using CardId = int;          // 卡牌种类编号
using CardInstanceId = int;  // 卡牌实例编号，区分相同种类的不同卡牌
using RelicId = int;         // 遗物编号
using NodeId = int;          // 地图节点编号
using PotionId = int;        // 药水编号

// 药水槽位数量，使用编译期常量统一管理
namespace config
{
    constexpr int kPotionSlotCount = 3;
}

// 使用固定长度数组保存玩家持有的药水
using PotionSlots = std::array<PotionId, config::kPotionSlotCount>;

/*
 * 游戏公共枚举类型
 * 使用 enum class 定义强类型枚举，
 * 限制不同枚举类型之间的隐式转换，避免枚举成员命名冲突。
 */

 // 游戏模式
enum class GameMode
{
    SinglePlayer,    // 单人模式
    Cooperative      // 合作模式
};

// 游戏难度
enum class Difficulty
{
    Trial,           // 试玩难度
    Normal,          // 普通难度
    Hard,            // 困难难度
    Unscaled         // 不进行数值缩放，用于基础规则测试
};

// 战斗阶段
enum class BattlePhase
{
    Preparing,       // 战斗准备
    PlayerTurn,      // 玩家回合
    EnemyTurn,       // 敌人回合
    Victory,         // 战斗胜利
    Defeat           // 战斗失败
};

// 卡牌类型
enum class CardType
{
    Attack,          // 攻击牌
    Skill,           // 技能牌
    Power            // 能力牌
};

// 卡牌目标类型
enum class TargetType
{
    Self,            // 自身
    AllyOrSelf,      // 队友或自身
    SingleEnemy,     // 单个敌人
    AllEnemies,      // 全体敌人
    NoTarget         // 无需选择目标
};

// 卡牌功能标签
enum class CardTag
{
    Basic,           // 基础
    Heavy,           // 重击
    Defense,         // 防御
    Poison,          // 施毒
    PoisonConsume,   // 消耗中毒层数
    Draw,            // 抽牌
    Energy,          // 能量
    Coop,            // 合作
    Aoe              // 群体效果
};

// 敌人行动意图
enum class IntentType
{
    Attack,          // 普通攻击
    Defend,          // 防御
    PoisonAttack,    // 施毒攻击
    AoeAttack,       // 群体攻击
    BuffAttack       // 强化攻击
};

// 地图节点类型
enum class NodeType
{
    Start,           // 起始节点
    Battle,          // 战斗节点
    Camp,            // 营地节点
    Boss,            // 首领节点
    Event            // 事件节点
};

// 战斗操作结果状态码
enum class ActionCode
{
    Ok,                 // 操作成功
    NotYourTurn,        // 非当前玩家回合
    InvalidPlayer,      // 玩家无效
    CardNotInHand,      // 手牌中不存在该卡牌
    NotEnoughEnergy,    // 能量不足
    InvalidTarget,      // 目标无效
    BattleFinished,     // 战斗已经结束
    InvalidState        // 当前状态不允许该操作
};

/*
 * 战斗操作结果结构体
 * 将操作状态码与提示信息封装在同一个对象中，
 * 为战斗逻辑层和界面层提供统一的操作结果。
 */
struct ActionResult
{
    ActionCode code = ActionCode::Ok;  // 操作结果状态码
    std::string message;               // 操作结果提示信息

    // 常成员函数，查询操作是否成功
    bool IsOk() const
    {
        return code == ActionCode::Ok;
    }
};

/*
 * 出牌指令结构体
 * 将出牌操作所需的参数封装为独立对象，
 * 便于战斗管理器进行合法性检查和执行，
 * 同时便于联机模式下传递玩家操作。
 */
struct PlayCardCommand
{
    PlayerId player_id = 0;                // 出牌玩家编号
    CardInstanceId card_instance_id = 0;    // 使用的卡牌实例编号
    EntityId target_id = 0;                // 卡牌作用目标
    std::uint32_t sequence_no = 0;          // 操作序列号
};

/*
 * 药水使用指令结构体
 * 统一保存使用药水所需的玩家、槽位、药水及目标信息，
 * 将操作数据与具体执行逻辑分离。
 */
struct UsePotionCommand
{
    PlayerId player_id = 0;           // 使用药水的玩家编号
    int slot_index = -1;              // 药水槽位下标
    PotionId potion_id = 0;           // 药水编号
    EntityId target_id = 0;           // 药水作用目标
    std::uint32_t sequence_no = 0;     // 操作序列号
};