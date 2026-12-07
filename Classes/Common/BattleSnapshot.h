#pragma once
#include"GameTypes.h"
#include<vector>

struct CardSnapshot 
{ 
	CardInstanceId instance_id = 0; 
	CardId card_id = 0;
};
struct Vitals
{
	int hp = 0;
	int max_hp = 0;
	int block = 0;
	int poison = 0;
};
struct IntentSnapshot
{
	IntentType type = IntentType::Attack;
	int value = 0;
	int secondary_value = 0;    //如施毒层数或附加护盾值
	PlayerId target_player_id = 0;    //0表示群体/自身，1/2表示瞄准对应玩家
	std::string description;
};
struct PlayerSnapshot:Vitals
{
	PlayerId id = 0;
	int character_id = 0, energy = 0, draw_count = 0, discard_count = 0;
	std::vector<CardSnapshot> hand;
	std::vector<RelicId> relics;
};
struct EnemySnapshot :Vitals
{
	EnemyId id = 0;
	int kind = 0;
	bool enraged = false;    //首领半血狂暴幂等标记
	IntentSnapshot intent;
};
struct BattleSnapshot
{
	int round = 0;
	BattlePhase phase = BattlePhase::Preparing;
	PlayerId active_player_id = 0;
	unsigned seed = 0;
	std::vector<PlayerSnapshot> players;
	std::vector<EnemySnapshot> enemies;
	std::vector<std::string> log;
	bool IsFinished() const;
};