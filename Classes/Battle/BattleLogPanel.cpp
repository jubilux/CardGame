#include "BattleLogPanel.h"
#include "UI/UIHelper.h"

#include <algorithm>

USING_NS_CC;

namespace
{
    constexpr float kPanelWidth = 300.0f;

    constexpr float kPanelHeight = 380.0f;

    constexpr float kScrollWidth = 280.0f;

    constexpr float kScrollHeight = 285.0f;

    constexpr float kLineSpacing = 9.0f;

    Color4B LogColor(const std::string& line)
    {
        auto has = [&line](const char* word) {
            return line.find(word) != std::string::npos;
            };
        if (has("战斗胜利")) return Color4B(105, 245, 175, 255);
        if (has("战斗失败")) return Color4B(255, 90, 85, 255);
        if (has("━━") || has("战斗开始")) return Color4B(255, 218, 135, 255);
        if (has("使用了")) return Color4B(245, 245, 255, 255);
        if (has("狂暴")) return Color4B(255, 125, 45, 255);
        if (has("已被击败") || has("已阵亡")) return Color4B(175, 175, 185, 255);
        if (has("中毒") || has("毒素")) return Color4B(140, 235, 105, 255);
        if (has("护盾") || has("抵挡") || has("防御")) return Color4B(115, 200, 255, 255);
        if (has("能量")) return Color4B(255, 218, 95, 255);
        if (has("伤害")) return Color4B(255, 120, 110, 255);
        if (has("攻击") || has("重击")) return Color4B(255, 165, 130, 255);
        if (has("的回合")) return Color4B(115, 235, 205, 255);
        if (has("结束回合")) return Color4B(155, 170, 190, 255);
        return Color4B(215, 225, 240, 255);
    }
}

bool BattleLogPanel::init()
{
    if (!Node::init())
    {
        return false;
    }

    setContentSize(
        Size(kPanelWidth, kPanelHeight));

    background_ = LayerColor::create(
        Color4B(5, 12, 23, 240),
        kPanelWidth,
        kPanelHeight);

    addChild(background_);

    // 装饰与标题跟随背景一起收起，按钮始终可用。
    auto* frame = DrawNode::create();
    const Color4F gold(0.78f, 0.63f, 0.35f, 0.95f);
    frame->drawRect(Vec2::ZERO, Vec2(kPanelWidth, kPanelHeight), gold);
    frame->drawRect(Vec2(4, 4), Vec2(kPanelWidth - 4, kPanelHeight - 4),
        Color4F(0.48f, 0.39f, 0.22f, 0.65f));
    frame->drawSegment(Vec2(15, kPanelHeight - 42),
        Vec2(kPanelWidth - 15, kPanelHeight - 42), 0.8f, gold);
    frame->drawSegment(Vec2(15, 47), Vec2(kPanelWidth - 15, 47), 0.7f, gold);
    background_->addChild(frame, 1);

    auto* title = ui_helper::CreateLabel("战斗记录", 21, Color4B(255, 220, 145, 255));
    title->setPosition(Vec2(kPanelWidth * 0.5f, kPanelHeight - 22));
    title->enableShadow(Color4B::BLACK, Size(1, -1), 1);
    background_->addChild(title, 2);

    toggle_button_ = ui_helper::CreateButton(
        "战斗日志",
        Size(112, 34),
        [this]()
        {
            ToggleCollapsed();
        });

    toggle_button_->setTitleFontSize(16);

    toggle_button_->setPosition(
        Vec2(kPanelWidth - 56, 21));

    addChild(toggle_button_, 2);

    scroll_view_ = ui::ScrollView::create();

    scroll_view_->setDirection(
        ui::ScrollView::Direction::VERTICAL);

    scroll_view_->setContentSize(
        Size(kScrollWidth, kScrollHeight));

    scroll_view_->setInnerContainerSize(
        Size(kScrollWidth, kScrollHeight));

    scroll_view_->setPosition(Vec2(10, 50));

    scroll_view_->setBounceEnabled(true);

    scroll_view_->setScrollBarEnabled(true);

    scroll_view_->setClippingEnabled(true);

    addChild(scroll_view_, 1);

    background_->setVisible(false);

    scroll_view_->setVisible(false);

    return true;
}

void BattleLogPanel::ToggleCollapsed()
{
    collapsed_ = !collapsed_;

    background_->setVisible(!collapsed_);

    scroll_view_->setVisible(!collapsed_);

    toggle_button_->setTitleText(
        collapsed_
        ? "战斗日志"
        : "收起日志");

    if (!collapsed_)
    {
        scroll_view_->jumpToBottom();
    }
}

void BattleLogPanel::Refresh(
    const std::vector<std::string>& lines)
{
    if (cached_lines_ == lines)
    {
        return;
    }

    cached_lines_ = lines;

    scroll_view_->removeAllChildren();

    struct Row {
        Label* label;
        float height;
    };
    std::vector<Row> rows;
    rows.reserve(lines.size());
    float total = 12.0f;
    for (const auto& line : lines)
    {
        if (line.empty()) continue;
        const bool centered = line.find("━━") == 0 ||
            line == "战斗胜利！" || line == "战斗失败" || line == "战斗开始";
        auto* label = ui_helper::CreateLabel(line, centered ? 18.0f : 15.0f, LogColor(line));
        if (!label) continue;
        label->setAnchorPoint(Vec2(0, 1));
        label->setDimensions(kScrollWidth - 20, 0);
        label->setAlignment(centered ? TextHAlignment::CENTER : TextHAlignment::LEFT,
            TextVAlignment::TOP);
        label->enableShadow(Color4B(0, 0, 0, 180), Size(1, -1), 1);
        const float height = label->getContentSize().height +
            (centered ? 15.0f : kLineSpacing);
        rows.push_back({ label, height });
        total += height;
    }
    total = std::max(total, kScrollHeight);
    scroll_view_->setInnerContainerSize(Size(kScrollWidth, total));
    float y = total - 6.0f;
    for (const auto& row : rows)
    {
        row.label->setPosition(Vec2(8, y));
        scroll_view_->addChild(row.label);
        y -= row.height;
    }
    scroll_view_->jumpToBottom();
}
