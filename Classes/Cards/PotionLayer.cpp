#include "Cards/PotionLayer.h"

#include "Cards/PotionFactory.h"
#include "UI/UIHelper.h"

#include <algorithm>
#include <utility>

using namespace cocos2d;

namespace {

constexpr float kRowHeight = 48.0f;
constexpr float kFirstSlotX = 49.0f;
constexpr float kSlotWidth = 42.0f;
constexpr float kSlotHeight = 40.0f;
constexpr float kSlotGap = 5.0f;
constexpr float kRowWidth = kFirstSlotX + config::kPotionSlotCount * (kSlotWidth + kSlotGap) + 1.0f;
constexpr float kTooltipMinX = 312.0f;
constexpr float kTooltipMaxWidth = 324.0f;
constexpr float kTooltipPadding = 12.0f;
constexpr float kIconWidth = 14.0f;
constexpr float kIconHeight = 16.0f;

Color4F Color(GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha = 255) {
    return Color4F(Color4B(red, green, blue, alpha));
}

Rect SlotRect(int slot) {
    return {kFirstSlotX + slot * (kSlotWidth + kSlotGap), 4, kSlotWidth, kSlotHeight};
}

const PotionInfo* FindInfo(PotionId id) {
    for (const auto& info : potion_factory::AllSpecs()) {
        if (info.id == id) return &info;
    }
    return nullptr;
}

// 绘制带切角的深色底板与描边，用于药水栏背景、有药水槽位和悬停浮窗。
void DrawPanel(DrawNode& node, float width, float height, Color4F fill, Color4F edge) {
    const Vec2 corners[] = {{3, 0}, {width - 3, 0}, {width, 3}, {width, height - 3},
                            {width - 3, height}, {3, height}, {0, height - 3}, {0, 3}};
    node.drawSolidPoly(corners, 8, fill);
    node.drawPoly(corners, 8, true, edge);
}

// 绘制空药水槽的虚线外框与居中菱形占位标记。
void DrawEmptySlot(DrawNode& node, Color4F edge) {
    node.drawSolidRect({0, 0}, {kSlotWidth, kSlotHeight}, Color(9, 23, 33));
    for (float x = 3; x < kSlotWidth - 3; x += 6) {
        node.drawLine({x, 0}, {x + 3, 0}, edge);
        node.drawLine({x, kSlotHeight}, {x + 3, kSlotHeight}, edge);
    }
    for (float y = 3; y < kSlotHeight - 3; y += 6) {
        node.drawLine({0, y}, {0, y + 3}, edge);
        node.drawLine({kSlotWidth, y}, {kSlotWidth, y + 3}, edge);
    }
    const Vec2 center(kSlotWidth / 2, kSlotHeight / 2);
    const Vec2 diamond[] = {center + Vec2(0, 4), center + Vec2(4, 0),
                            center + Vec2(0, -4), center + Vec2(-4, 0)};
    node.drawPoly(diamond, 4, true, edge);
}

}  // namespace

bool PotionLayer::init() {
    if (!Layer::init()) return false;
    setContentSize({kRowWidth, kRowHeight});

    auto* frame = DrawNode::create();
    DrawPanel(*frame, kRowWidth, kRowHeight, Color(11, 28, 38, 245), Color(84, 114, 115));
    frame->drawLine({0, 3}, {0, kRowHeight - 3}, Color(154, 129, 82));
    addChild(frame, 0);

    auto* caption = ui_helper::CreateLabel("药水", 15, {229, 217, 184, 255});
    caption->setPosition(24, kRowHeight / 2);
    addChild(caption, 1);

    icons_ = Director::getInstance()->getTextureCache()->addImage("ui/potions/atlas.png");
    if (icons_) icons_->setAliasTexParameters();
    for (int slot = 0; slot < config::kPotionSlotCount; ++slot) {
        auto& view = views_[slot];
        view.frame = DrawNode::create();
        view.frame->setName("potion.slot." + std::to_string(slot));
        view.frame->setPosition(SlotRect(slot).origin);
        view.icon = Sprite::create();
        if (icons_) view.icon->setTexture(icons_);
        view.icon->setPosition(kSlotWidth / 2, kSlotHeight / 2);
        view.frame->addChild(view.icon, 1);
        addChild(view.frame, 1);
        UpdateSlot(slot);
    }

    tooltip_ = Node::create();
    tooltip_->setName("potion.tip");
    tooltip_->setVisible(false);
    tooltip_frame_ = DrawNode::create();
    tooltip_->addChild(tooltip_frame_);
    tooltip_title_ = ui_helper::CreateLabel("", 18, {240, 219, 173, 255});
    tooltip_effect_ = ui_helper::CreateLabel("", 16, {208, 223, 223, 255});
    tooltip_action_ = ui_helper::CreateLabel("", 14, {155, 218, 199, 255});
    for (auto* label : {tooltip_title_, tooltip_effect_, tooltip_action_}) {
        label->setAnchorPoint({0, 1});
        label->setMaxLineWidth(kTooltipMaxWidth - 2 * kTooltipPadding);
        label->setLineBreakWithoutSpace(true);
        label->setAlignment(TextHAlignment::LEFT);
        tooltip_->addChild(label, 1);
    }
    tooltip_title_->setName("potion.tip.title");
    tooltip_effect_->setName("potion.tip.effect");
    tooltip_action_->setName("potion.tip.action");
    addChild(tooltip_, 2);

    // 绑定鼠标移动监听：实时更新悬停槽位并弹出/隐藏详情浮窗
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* event) {
        const Vec2 world(event->getCursorX(), event->getCursorY());
        SetHoveredSlot(IsShown() ? SlotAt(world) : -1);
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);

    // 绑定单点触摸监听：吞噬落在浮窗或槽位上的点击，松手仍在原可用槽位时触发选中回调
    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* input, Event*) {
        if (!IsShown() || active_touch_) return false;
        const Vec2 world = input->getLocation();
        if (tooltip_->isVisible() && tooltip_->getBoundingBox().containsPoint(convertToNodeSpace(world))) {
            return true;
        }
        const int slot = SlotAt(world);
        if (slot < 0) return false;
        active_touch_ = input;
        pressed_slot_ = enabled_ && slots_[slot] != 0 ? slot : -1;
        if (pressed_slot_ >= 0) UpdateSlot(pressed_slot_);
        return true;
    };
    touch->onTouchMoved = [this](Touch* input, Event*) {
        if (input == active_touch_ && pressed_slot_ >= 0 && SlotAt(input->getLocation()) != pressed_slot_) {
            ClearPress();
        }
    };
    touch->onTouchEnded = [this](Touch* input, Event*) {
        if (input != active_touch_) return;
        active_touch_ = nullptr;
        const int slot = pressed_slot_;
        ClearPress();
        if (slot >= 0 && IsShown() && SlotAt(input->getLocation()) == slot && on_select_) {
            const auto select = on_select_;
            select(slot, slots_[slot]);
        }
    };
    touch->onTouchCancelled = [this](Touch* input, Event*) {
        if (input != active_touch_) return;
        active_touch_ = nullptr;
        ClearPress();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, this);
    return true;
}

void PotionLayer::onExit() {
    active_touch_ = nullptr;
    ClearPress();
    SetHoveredSlot(-1);
    Layer::onExit();
}

void PotionLayer::setVisible(bool visible) {
    Layer::setVisible(visible);
    if (!visible) {
        ClearPress();
        SetHoveredSlot(-1);
    }
}

void PotionLayer::Refresh(const PotionSlots& slots, bool enabled) {
    PotionSlots displayed{};
    for (int slot = 0; slot < config::kPotionSlotCount; ++slot) {
        if (FindInfo(slots[slot])) displayed[slot] = slots[slot];
    }
    if (slots_ == displayed && enabled_ == enabled) return;
    slots_ = displayed;
    enabled_ = enabled;
    pressed_slot_ = -1;
    for (int slot = 0; slot < config::kPotionSlotCount; ++slot) UpdateSlot(slot);
    UpdateTooltip();
}

void PotionLayer::SetOnSelect(std::function<void(int, PotionId)> on_select) {
    on_select_ = std::move(on_select);
}

std::optional<Rect> PotionLayer::GetSlotWorldBounds(int slot_index) const {
    if (slot_index < 0 || slot_index >= config::kPotionSlotCount) return std::nullopt;
    return RectApplyAffineTransform(SlotRect(slot_index), getNodeToWorldAffineTransform());
}

int PotionLayer::SlotAt(const Vec2& world) const {
    const Vec2 point = convertToNodeSpace(world);
    for (int slot = 0; slot < config::kPotionSlotCount; ++slot) {
        if (SlotRect(slot).containsPoint(point)) return slot;
    }
    return -1;
}

bool PotionLayer::IsShown() const {
    for (auto* node = static_cast<const Node*>(this); node; node = node->getParent()) {
        if (!node->isVisible()) return false;
    }
    return true;
}

void PotionLayer::SetHoveredSlot(int slot) {
    if (hovered_slot_ == slot) return;
    const int previous = std::exchange(hovered_slot_, slot);
    if (previous >= 0) UpdateSlot(previous);
    if (slot >= 0) UpdateSlot(slot);
    UpdateTooltip();
}

void PotionLayer::ClearPress() {
    const int slot = std::exchange(pressed_slot_, -1);
    if (slot >= 0) UpdateSlot(slot);
}

void PotionLayer::UpdateSlot(int slot) {
    auto& view = views_[slot];
    const PotionId id = slots_[slot];
    const bool hovered = slot == hovered_slot_;
    view.frame->clear();
    view.icon->setVisible(id != 0 && icons_);
    if (id == 0) {
        DrawEmptySlot(*view.frame, hovered ? Color(139, 156, 164) : Color(82, 101, 112));
        return;
    }

    Color4F fill = Color(18, 38, 49);
    Color4F edge = Color(135, 118, 87);
    if (!enabled_) {
        fill = Color(17, 29, 37);
        edge = hovered ? Color(139, 156, 164) : Color(89, 97, 106);
    } else if (hovered || slot == pressed_slot_) {
        fill = slot == pressed_slot_ ? Color(12, 33, 39) : Color(22, 51, 60);
        edge = Color(131, 206, 187);
    }
    DrawPanel(*view.frame, kSlotWidth, kSlotHeight, fill, edge);
    if (icons_) {
        const Rect pixels((id - 1) * kIconWidth, enabled_ ? 0 : kIconHeight, kIconWidth, kIconHeight);
        view.icon->setTextureRect(CC_RECT_PIXELS_TO_POINTS(pixels));
        view.icon->setScale(2 * Director::getInstance()->getContentScaleFactor());
    }
}

void PotionLayer::UpdateTooltip() {
    tooltip_->setVisible(hovered_slot_ >= 0);
    if (hovered_slot_ < 0) return;

    const auto* info = FindInfo(slots_[hovered_slot_]);
    tooltip_title_->setString(info ? info->name : "空药水槽");
    tooltip_effect_->setString(info ? info->description : "此槽尚未装备药水");
    tooltip_action_->setVisible(info != nullptr);
    if (info) {
        const char* action = "对自己使用";
        if (!enabled_) action = "暂不可用";
        else if (info->target == TargetType::SingleEnemy) action = "选择一个敌人";
        tooltip_action_->setString(action);
    }

    const float title_height = tooltip_title_->getContentSize().height;
    const float effect_height = tooltip_effect_->getContentSize().height;
    const float action_height = info ? tooltip_action_->getContentSize().height : 0;
    const float width = std::min(kTooltipMaxWidth, 2 * kTooltipPadding + std::max({
        tooltip_title_->getContentSize().width, tooltip_effect_->getContentSize().width,
        info ? tooltip_action_->getContentSize().width : 0.0f}));
    const float height = 17 + title_height + 4 + effect_height + (info ? 4 + action_height : 0);
    tooltip_->setContentSize({width, height});
    const Vec2 visible_origin = Director::getInstance()->getVisibleOrigin();
    const float left = std::max(0.0f, convertToNodeSpace(visible_origin + Vec2(kTooltipMinX, 0)).x);
    tooltip_->setPosition(left, -height - 6);
    tooltip_title_->setPosition(kTooltipPadding, height - 8);
    tooltip_effect_->setPosition(kTooltipPadding, height - 12 - title_height);
    tooltip_action_->setPosition(kTooltipPadding, height - 16 - title_height - effect_height);
    tooltip_frame_->clear();
    DrawPanel(*tooltip_frame_, width, height, Color(10, 25, 37, 247), Color(79, 120, 119));
    tooltip_frame_->drawSegment({1, 2}, {1, height - 2}, 1, Color(131, 200, 182));
}
