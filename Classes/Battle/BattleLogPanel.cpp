#include "BattleLogPanel.h"
#include "UI/UIHelper.h"

#include <algorithm>

USING_NS_CC;

namespace
{
    constexpr float kPanelWidth = 300.0f;

    constexpr float kPanelHeight = 320.0f;

    constexpr float kScrollWidth = 280.0f;

    constexpr float kScrollHeight = 260.0f;

    constexpr float kLineSpacing = 8.0f;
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
        Color4B(12, 20, 32, 238),
        kPanelWidth,
        kPanelHeight);

    addChild(background_);

    toggle_button_ = ui_helper::CreateButton(
        "展开战斗日志",
        Size(180, 42),
        [this]()
        {
            ToggleCollapsed();
        });

    toggle_button_->setPosition(
        Vec2(kPanelWidth - 90, 21));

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
        ? "展开战斗日志"
        : "收起战斗日志");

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

    std::vector<Label*> labels;

    float total_height = 10.0f;

    for (const auto& line : lines)
    {
        auto label = ui_helper::CreateLabel(
            line,
            16,
            Color4B(225, 226, 235, 255));

        label->setAnchorPoint(Vec2(0, 1));

        label->setDimensions(
            kScrollWidth - 16,
            0);

        label->setAlignment(
            TextHAlignment::LEFT,
            TextVAlignment::TOP);

        total_height +=
            label->getContentSize().height +
            kLineSpacing;

        labels.push_back(label);
    }

    total_height = std::max(
        total_height,
        kScrollHeight);

    scroll_view_->setInnerContainerSize(
        Size(kScrollWidth, total_height));

    float y = total_height - 5.0f;

    for (auto label : labels)
    {
        label->setPosition(5, y);

        scroll_view_->addChild(label);

        y -= label->getContentSize().height +
            kLineSpacing;
    }

    scroll_view_->jumpToBottom();
}