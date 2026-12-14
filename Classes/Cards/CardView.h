#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>

class CardView : public cocos2d::Node {
public:
    // 战斗手牌，保留团队原有契约
    static CardView* Create(
        const CardSnapshot& card,
        bool playable,
        bool selected,
        std::function<void(CardInstanceId)> on_click
    );

    // 奖励、图鉴、牌组浏览等通用展示
    static CardView* Create(
        CardId card_id,
        bool selected = false,
        std::function<void(CardId)> on_click = nullptr
    );
};
