#pragma once
#include <array>
#include <cstdint>
#include <string>

using PlayerId = int;
using EnemyId = int;
using EntityId = int;
using CardId = int;
using CardInstanceId = int;
using RelicId = int;
using NodeId = int;
using PotionId = int;

namespace config {
constexpr int kPotionSlotCount = 3;
}
using PotionSlots = std::array<PotionId, config::kPotionSlotCount>;

enum class GameMode { SinglePlayer, Cooperative };
enum class Difficulty { Trial, Normal, Hard, Unscaled };
enum class BattlePhase { Preparing, PlayerTurn, EnemyTurn, Victory, Defeat };
enum class CardType { Attack, Skill, Power };
enum class TargetType { Self, AllyOrSelf, SingleEnemy, AllEnemies, NoTarget };
enum class CardTag { Basic, Heavy, Defense, Poison, PoisonConsume, Draw, Energy, Coop, Aoe };
enum class IntentType { Attack, Defend, PoisonAttack, AoeAttack, BuffAttack };
enum class NodeType { Start, Battle, Camp, Boss, Event };
enum class ActionCode { Ok, NotYourTurn, InvalidPlayer, CardNotInHand, NotEnoughEnergy, InvalidTarget, BattleFinished, InvalidState };

struct ActionResult
{
	ActionCode code = ActionCode::Ok;
	std::string message;
	bool IsOk() const
	{
		return code == ActionCode::Ok;
	}

};

struct PlayCardCommand
{
	PlayerId player_id = 0;
	CardInstanceId card_instance_id = 0;
	EntityId target_id = 0;
	std::uint32_t sequence_no = 0;
};

struct UsePotionCommand
{
	PlayerId player_id = 0;
	int slot_index = -1;
	PotionId potion_id = 0;
	EntityId target_id = 0;
	std::uint32_t sequence_no = 0;
};

