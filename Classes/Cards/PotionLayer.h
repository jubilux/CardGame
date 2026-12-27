#pragma once

#include "Common/GameTypes.h"
#include "cocos2d.h"

#include <array>
#include <functional>
#include <optional>

// 顶部药水栏图层。
// 负责展示固定数量的药水槽位、处理悬停详情浮窗，并在点击可用药水时向外部提交选中回调。
class PotionLayer : public cocos2d::Layer {
public:
    CREATE_FUNC(PotionLayer);

    // 初始化药水槽节点、悬浮提示面板及鼠标/触摸事件监听。
    bool init() override;
    void onExit() override;
    void setVisible(bool visible) override;

    // 根据当前药水槽数组（0 表示空槽位）刷新图标与状态；enabled 控制当前是否允许点击使用。
    void Refresh(const PotionSlots& slots, bool enabled);

    // 注册药水点击回调；参数分别为 0-based 槽位下标与该槽位当前显示的药水 ID。
    void SetOnSelect(std::function<void(int, PotionId)> on_select);

    // 返回指定药水槽位命中区域的世界坐标包围盒（即使空槽或禁用也返回）。
    // 供战斗场景定位瞄准起点或动画锚点；下标越界时返回 std::nullopt。
    std::optional<cocos2d::Rect> GetSlotWorldBounds(int slot_index) const;

private:
    // 单个药水槽位的视图组件。
    struct SlotView {
        cocos2d::DrawNode* frame = nullptr;  // 槽位边框与底色绘制节点
        cocos2d::Sprite* icon = nullptr;     // 药水图标精灵（空槽时隐藏）
    };

    int SlotAt(const cocos2d::Vec2& world) const;  // 计算世界坐标命中的槽位下标，未命中返回 -1
    bool IsShown() const;                          // 判断图层及其祖先节点是否均可见
    void SetHoveredSlot(int slot);                 // 更新当前悬停槽位并刷新边框与浮窗
    void ClearPress();                             // 清理按下状态与当前追踪触摸点
    void UpdateSlot(int slot);                     // 重绘指定槽位的边框和图标状态
    void UpdateTooltip();                          // 根据悬停槽位更新名称、效果与操作提示浮窗

    PotionSlots slots_{};                                       // 当前药水槽数据缓存
    bool enabled_ = false;                                      // 当前是否允许使用药水
    int hovered_slot_ = -1;                                     // 当前鼠标悬停的槽位下标
    int pressed_slot_ = -1;                                     // 当前按下的槽位下标
    cocos2d::Touch* active_touch_ = nullptr;                    // 当前按住的触摸点指针
    std::array<SlotView, config::kPotionSlotCount> views_{};    // 各槽位视图数组
    cocos2d::Texture2D* icons_ = nullptr;                       // 药水图集纹理引用
    cocos2d::Node* tooltip_ = nullptr;                          // 悬停详情浮窗根节点
    cocos2d::DrawNode* tooltip_frame_ = nullptr;                // 浮窗背景框
    cocos2d::Label* tooltip_title_ = nullptr;                   // 浮窗药水名称标签
    cocos2d::Label* tooltip_effect_ = nullptr;                  // 浮窗效果说明标签
    cocos2d::Label* tooltip_action_ = nullptr;                  // 浮窗操作提示标签
    std::function<void(int, PotionId)> on_select_;              // 外部注入的选中回调
};
