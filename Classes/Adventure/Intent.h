#pragma once

#include <string>

#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"

namespace enemy_ai {

// 构造单体直接攻击意图。
IntentSnapshot MakeAttack(int damage, PlayerId target_player_id);

// 构造自身护盾意图。
IntentSnapshot MakeDefend(int block);

// 构造单体攻击并附加中毒的意图。
IntentSnapshot MakePoisonAttack(int damage, int poison_stacks,
                                PlayerId target_player_id);

// 构造针对全体存活玩家的群体攻击意图（可选附带自身护盾）。
IntentSnapshot MakeAoeAttack(int damage, int self_block = 0);

// 构造强化/狂暴重击意图（如首领半血即时变招）。
IntentSnapshot MakeBuffAttack(int damage, PlayerId target_player_id,
                              const std::string& description = "Enraged Strike");

}  // namespace enemy_ai
