#pragma once
#include "GameTypes.h"
#include <vector>

namespace config
{
	constexpr int kDefaultEnergy = 3;
	constexpr int kDefaultDrawCount = 5;
	constexpr int kMaxLogLines = 64;
	constexpr unsigned short kTcpPort = 27940;
	constexpr unsigned short kUdpDiscoveryPort = 27941;
}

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
	std::vector<PlayerSetup> players;
	std::vector<int> enemy_kinds;
	unsigned seed = 1;
	int enemy_hp_penalty_percent = 0;  // 跨战事件削弱百分比（0..50，0 表示无削弱）
};