#pragma once
#include "GameTypes.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>
#include <string>

namespace config
{
	constexpr int kDefaultEnergy = 3;
	constexpr int kDefaultDrawCount = 5;
	constexpr int kMaxLogLines = 64;
	constexpr unsigned short kTcpPort = 27940;
	constexpr unsigned short kUdpDiscoveryPort = 27941;
}

// 敌人层级：用于按「小怪 < 精英 < 首领」梯度配置难度倍率，避免改动单个敌人策略类。
enum class EnemyTier
{
	Mob,
	Elite,
	Boss,
};

struct TierScale
{
	int hp_percent = 100;
	int damage_percent = 100;
	int block_percent = 100;
};

// 数据驱动的难度参数表（单一事实来源，避免在敌人或界面中散布硬编码数值）。
// 联机模式不改变敌人行为与伤害曲线，仅在对应单机难度血量上施加等比血量缩放。
struct DifficultyProfile
{
	Difficulty level = Difficulty::Trial;
	const char* name = "试玩";
	const char* summary = "轻松体验完整冒险，适合新手与演示";
	TierScale mob{100, 100, 100};
	TierScale elite{100, 100, 100};
	TierScale boss{100, 100, 100};
	int elite_interrupt_percent = 100;
	int coop_enemy_hp_percent = 100;
	int camp_heal_amount = 12;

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

namespace difficulty_config
{
	constexpr std::array<DifficultyProfile, 3> kProfiles = {{
		// 试玩：新手约 85%、战术近 100%，保持「首领 > 精英 > 小怪」的层次感
		{Difficulty::Trial, "试玩", "轻松体验完整冒险，适合新手与演示",
		 {95, 95, 100}, {120, 115, 110}, {175, 170, 145}, 115, 145, 12},
		// 普通：标准尖塔体验，新手约 50%、战术稳定可通关
		{Difficulty::Normal, "普通", "标准尖塔难度，精英与首领极具压迫感",
		 {110, 110, 115}, {135, 130, 125}, {202, 192, 160}, 125, 165, 10},
		// 困难：硬核构筑与精准拆招，新手约 15%、战术约 55%
		{Difficulty::Hard, "困难", "高强度挑战，需严密构筑与精准拆招",
		 {130, 130, 130}, {155, 145, 140}, {230, 210, 180}, 130, 180, 8},
	}};

	constexpr DifficultyProfile kUnscaledProfile{
		Difficulty::Unscaled, "原始基线", "未缩放的基础规则数值（用于规则单测）",
		{100, 100, 100}, {100, 100, 100}, {100, 100, 100}, 100, 100, 12};

	constexpr const DifficultyProfile& GetProfile(Difficulty level)
	{
		if (level == Difficulty::Unscaled) return kUnscaledProfile;
		const auto idx = static_cast<std::size_t>(level);
		return idx < kProfiles.size() ? kProfiles[idx] : kProfiles[0];
	}

	constexpr int ScalePercent(int base, int percent)
	{
		if (base <= 0) return 0;
		const int scaled = (base * percent + 50) / 100;
		return scaled < 1 ? 1 : scaled;
	}

	inline int ScaleEnemyHp(int base_hp, EnemyTier tier, Difficulty difficulty,
	                        GameMode mode, int penalty_percent = 0)
	{
		const auto& profile = GetProfile(difficulty);
		int hp = ScalePercent(base_hp, profile.ScaleFor(tier).hp_percent);
		if (mode == GameMode::Cooperative)
		{
			hp = ScalePercent(hp, profile.coop_enemy_hp_percent);
		}
		const int clamped_penalty = std::clamp(penalty_percent, 0, 50);
		if (clamped_penalty > 0)
		{
			hp = std::max(1, hp * (100 - clamped_penalty) / 100);
		}
		return std::max(1, hp);
	}
}  // namespace difficulty_config

struct PlayerSetup
{
	int character_id = 1;
	int hp = 48;
	std::vector<CardId> deck;
	std::vector<RelicId> relics = { 1,2 };
	PotionSlots potions{};
};

struct BattleSetup
{
	GameMode mode = GameMode::SinglePlayer;
	Difficulty difficulty = Difficulty::Unscaled;

	std::vector<PlayerSetup> players;
	std::vector<int> enemy_kinds;

	unsigned seed = 1;

	int enemy_hp_penalty_percent = 0;

	// 当前战斗所在地图节点名称
	std::string node_title;
};