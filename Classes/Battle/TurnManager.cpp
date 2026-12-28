#include "Battle/TurnManager.h"
#include <algorithm>  // std::find_if

PlayerId turn_manager::NextAlivePlayer(
    const std::vector<PlayerSnapshot>& players, PlayerId after)
{
    // 按座位顺序查找，跳过已行动的玩家和阵亡玩家。
    const auto it = std::find_if(players.cbegin(), players.cend(),
        [after](const PlayerSnapshot& player)
        {
            return player.id > after && player.hp > 0;
        });

    // 本轮没有后续可行动玩家时，由敌方行动。
    return it == players.cend() ? 0 : it->id;
}
