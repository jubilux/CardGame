#pragma once

#include "Common/GameTypes.h"
#include "cocos2d.h"

#include <array>
#include <functional>
#include <optional>

class PotionLayer : public cocos2d::Layer {
public:
    CREATE_FUNC(PotionLayer);
    bool init() override;
    void onExit() override;
    void setVisible(bool visible) override;

    void Refresh(const PotionSlots& slots, bool enabled);
    // The callback receives the zero-based slot and the potion shown in that slot.
    void SetOnSelect(std::function<void(int, PotionId)> on_select);

    // Returns the world-space bounding box of a slot's hit area, even if empty or disabled.
    // An out-of-range index returns std::nullopt.
    std::optional<cocos2d::Rect> GetSlotWorldBounds(int slot_index) const;

private:
    struct SlotView {
        cocos2d::DrawNode* frame = nullptr;
        cocos2d::Sprite* icon = nullptr;
    };

    int SlotAt(const cocos2d::Vec2& world) const;
    bool IsShown() const;
    void SetHoveredSlot(int slot);
    void ClearPress();
    void UpdateSlot(int slot);
    void UpdateTooltip();

    PotionSlots slots_{};
    bool enabled_ = false;
    int hovered_slot_ = -1;
    int pressed_slot_ = -1;
    cocos2d::Touch* active_touch_ = nullptr;
    std::array<SlotView, config::kPotionSlotCount> views_{};
    cocos2d::Texture2D* icons_ = nullptr;
    cocos2d::Node* tooltip_ = nullptr;
    cocos2d::DrawNode* tooltip_frame_ = nullptr;
    cocos2d::Label* tooltip_title_ = nullptr;
    cocos2d::Label* tooltip_effect_ = nullptr;
    cocos2d::Label* tooltip_action_ = nullptr;
    std::function<void(int, PotionId)> on_select_;
};
