#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>
#include <vector>

class CardView;

// 手牌拖拽出牌的回调集合。
// HandLayer 不直接访问 BattleManager，而是通过这组回调向场景层查询合法性并提交出牌意图。
struct HandDragCallbacks {
    // 请求开始拖拽指定实例 ID 的手牌；返回 false 表示当前禁止拖拽（如非己方回合或费用不足）。
    std::function<bool(CardInstanceId)> on_begin;

    // 拖拽过程中更新指针世界坐标；返回当前落点是否为合法出牌/瞄准目标。
    std::function<bool(
        CardInstanceId,
        const cocos2d::Vec2&
    )> on_move;

    // 松手释放手牌时请求提交出牌；返回 true 表示已受理并等待 NotifyPlayResult 通知结果。
    std::function<bool(
        CardInstanceId,
        const cocos2d::Vec2&
    )> on_drop;

    // 拖拽被取消时触发（如移回手牌区、右键取消或外部调用 CancelDrag）。
    std::function<void(CardInstanceId)> on_cancel;
};

// 战斗界面的手牌层。
// 负责根据只读玩家快照复用并扇形排布手牌节点，处理悬停预览、拖拽出牌以及抽牌/出牌动画。
class HandLayer : public cocos2d::Layer {
public:
    CREATE_FUNC(HandLayer);

    // 初始化手牌层并注册鼠标悬停与单点触摸监听。
    bool init() override;

    // 根据最新玩家快照刷新手牌列表与可用状态（相同实例 ID 的卡牌节点会被复用）。
    // 静止牌高随手牌张数在 147..235 间连续自适应；悬停、按下和拖动统一采用约 214×300 预览尺寸。
    // 战斗阶段仅支持拖拽出牌，selected_id 与 on_card_click 为历史兼容参数，传入 0 和 nullptr 即可。
    void Refresh(
        const PlayerSnapshot& player,
        CardInstanceId selected_id,
        bool is_my_turn,
        std::function<void(CardInstanceId)> on_card_click
    );

    // 注册拖拽交互回调。
    void SetDragCallbacks(HandDragCallbacks callbacks);

    // 主动取消当前正在进行的拖拽，并将卡牌归位。
    void CancelDrag();

    // 接收场景层反馈的出牌结果：成功时播放飞向展示位再入弃牌堆的动画，失败时回弹归位。
    void NotifyPlayResult(
        CardInstanceId instance_id,
        bool success
    );

    // 配置出牌动画所需的展示中心点与弃牌堆中心点（世界坐标）。
    void SetPlayAnimationLayout(
        const cocos2d::Vec2& showcase_world_pos,
        const cocos2d::Vec2& discard_world_pos
    );

    // 配置抽牌动画起点即抽牌堆中心（世界坐标）；中途展示中心沿用出牌布局。
    void SetDrawAnimationLayout(const cocos2d::Vec2& draw);

    // 在 Refresh 之后按抽取顺序传入本批新抽到的实例 ID，播放抽牌入场动画，
    // 返回本批动画的总时长（秒）供外部事件队列等待衔接。
    float PlayDrawAnimation(const std::vector<CardInstanceId>& ids);

private:
    // 单张手牌在手牌层中的槽位状态记录。
    struct Slot {
        CardSnapshot card;               // 对应的手牌快照数据
        CardView* view;                  // 关联的卡牌视图节点
        TargetType target;               // 目标类型（决定拖动时是跟随指针还是悬停瞄准）
        int cost;                        // 牌面费用缓存
        cocos2d::Rect home;              // 静止状态下的命中矩形（本地坐标）
        cocos2d::Vec2 previous_position; // 刷新前的位置（用于平滑补间过渡）
        float previous_rotation = 0;     // 刷新前的旋转角（用于平滑补间过渡）
        bool fresh = false;              // 是否为本次 Refresh 新增的手牌节点
    };

    Slot* Find(CardInstanceId id);                   // 按实例 ID 查找槽位
    CardInstanceId Pick(const cocos2d::Vec2& world); // 按渲染层级从上到下拾取命中的手牌
    void Layout(bool instant = false);               // 重新计算扇形排列与各卡视觉状态
    void FinishDraw();                               // 结束抽牌动画并恢复正常交互
    void Move(cocos2d::Touch* touch);                // 处理拖动过程中的坐标更新与状态切换
    void Release(cocos2d::Touch* touch);             // 处理松手提交出牌或取消归位
    void onExit() override;

    std::vector<Slot> slots_;                        // 当前手牌槽位列表
    HandDragCallbacks drag_;                         // 外部注入的拖拽回调
    CardInstanceId hover_ = 0;                       // 当前鼠标悬停的手牌实例 ID
    CardInstanceId pressed_ = 0;                     // 当前按下的手牌实例 ID
    CardInstanceId pending_ = 0;                     // 已提交出牌、等待 NotifyPlayResult 确认的实例 ID
    int touch_id_ = -1;                              // 当前追踪的触摸点 ID（防止多指冲突）
    int energy_ = 0;                                 // 玩家当前可用能量缓存
    bool turn_ = false;                              // 当前是否为己方回合
    bool dragging_ = false;                          // 是否已进入正式拖拽状态
    bool attempted_ = false;                         // 本次按下是否已向 on_begin 请求过拖拽
    bool valid_ = false;                             // 当前拖拽落点是否合法
    bool has_layout_ = false;                        // 是否已配置出牌动画坐标
    cocos2d::Vec2 showcase_, discard_;               // 出牌展示点与弃牌堆点（世界坐标）
    cocos2d::Vec2 draw_;                             // 抽牌堆起点（世界坐标）
    bool has_draw_layout_ = false;                   // 是否已配置抽牌动画起点
    bool drawing_ = false;                           // 是否正在播放抽牌动画（期间屏蔽拖拽）
};
