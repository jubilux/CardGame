#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"
#include "ui/UIScrollView.h"

#include <string>
#include <vector>

class BattleLogPanel : public cocos2d::Node
{
public:
    CREATE_FUNC(BattleLogPanel);

    bool init() override;

    void Refresh(
        const std::vector<std::string>& lines);

    void ToggleCollapsed();

private:
    bool collapsed_ = true;

    cocos2d::LayerColor* background_ = nullptr;

    cocos2d::ui::Button* toggle_button_ = nullptr;

    cocos2d::ui::ScrollView* scroll_view_ = nullptr;

    std::vector<std::string> cached_lines_;
};