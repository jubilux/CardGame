#pragma once
#include "GameTypes.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace config
{
	constexpr int kDefaultEnergy = 3;
	constexpr int kDefaultDrawCount = 5;
	constexpr int kMaxLogLines = 64;
	constexpr unsigned short kTcpPort = 27940;
	constexpr unsigned short kUdpDiscoveryPort = 27941;
}

// 数据驱动的难度参数表（单一事实来源，避免在敌人或界面中散布硬编码数值）。
// 联机模式不改变敌人行为与伤害曲线，仅在对应单机难度血量上施加等比血量缩放。
struct DifficultyProfile
{
	Difficulty level = Difficulty::Trial;
	const char* name = "试玩";
	const char* summary = "原版演示数值，适合快速体验完整流程";
	int enemy_hp_percent = 100;
	int boss_extra_hp_percent = 0;
	int enemy_damage_percent = 100;
	int enemy_block_percent = 100;
	int enemy_interrupt_percent = 100;
	int coop_enemy_hp_percent = 100;
	int camp_heal_amount = 12;
};

namespace difficulty_config
{
	constexpr std::array<DifficultyProfile, 3> kProfiles = {{
		{Difficulty::Trial, "试玩", "原版演示数值，适合轻松体验与展示",
		 100, 0, 100, 100, 100, 100, 12},
		{Difficulty::Normal, "普通", "标准尖塔难度，精英与首领更具压迫感",
		 125, 35, 125, 120, 115, 170, 10},
		{Difficulty::Hard, "困难", "高强度挑战，需严密构筑与精准拆招",
		 145, 55, 145, 140, 125, 185, 8},
	}};

	constexpr const DifficultyProfile& GetProfile(Difficulty level)
	{
		const auto idx = static_cast<std::size_t>(level);
		return idx < kProfiles.size() ? kProfiles[idx] : kProfiles[0];
	}

	constexpr int ScalePercent(int base, int percent)
	{
		if (base <= 0) return 0;
		const int scaled = (base * percent + 50) / 100;
		return scaled < 1 ? 1 : scaled;
	}

	inline int ScaleEnemyHp(int base_hp, bool is_boss, Difficulty difficulty,
	                        GameMode mode, int penalty_percent = 0)
	{
		const auto& profile = GetProfile(difficulty);
		const int solo_pct =
			profile.enemy_hp_percent + (is_boss ? profile.boss_extra_hp_percent : 0);
		int hp = ScalePercent(base_hp, solo_pct);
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
};

struct BattleSetup
{
	GameMode mode = GameMode::SinglePlayer;
	Difficulty difficulty = Difficulty::Trial;
	std::vector<PlayerSetup> players;
	std::vector<int> enemy_kinds;
	unsigned seed = 1;
	int enemy_hp_penalty_percent = 0;  // 跨战事件削弱百分比（0..50，0 表示无削弱）
};