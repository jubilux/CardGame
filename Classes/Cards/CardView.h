#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>

class CardView : public cocos2d::Node {
public:
    // 战斗手牌由 HandLayer 控制，忽略兼容参数 selected 和 on_click。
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

private:
    friend class HandLayer;
    static constexpr float kHandHeight = 147;
    static constexpr float kPreviewHeight = 300;
    // BattleScene 的箭头取外层节点上沿再加 105，余下的抬升交给内层。
    static constexpr float kPreviewLift = 105 - (kPreviewHeight - kHandHeight) / 2;

    static CardView* Build(CardId id, bool playable, bool selected,
                           std::function<void()> click, bool standalone);
    enum class Focus { Idle, Hover, Press, Selected, SelectedPress, Drag, Valid };
    void ApplyVisualState(Focus focus, bool expanded, bool playable, bool insufficient,
                          float resting_scale = 1.f, bool snap_rest = false);
    bool Hit(const cocos2d::Vec2& world) const;
    void BindInput();
    void TriggerClick() const;

    cocos2d::Node* visual_root_ = nullptr;
    cocos2d::Node* body_ = nullptr;
    cocos2d::Sprite* glow_ = nullptr;
    cocos2d::Label* cost_ = nullptr;
    Focus focus_ = Focus::Idle;
    bool expanded_ = false;
    float resting_scale_ = 1.f;
    bool selected_ = false;
    bool pressed_ = false;
    bool moved_ = false;
    std::function<void()> click_;
};
