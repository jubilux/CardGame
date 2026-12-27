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
// 打断进度随当轮意图一起创建、复制和重置。阈值为零的意图不接受打断。
struct InterruptGauge
{
    int threshold = 0;
    int progress = 0;

    bool IsBroken() const { return threshold > 0 && progress >= threshold; }
    void AddDamage(int damage) {
        if (damage > 0 && progress < threshold) {
            const int remaining = threshold - progress;
            progress += (damage < remaining ? damage : remaining);
        }
    }
};
struct IntentSnapshot
{
	IntentType type = IntentType::Attack;
	int value = 0;
	int secondary_value = 0;    //如施毒层数或附加护盾值
	PlayerId target_player_id = 0;    //0表示群体/自身，1/2表示瞄准对应玩家
	std::string description;
	InterruptGauge interrupt;
	// 本轮开始时授予的护盾，以及直接命中该护盾时对攻击者的反伤。
	int opening_block = 0;
	int reflect_damage = 0;
	// 牺牲对象按实体 ID 锁定。死亡或失衡时不执行攻击。
	std::vector<EnemyId> sacrifices;
	bool skip_action = false;
	std::string warning;
};
struct PlayerSnapshot:Vitals
{
	PlayerId id = 0;
	int character_id = 0, energy = 0, draw_count = 0, discard_count = 0;
	std::vector<CardSnapshot> hand;
	std::vector<RelicId> relics;
	PotionSlots potions{};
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
