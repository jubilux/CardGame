#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>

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

    // 刷新手牌，保留团队原有契约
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
};