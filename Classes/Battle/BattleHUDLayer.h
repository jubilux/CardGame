#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"

#include <array>
#include <functional>

class BattleHUDLayer : public cocos2d::Layer
{
public:
    CREATE_FUNC(BattleHUDLayer);

    bool init() override;

    void Refresh(
        const BattleSnapshot& snapshot,
        PlayerId local_player_id);

    void SetCallbacks(
        std::function<void()> on_end_turn,
        std::function<void()> on_menu,
        std::function<void()> on_restart);

private:
    void CreateBackground();

    void CreateLabels();

    void CreateButtons();

    cocos2d::Label* round_label_ = nullptr;

    cocos2d::Label* turn_label_ = nullptr;

    std::array<cocos2d::Label*, 2> player_labels_{};

    cocos2d::Label* draw_label_ = nullptr;

    cocos2d::Label* discard_label_ = nullptr;

    cocos2d::ui::Button* end_turn_button_ = nullptr;

    cocos2d::ui::Button* menu_button_ = nullptr;

    cocos2d::ui::Button* restart_button_ = nullptr;

    std::function<void()> on_end_turn_;

    std::function<void()> on_menu_;

    std::function<void()> on_restart_;
};