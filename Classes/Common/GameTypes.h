#pragma once
#include<string>
#include <cstdint> 

using PlayerId = int;       //1,2  
using EnemyId = int;        //101,102...
using EntityId = int;       //0表示无目标
using CardId = int;
using CardInstanceId = int;  //单场战斗唯一实例号
using RelicId = int;
using NodeId = int;

enum class GameMode { SinglePlayer, Cooperative };
enum class BattlePhase { Preparing, PlayerTurn, EnemyTurn, Victory, Defeat };
enum class CardType { Attack, Skill, Power };
enum class TargetType { Self, AllyOrSelf, SingleEnemy, AllEnemies, NoTarget };
enum class CardTag { Basic, Heavy, Defense, Poison, PoisonConsume, Draw, Energy, Coop, Aoe };
enum class IntentType { Attack, Defend, PoisonAttack, AoeAttack, BuffAttack };
enum class NodeType { Start, Battle, Camp, Boss };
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

