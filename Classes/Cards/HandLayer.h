#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>
#include <vector>

class CardView;

struct HandDragCallbacks {
    // 请求开始拖拽
    std::function<bool(CardInstanceId)> on_begin;

    // 更新拖拽位置，返回当前落点是否合法
    std::function<bool(
        CardInstanceId,
        const cocos2d::Vec2&
    )> on_move;

    // 请求出牌，返回是否已提交
    std::function<bool(
        CardInstanceId,
        const cocos2d::Vec2&
    )> on_drop;

    // 取消拖拽
    std::function<void(CardInstanceId)> on_cancel;
};

class HandLayer : public cocos2d::Layer {
public:
    CREATE_FUNC(HandLayer);

    bool init() override;

    // 静止牌高随张数在 147..235 连续变化，悬停、按下和拖动使用固定的约 214×300 预览。
    // 战斗只接受拖拽。selected_id 和 on_card_click 仅为兼容保留，传 0 和 nullptr 即可。
    void Refresh(
        const PlayerSnapshot& player,
        CardInstanceId selected_id,
        bool is_my_turn,
        std::function<void(CardInstanceId)> on_card_click
    );

    // 注册拖拽事件
    void SetDragCallbacks(HandDragCallbacks callbacks);

    // 主动取消当前拖拽
    void CancelDrag();

    // 通知出牌处理结果
    void NotifyPlayResult(
        CardInstanceId instance_id,
        bool success
    );

    // 配置出牌动画的世界坐标
    void SetPlayAnimationLayout(
        const cocos2d::Vec2& showcase_world_pos,
        const cocos2d::Vec2& discard_world_pos
    );

    // 抽牌堆中心，使用世界坐标。展示中心沿用出牌布局。
    void SetDrawAnimationLayout(const cocos2d::Vec2& draw);

    // Refresh 后按抽取顺序传入本批实例号，返回事件队列应等待的秒数。
    float PlayDrawAnimation(const std::vector<CardInstanceId>& ids);

private:
    struct Slot {
        CardSnapshot card;
        CardView* view;
        TargetType target;
        int cost;
        cocos2d::Rect home;
        cocos2d::Vec2 previous_position;
        float previous_rotation = 0;
        bool fresh = false;
    };
    Slot* Find(CardInstanceId id);
    CardInstanceId Pick(const cocos2d::Vec2& world);
    void Layout(bool instant = false);
    void FinishDraw();
    void Move(cocos2d::Touch* touch);
    void Release(cocos2d::Touch* touch);
    void onExit() override;

    std::vector<Slot> slots_;
    HandDragCallbacks drag_;
    CardInstanceId hover_ = 0, pressed_ = 0, pending_ = 0;
    int touch_id_ = -1, energy_ = 0;
    bool turn_ = false, dragging_ = false, attempted_ = false, valid_ = false;
    bool has_layout_ = false;
    cocos2d::Vec2 showcase_, discard_;
    cocos2d::Vec2 draw_;
    bool has_draw_layout_ = false, drawing_ = false;
};
