#include "Battle/TurnManager.h"

PlayerId turn_manager::NextAlivePlayer(
    const std::vector<PlayerSnapshot>& players, PlayerId after) {
    for (const auto& player : players) {
        if (player.id > after && player.hp > 0) return player.id;
    }
    // 本轮剩余座位均已行动或阵亡，交给敌方。
    return 0;
}