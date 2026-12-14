#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>
#include <vector>

struct HandDragCallbacks {
    std::function<bool(CardInstanceId)> on_begin;

    std::function<bool(
        CardInstanceId,
        const cocos2d::Vec2&
    )> on_move;

    std::function<bool(
        CardInstanceId,
        const cocos2d::Vec2&
    )> on_drop;

    std::function<void(CardInstanceId)> on_cancel;
};

class HandLayer : public cocos2d::Layer {
public:
    void Refresh(const PlayerSnapshot& player, CardInstanceId selected_id, bool is_my_turn,
                 std::function<void(CardInstanceId)> on_card_click);

private:
    std::function<void(CardInstanceId)> on_card_click_;
    std::vector<CardSnapshot> displayed_;
    CardInstanceId selected_id_ = 0;
    int energy_ = 0;
    bool my_turn_ = false;
    float width_ = 0;
};
