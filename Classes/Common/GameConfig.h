#pragma once

#include "GameTypes.h"  // 游戏公共数据类型及枚举
#include <algorithm>    // 提供 max、clamp 等数值处理函数
#include <array>        // 固定长度数组，用于存储难度配置表
#include <cstddef>      // 提供 std::size_t 类型
#include <vector>       // 动态数组，用于存储牌组及参战对象
#include <string>       // 字符串，用于存储地图节点名称

/*
 * 游戏公共配置
 * 使用命名空间集中管理基础游戏参数和网络端口，
 * 通过 constexpr 定义编译期常量，避免重复定义数值。
 */
namespace config
{
    constexpr int kDefaultEnergy = 3;          // 默认能量
    constexpr int kDefaultDrawCount = 5;       // 默认抽牌数量
    constexpr int kMaxLogLines = 64;           // 战斗日志最大行数
    constexpr unsigned short kTcpPort = 27940; // TCP 通信端口
    constexpr unsigned short kUdpDiscoveryPort = 27941; // UDP 房间发现端口
}

/*
 * 敌人层级枚举
 * 根据敌人的层级分别设置难度倍率，
 * 避免在各个敌人类中重复编写难度调整逻辑。
 */
enum class EnemyTier
{
    Mob,      // 普通敌人
    Elite,    // 精英敌人
    Boss,     // 首领
};

/*
 * 敌人数值倍率结构体
 * 统一保存生命值、伤害和护盾的百分比倍率，
 * 以 100 表示保持原始数值不变。
 */
struct TierScale
{
    int hp_percent = 100;      // 生命值倍率
    int damage_percent = 100;  // 伤害倍率
    int block_percent = 100;   // 护盾倍率
};

/*
 * 游戏难度配置结构体
 * 保存不同难度下的敌人属性倍率、打断阈值、
 * 联机生命值倍率及营地恢复量。
 *
 * 通过组合方式分别管理普通敌人、精英敌人和首领的属性，
 * 将难度参数与具体战斗逻辑分离，便于统一调整游戏平衡。
 */
struct DifficultyProfile
{
    // 难度基本信息
    Difficulty level = Difficulty::Trial;
    const char* name = "试玩";
    const char* summary = "轻松体验完整冒险，适合新手与演示";

    // 不同敌人层级的属性倍率
    TierScale mob{ 100, 100, 100 };
    TierScale elite{ 100, 100, 100 };
    TierScale boss{ 100, 100, 100 };

    int elite_interrupt_percent = 100; // 精英敌人打断阈值倍率
    int coop_enemy_hp_percent = 100;   // 合作模式敌人生命值倍率
    int camp_heal_amount = 12;         // 营地生命恢复量

    // 根据敌人层级返回对应的属性倍率，使用常量引用避免复制
    constexpr const TierScale& ScaleFor(EnemyTier tier) const
    {
        switch (tier)
        {
            case EnemyTier::Boss:
                return boss;

            case EnemyTier::Elite:
                return elite;

            case EnemyTier::Mob:
            default:
                return mob;
        }
    }
};

/*
 * 难度配置管理模块
 * 使用固定长度数组集中保存各难度的配置参数，
 * 并提供难度查询及属性缩放功能。
 *
 * 采用数据驱动的设计方式，调整游戏难度时
 * 只需修改对应的配置参数，无需修改敌人的行为逻辑。
 */
namespace difficulty_config
{
    // 难度配置表，各层级倍率依次为生命值、伤害、护盾
    constexpr std::array<DifficultyProfile, 3> kProfiles = { {

            // 试玩难度
            { Difficulty::Trial, "试玩", "轻松体验完整冒险，适合新手与演示",
             { 95, 95, 100 },{ 120, 115, 110 },{ 175, 170, 145 }, 115, 145, 12 },

             // 普通难度
             { Difficulty::Normal, "普通", "标准尖塔难度，精英与首领极具压迫感",
              { 110, 110, 115 },{ 135, 130, 125 },{ 202, 192, 160 }, 125, 165, 10 },

              // 困难难度
              { Difficulty::Hard, "困难", "高强度挑战，需严密构筑与精准拆招",
               { 130, 130, 130 },{ 155, 145, 140 },{ 230, 210, 180 }, 130, 180, 8 },
          } };

    // 基础规则测试配置，所有属性保持原始数值
    constexpr DifficultyProfile kUnscaledProfile{
        Difficulty::Unscaled, "原始基线", "未缩放的基础规则数值（用于规则单测）",
        { 100, 100, 100 },{ 100, 100, 100 },{ 100, 100, 100 }, 100, 100, 12 };

    // 查询指定难度的配置，非法下标默认返回试玩难度
    constexpr const DifficultyProfile& GetProfile(Difficulty level)
    {
        if (level == Difficulty::Unscaled)
            return kUnscaledProfile;

        const auto idx = static_cast<std::size_t>(level);

        return idx < kProfiles.size() ? kProfiles[idx] : kProfiles[0];
    }

    // 按照百分比缩放基础数值，并进行四舍五入
    constexpr int ScalePercent(int base, int percent)
    {
        if (base <= 0)
            return 0;

        const int scaled = (base * percent + 50) / 100;

        return scaled < 1 ? 1 : scaled;
    }

    // 综合难度、敌人层级、游戏模式及生命值削减比例计算敌人生命值
    inline int ScaleEnemyHp(int base_hp, EnemyTier tier,
        Difficulty difficulty, GameMode mode,
        int penalty_percent = 0)
    {
        const auto& profile = GetProfile(difficulty);

        int hp = ScalePercent(base_hp, profile.ScaleFor(tier).hp_percent);

        // 合作模式额外调整敌人生命值
        if (mode == GameMode::Cooperative)
        {
            hp = ScalePercent(hp, profile.coop_enemy_hp_percent);
        }

        // 将生命值削减比例限制在 0% 至 50%
        const int clamped_penalty = std::clamp(penalty_percent, 0, 50);

        if (clamped_penalty > 0)
        {
            hp = std::max(1, hp * (100 - clamped_penalty) / 100);
        }

        return std::max(1, hp);
    }
}

/*
 * 玩家初始化配置结构体
 * 保存玩家进入战斗前的角色编号、生命值、
 * 初始牌组、遗物及药水等信息。
 *
 * 将玩家初始化所需的数据集中管理，
 * 便于不同角色和不同游戏模式共用战斗初始化流程。
 */
struct PlayerSetup
{
    int character_id = 1;                  // 默认角色编号
    int hp = 48;                           // 默认初始生命值

    std::vector<CardId> deck;              // 初始牌组
    std::vector<RelicId> relics = { 1, 2 };  // 默认初始遗物

    PotionSlots potions{};                 // 初始药水槽位
};

/*
 * 战斗初始化配置结构体
 * 保存创建一场战斗所需的全部基础参数。
 *
 * 通过组合方式管理多个玩家的初始化配置，
 * 支持单人模式和双人合作模式。
 * 战斗管理器根据该配置创建对应的战斗状态。
 */
struct BattleSetup
{
    // 游戏模式与难度
    GameMode mode = GameMode::SinglePlayer;
    Difficulty difficulty = Difficulty::Unscaled;

    std::vector<PlayerSetup> players;  // 参战玩家配置
    std::vector<int> enemy_kinds;      // 参战敌人种类

    unsigned seed = 1;                 // 战斗随机种子

    int enemy_hp_penalty_percent = 0;  // 敌人生命值削减比例

    std::string node_title;            // 当前战斗所在地图节点名称
};