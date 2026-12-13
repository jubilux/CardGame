#include "BattleHUDLayer.h"
#include "UI/UIHelper.h"

#include <string>
#include <utility>

USING_NS_CC;

bool BattleHUDLayer::init()
{
    if (!Layer::init())
    {
        return false;
    }

    setContentSize(Size(1280, 720));

    CreateBackground();
    CreateLabels();
    CreateButtons();

    return true;
}

void BattleHUDLayer::CreateBackground()
{
    auto background = LayerColor::create(
        Color4B(16, 25, 39, 235),
        1280,
        88);

    background->setPosition(0, 632);

    addChild(background, -1);

    auto border = DrawNode::create();

    border->drawSegment(
        Vec2(0, 632),
        Vec2(1280, 632),
        1.5f,
        Color4F(0.78f, 0.64f, 0.35f, 1.0f));

    addChild(border);
}

void BattleHUDLayer::CreateLabels()
{
    round_label_ = ui_helper::CreateLabel(
        "第 1 回合",
        26,
        Color4B(255, 218, 135, 255));

    round_label_->setPosition(95, 691);

    addChild(round_label_);

    turn_label_ = ui_helper::CreateLabel(
        "准备中",
        19,
        Color4B::WHITE);

    turn_label_->setPosition(95, 656);

    addChild(turn_label_);

    for (int i = 0; i < 2; ++i)
    {
        player_labels_[i] = ui_helper::CreateLabel(
            "",
            18,
            Color4B::WHITE);

        player_labels_[i]->setAnchorPoint(
            Vec2(0.0f, 0.5f));

        player_labels_[i]->setPosition(
            205,
            693 - i * 35);

        addChild(player_labels_[i]);
    }

    draw_label_ = ui_helper::CreateLabel(
        "抽牌堆 0",
        21,
        Color4B(170, 215, 255, 255));

    draw_label_->setPosition(76, 105);

    addChild(draw_label_);

    discard_label_ = ui_helper::CreateLabel(
        "弃牌堆 0",
        21,
        Color4B(205, 205, 215, 255));

    discard_label_->setPosition(1185, 140);

    addChild(discard_label_);
}

void BattleHUDLayer::CreateButtons()
{
    menu_button_ = ui_helper::CreateButton(
        "返回菜单",
        Size(132, 48),
        [this]()
        {
            if (on_menu_)
            {
                on_menu_();
            }
        });

    menu_button_->setPosition(Vec2(1040, 676));

    addChild(menu_button_);

    restart_button_ = ui_helper::CreateButton(
        "重新开始",
        Size(132, 48),
        [this]()
        {
            if (on_restart_)
            {
                on_restart_();
            }
        });

    restart_button_->setPosition(Vec2(1195, 676));

    addChild(restart_button_);

    end_turn_button_ = ui_helper::CreateButton(
        "结束回合",
        Size(158, 58),
        [this]()
        {
            if (on_end_turn_)
            {
                on_end_turn_();
            }
        });

    end_turn_button_->setPosition(Vec2(1185, 76));

    addChild(end_turn_button_);
}

void BattleHUDLayer::SetCallbacks(
    std::function<void()> on_end_turn,
    std::function<void()> on_menu,
    std::function<void()> on_restart)
{
    on_end_turn_ = std::move(on_end_turn);

    on_menu_ = std::move(on_menu);

    on_restart_ = std::move(on_restart);
}

void BattleHUDLayer::Refresh(
    const BattleSnapshot& snapshot,
    PlayerId local_player_id)
{
    round_label_->setString(
        "第 " + std::to_string(snapshot.round) + " 回合");

    const bool my_turn =
        snapshot.phase == BattlePhase::PlayerTurn &&
        snapshot.active_player_id == local_player_id;

    switch (snapshot.phase)
    {
        case BattlePhase::Preparing:
            turn_label_->setString("战斗准备");
            break;

        case BattlePhase::PlayerTurn:
            if (my_turn)
            {
                turn_label_->setString("你的回合");
            }
            else
            {
                turn_label_->setString(
                    "玩家 " +
                    std::to_string(snapshot.active_player_id) +
                    " 的回合");
            }
            break;

        case BattlePhase::EnemyTurn:
            turn_label_->setString("敌方回合");
            break;

        case BattlePhase::Victory:
            turn_label_->setString("战斗胜利");
            break;

        case BattlePhase::Defeat:
            turn_label_->setString("战斗失败");
            break;
    }

    turn_label_->setTextColor(
        my_turn
        ? Color4B(120, 235, 170, 255)
        : Color4B(255, 205, 125, 255));

    for (auto label : player_labels_)
    {
        label->setVisible(false);
    }

    draw_label_->setString("抽牌堆 0");

    discard_label_->setString("弃牌堆 0");

    for (std::size_t i = 0;
        i < snapshot.players.size() &&
        i < player_labels_.size();
        ++i)
    {
        const auto& player = snapshot.players[i];

        std::string text =
            "P" + std::to_string(player.id);

        if (player.id == local_player_id)
        {
            text += " [自己]";
        }

        text +=
            "    生命 " +
            std::to_string(player.hp) +
            "/" +
            std::to_string(player.max_hp) +
            "    护盾 " +
            std::to_string(player.block) +
            "    中毒 " +
            std::to_string(player.poison) +
            "    能量 " +
            std::to_string(player.energy);

        if (player.hp <= 0)
        {
            text += "    已阵亡";
        }

        auto label = player_labels_[i];

        label->setVisible(true);

        label->setString(text);

        if (player.hp <= 0)
        {
            label->setTextColor(
                Color4B(140, 140, 140, 255));
        }
        else if (player.id == snapshot.active_player_id)
        {
            label->setTextColor(
                Color4B(255, 222, 145, 255));
        }
        else
        {
            label->setTextColor(Color4B::WHITE);
        }

        if (player.id == local_player_id)
        {
            draw_label_->setString(
                "抽牌堆 " +
                std::to_string(player.draw_count));

            discard_label_->setString(
                "弃牌堆 " +
                std::to_string(player.discard_count));
        }
    }

    end_turn_button_->setEnabled(my_turn);

    end_turn_button_->setBright(my_turn);

    end_turn_button_->setOpacity(
        my_turn ? 255 : 125);
}