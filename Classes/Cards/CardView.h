#pragma once

#include "Common/BattleSnapshot.h"
#include "cocos2d.h"

#include <functional>

// 单张卡牌的 Cocos2d 视图节点。
// 既可作为战斗手牌挂载在 HandLayer 下（由 HandLayer 统一驱动交互与动画），
// 也可作为独立展示节点用于奖励选择、图鉴与牌组浏览。
class CardView : public cocos2d::Node {
public:
    // 创建用于战斗手牌的卡牌视图；playable 控制边框高亮与费用着色。
    // 战斗手牌的交互由 HandLayer 统一接管，兼容参数 selected 和 on_click 会被忽略。
    static CardView* Create(
        const CardSnapshot& card,
        bool playable,
        bool selected,
        std::function<void(CardInstanceId)> on_click
    );

    // 创建独立展示用的卡牌视图（奖励、图鉴、牌组浏览等场景）。
    // selected 控制选中高亮；on_click 为空时仅作静态展示。
    static CardView* Create(
        CardId card_id,
        bool selected = false,
        std::function<void(CardId)> on_click = nullptr
    );

private:
    friend class HandLayer;

    static constexpr float kHandHeight = 147;      // 手牌区基准高度（像素）
    static constexpr float kPreviewHeight = 300;   // 悬停/拖拽放大预览高度（像素）
    // BattleScene 的瞄准箭头取外层节点上沿再加 105，余下的抬升交给内层视觉根节点。
    static constexpr float kPreviewLift = 105 - (kPreviewHeight - kHandHeight) / 2;

    // 内部统一构建入口；standalone 为 true 时绑定自身点击事件。
    static CardView* Build(CardId id, bool playable, bool selected,
                           std::function<void()> click, bool standalone);

    // 卡牌交互视觉焦点状态，决定描边发光与缩放表现。
    enum class Focus { Idle, Hover, Press, Selected, SelectedPress, Drag, Valid };

    // 根据焦点、展开状态与费用可用性更新缩放、抬升、发光与费用文字颜色。
    void ApplyVisualState(Focus focus, bool expanded, bool playable, bool insufficient,
                          float resting_scale = 1.f, bool snap_rest = false);

    // 判断世界坐标是否命中当前牌面区域。
    bool Hit(const cocos2d::Vec2& world) const;

    // 为独立展示模式绑定鼠标悬停与触摸点击监听。
    void BindInput();

    // 触发独立展示模式的点击回调。
    void TriggerClick() const;

    cocos2d::Node* visual_root_ = nullptr;  // 内层视觉根节点（承担缩放、抬升等补间动画）
    cocos2d::Node* body_ = nullptr;         // 牌面主体容器
    cocos2d::Sprite* glow_ = nullptr;       // 外发光高亮精灵
    cocos2d::Label* cost_ = nullptr;        // 费用数字标签（用于区分可用/费用不足颜色）
    Focus focus_ = Focus::Idle;             // 当前焦点状态
    bool expanded_ = false;                 // 当前是否处于放大预览状态
    float resting_scale_ = 1.f;             // 静止停放时的缩放比例（由 HandLayer 按张数计算）
    bool selected_ = false;                 // 独立展示模式下的选中标记
    bool pressed_ = false;                  // 独立展示模式下的按下标记
    bool moved_ = false;                    // 按下后是否发生了超出阈值的拖动
    std::function<void()> click_;           // 独立展示模式的点击回调
};
