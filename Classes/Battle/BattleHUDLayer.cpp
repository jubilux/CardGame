#include "BattleHUDLayer.h"
#include "UI/UIHelper.h"

#include <string>
#include <utility>
#include <cmath>

USING_NS_CC;

bool BattleHUDLayer::init()
{
    if (!Layer::init())
    {
        return false;
    }

    setContentSize(Size(1280, 720));

    CreateBackground();

    CreatePileIcons();

    CreateEnergyOrb();

    CreateLabels();

    CreateButtons();

    return true;
}

void BattleHUDLayer::CreateBackground()
{
    // =====================================
    // 顶部半透明背景
    // =====================================

    auto background = LayerColor::create(
        Color4B(8, 14, 24, 218),
        1280,
        66);

    background->setPosition(0, 654);

    addChild(background, -2);

    auto decoration = DrawNode::create();

    addChild(decoration, -1);

    const Color4F gold(
        0.78f, 0.63f, 0.34f, 0.95f);

    const Color4F darkGold(
        0.38f, 0.29f, 0.15f, 0.90f);

    // 底部阴影
    decoration->drawSolidRect(
        Vec2(0, 647),
        Vec2(1280, 654),
        Color4F(0, 0, 0, 0.20f));

    // 底部金色主线
    decoration->drawSegment(
        Vec2(0, 654),
        Vec2(1280, 654),
        1.3f,
        gold);

    // 内侧装饰线
    decoration->drawSegment(
        Vec2(0, 658),
        Vec2(1280, 658),
        0.6f,
        darkGold);

    // 回合区域分隔线
    decoration->drawSegment(
        Vec2(182, 664),
        Vec2(182, 710),
        0.8f,
        gold);

    // 操作按钮区域分隔线
    decoration->drawSegment(
        Vec2(955, 664),
        Vec2(955, 710),
        0.8f,
        gold);

    // 绘制菱形装饰
    auto diamond =
        [decoration, gold](float x, float y)
        {
            Vec2 points[] =
            {
                Vec2(x, y + 5),
                Vec2(x + 4, y),
                Vec2(x, y - 5),
                Vec2(x - 4, y)
            };

            decoration->drawSolidPoly(
                points,
                4,
                gold);
        };

    diamond(182, 687);
    diamond(955, 687);

    diamond(640, 654);
}

void BattleHUDLayer::CreateLabels()
{
    // =====================================
    // 回合数
    // =====================================

    round_label_ = ui_helper::CreateLabel(
        "第 1 回合",
        22,
        Color4B(255, 221, 150, 255));

    round_label_->setPosition(90, 700);

    round_label_->enableShadow(
        Color4B(0, 0, 0, 230),
        Size(2, -2),
        2);

    addChild(round_label_, 2);

    // =====================================
    // 当前行动方
    // =====================================

    turn_label_ = ui_helper::CreateLabel(
        "准备中",
        16,
        Color4B(130, 238, 183, 255));

    turn_label_->setPosition(90, 673);

    addChild(turn_label_, 2);

    // =====================================
    // 玩家状态
    // =====================================

    for (int i = 0; i < 2; ++i)
    {
        player_labels_[i] =
            ui_helper::CreateLabel(
                "",
                16,
                Color4B::WHITE);

        player_labels_[i]->setAnchorPoint(
            Vec2(0.0f, 0.5f));

        player_labels_[i]->setPosition(
            210,
            700 - i * 26);

        player_labels_[i]->enableShadow(
            Color4B(0, 0, 0, 220),
            Size(1, -1),
            1);

        addChild(player_labels_[i], 2);
    }

    // =====================================
    // 抽牌堆数量
    // =====================================

    draw_label_ = ui_helper::CreateLabel(
        "0",
        23,
        Color4B(224, 242, 255, 255));

    draw_label_->setPosition(73, 66);

    draw_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    addChild(draw_label_, 4);

    auto drawTitle = ui_helper::CreateLabel(
        "抽牌堆",
        16,
        Color4B(170, 215, 255, 255));

    drawTitle->setPosition(73, 20);

    addChild(drawTitle, 4);

    // =====================================
    // 弃牌堆数量
    // =====================================

    discard_label_ = ui_helper::CreateLabel(
        "0",
        23,
        Color4B(255, 225, 200, 255));

    discard_label_->setPosition(1185, 165);

    discard_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    addChild(discard_label_, 4);

    auto discardTitle = ui_helper::CreateLabel(
        "弃牌堆",
        16,
        Color4B(220, 195, 180, 255));

    discardTitle->setPosition(1185, 119);

    addChild(discardTitle, 4);
}

void BattleHUDLayer::CreateButtons()
{
    menu_button_ = ui_helper::CreateButton(
        "返回菜单",
        Size(120, 38),
        [this]()
        {
            if (on_menu_)
            {
                on_menu_();
            }
        });

    menu_button_->setPosition(Vec2(1040, 687));
    menu_button_->setTitleFontSize(18);

    addChild(menu_button_);

    restart_button_ = ui_helper::CreateButton(
        "重新开始",
        Size(120, 38),
        [this]()
        {
            if (on_restart_)
            {
                on_restart_();
            }
        });

    restart_button_->setPosition(Vec2(1195, 687));
    restart_button_->setTitleFontSize(18);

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

    end_turn_button_->setPosition(Vec2(1185, 60));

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
    // =====================================
    // 回合数
    // =====================================

    round_label_->setString(
        "第 " +
        std::to_string(snapshot.round) +
        " 回合");

    my_turn_ =
        snapshot.phase == BattlePhase::PlayerTurn &&
        snapshot.active_player_id == local_player_id;

    // =====================================
    // 当前行动方
    // =====================================

    switch (snapshot.phase)
    {
        case BattlePhase::Preparing:

            turn_label_->setString("战斗准备");

            break;

        case BattlePhase::PlayerTurn:

            if (my_turn_)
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

    if (snapshot.phase == BattlePhase::Defeat ||
        snapshot.phase == BattlePhase::EnemyTurn)
    {
        turn_label_->setTextColor(
            Color4B(255, 110, 95, 255));
    }
    else if (my_turn_)
    {
        turn_label_->setTextColor(
            Color4B(120, 235, 170, 255));
    }
    else
    {
        turn_label_->setTextColor(
            Color4B(255, 205, 125, 255));
    }

    // =====================================
    // 清空旧信息
    // =====================================

    for (auto* label : player_labels_)
    {
        label->setVisible(false);
    }

    draw_label_->setString("0");

    discard_label_->setString("0");

    int currentEnergy = 0;

    const bool singlePlayer =
        snapshot.players.size() == 1;

    // =====================================
    // 刷新玩家状态
    // =====================================

    for (std::size_t i = 0;
        i < snapshot.players.size() &&
        i < player_labels_.size();
        ++i)
    {
        const auto& player =
            snapshot.players[i];

        const bool local =
            player.id == local_player_id;

        std::string text;

        // 单人模式不显示 P1 和 [自己]
        if (!singlePlayer)
        {
            text = "P" +
                std::to_string(player.id);

            if (local)
            {
                text += " [自己]";
            }

            text += "      ";
        }

        text +=
            "生命  " +
            std::to_string(player.hp) +
            " / " +
            std::to_string(player.max_hp);

        text +=
            "        护盾  " +
            std::to_string(player.block);

        text +=
            "        中毒  " +
            std::to_string(player.poison);

        // 双人模式保留每位玩家的能量信息
        if (!singlePlayer)
        {
            text +=
                "        能量  " +
                std::to_string(player.energy);
        }

        if (player.hp <= 0)
        {
            text += "    已阵亡";
        }

        auto* label = player_labels_[i];

        label->setVisible(true);

        label->setString(text);

        // 单人模式垂直居中
        if (singlePlayer)
        {
            label->setPosition(215, 687);
        }
        else
        {
            label->setPosition(
                205,
                700 - static_cast<float>(i) * 26);
        }

        // 玩家状态颜色
        if (player.hp <= 0)
        {
            label->setTextColor(
                Color4B(140, 140, 140, 255));
        }
        else if (player.max_hp > 0 &&
            player.hp * 4 <= player.max_hp)
        {
            // 低于或等于四分之一生命时显示红色
            label->setTextColor(
                Color4B(255, 125, 110, 255));
        }
        else if (local)
        {
            label->setTextColor(
                Color4B(255, 227, 168, 255));
        }
        else
        {
            label->setTextColor(
                Color4B(210, 220, 235, 255));
        }

        // =====================================
        // 本地玩家的能量与牌堆
        // =====================================

        if (local)
        {
            currentEnergy = player.energy;

            draw_label_->setString(
                std::to_string(player.draw_count));

            discard_label_->setString(
                std::to_string(player.discard_count));
        }
    }

    UpdateEnergy(currentEnergy);

    UpdateEndTurnButton();
}

// =========================================
// 创建能量球
// =========================================

void BattleHUDLayer::CreateEnergyOrb()
{
    energy_root_ = Node::create();

    energy_root_->setPosition(
        Vec2(73, 177));

    addChild(energy_root_, 5);

    // =====================================
    // 外层蓝色光晕
    // =====================================

    auto glow = DrawNode::create();

    glow->drawSolidCircle(
        Vec2::ZERO,
        53,
        0,
        64,
        Color4F(0.12f, 0.55f, 1.0f, 0.08f));

    glow->drawSolidCircle(
        Vec2::ZERO,
        47,
        0,
        64,
        Color4F(0.15f, 0.65f, 1.0f, 0.15f));

    energy_root_->addChild(glow, 0);

    // 光晕呼吸
    auto breathe = Sequence::create(

        EaseSineInOut::create(
            ScaleTo::create(1.3f, 1.12f)),

        EaseSineInOut::create(
            ScaleTo::create(1.3f, 1.0f)),

        nullptr);

    glow->runAction(
        RepeatForever::create(breathe));

    // =====================================
    // 金色金属外框
    // =====================================

    auto frame = DrawNode::create();

    frame->drawSolidCircle(
        Vec2::ZERO,
        42,
        0,
        64,
        Color4F(0.10f, 0.07f, 0.04f, 1.0f));

    frame->drawSolidCircle(
        Vec2::ZERO,
        40,
        0,
        64,
        Color4F(0.72f, 0.51f, 0.22f, 1.0f));

    frame->drawSolidCircle(
        Vec2::ZERO,
        37,
        0,
        64,
        Color4F(0.22f, 0.15f, 0.08f, 1.0f));

    frame->drawCircle(
        Vec2::ZERO,
        39,
        0,
        64,
        false,
        Color4F(1.0f, 0.85f, 0.48f, 1.0f));

    energy_root_->addChild(frame, 1);

    // =====================================
    // 外环装饰
    // =====================================

    constexpr float pi = 3.14159265f;

    for (int i = 0; i < 8; ++i)
    {
        const float angle =
            i * pi / 4.0f;

        const Vec2 direction(
            std::cos(angle),
            std::sin(angle));

        const Vec2 normal(
            -direction.y,
            direction.x);

        const Vec2 center =
            direction * 40.0f;

        Vec2 points[] =
        {
            center + direction * 6.0f,
            center + normal * 3.0f,
            center - direction * 3.0f,
            center - normal * 3.0f
        };

        frame->drawSolidPoly(
            points,
            4,
            Color4F(0.95f, 0.76f, 0.38f, 1.0f));
    }

    // =====================================
    // 能量球主体
    // =====================================

    energy_orb_ = DrawNode::create();

    energy_root_->addChild(energy_orb_, 2);

    // =====================================
    // 能量数字
    // =====================================

    energy_label_ = ui_helper::CreateLabel(
        "0",
        38,
        Color4B::WHITE);

    energy_label_->setPosition(0, 1);

    energy_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    energy_root_->addChild(energy_label_, 4);

    UpdateEnergy(0);
}

// =========================================
// 更新能量球
// =========================================

void BattleHUDLayer::UpdateEnergy(int energy)
{
    if (!energy_orb_ || !energy_label_)
    {
        return;
    }

    if (energy == last_energy_)
    {
        return;
    }

    const bool hasEnergy = energy > 0;

    energy_orb_->clear();

    // 深色底层
    energy_orb_->drawSolidCircle(
        Vec2::ZERO,
        35,
        0,
        64,
        hasEnergy
        ? Color4F(0.02f, 0.13f, 0.36f, 1.0f)
        : Color4F(0.10f, 0.12f, 0.16f, 1.0f));

    // 中间层
    energy_orb_->drawSolidCircle(
        Vec2(0, 1),
        31,
        0,
        64,
        hasEnergy
        ? Color4F(0.03f, 0.34f, 0.73f, 1.0f)
        : Color4F(0.19f, 0.21f, 0.25f, 1.0f));

    // 明亮内层
    energy_orb_->drawSolidCircle(
        Vec2(-3, 5),
        24,
        0,
        64,
        hasEnergy
        ? Color4F(0.08f, 0.56f, 0.95f, 0.90f)
        : Color4F(0.27f, 0.29f, 0.31f, 0.90f));

    // 左上角反光
    energy_orb_->drawSolidCircle(
        Vec2(-14, 18),
        7,
        0,
        32,
        Color4F(0.85f, 0.95f, 1.0f, 0.30f));

    // 内部边缘高光
    energy_orb_->drawCircle(
        Vec2::ZERO,
        34,
        0,
        64,
        false,
        hasEnergy
        ? Color4F(0.45f, 0.85f, 1.0f, 1.0f)
        : Color4F(0.45f, 0.45f, 0.48f, 1.0f));

    energy_label_->setString(
        std::to_string(energy));

    energy_label_->setTextColor(
        hasEnergy
        ? Color4B(255, 255, 255, 255)
        : Color4B(180, 185, 195, 255));

    // 能量变化时播放弹跳动画
    if (last_energy_ >= 0)
    {
        energy_root_->stopActionByTag(4101);

        energy_root_->setScale(1.0f);

        const float targetScale =
            energy > last_energy_
            ? 1.20f
            : 0.86f;

        auto pulse = Sequence::create(

            EaseSineOut::create(
                ScaleTo::create(
                    0.09f,
                    targetScale)),

            EaseBackOut::create(
                ScaleTo::create(
                    0.20f,
                    1.0f)),

            nullptr);

        pulse->setTag(4101);

        energy_root_->runAction(pulse);
    }

    last_energy_ = energy;
}

// =========================================
// 创建抽牌堆和弃牌堆图标
// =========================================

void BattleHUDLayer::CreatePileIcons()
{
    auto createPile =
        [this](
            const Vec2& position,
            const Color4F& fill,
            const Color4F& border)
        {
            auto root = Node::create();

            root->setPosition(position);

            addChild(root, 1);

            // 叠放三张卡背
            for (int i = 0; i < 3; ++i)
            {
                auto card = DrawNode::create();

                const float offset =
                    static_cast<float>(i - 1);

                card->setPosition(
                    Vec2(offset * 4.0f,
                        offset * 2.0f));

                card->setRotation(offset * 5.0f);

                // 卡牌阴影
                card->drawSolidRect(
                    Vec2(-23, -33),
                    Vec2(27, 31),
                    Color4F(0, 0, 0, 0.50f));

                // 卡牌主体
                card->drawSolidRect(
                    Vec2(-25, -32),
                    Vec2(25, 32),
                    fill);

                // 外边框
                card->drawRect(
                    Vec2(-25, -32),
                    Vec2(25, 32),
                    border);

                // 内边框
                card->drawRect(
                    Vec2(-21, -28),
                    Vec2(21, 28),
                    Color4F(
                        border.r,
                        border.g,
                        border.b,
                        0.65f));

                // 中心菱形纹样
                Vec2 diamond[] =
                {
                    Vec2(0, 22),
                    Vec2(15, 0),
                    Vec2(0, -22),
                    Vec2(-15, 0)
                };

                card->drawPoly(
                    diamond,
                    4,
                    true,
                    Color4F(
                        border.r,
                        border.g,
                        border.b,
                        0.65f));

                // 中央数字底色
                card->drawSolidCircle(
                    Vec2::ZERO,
                    15,
                    0,
                    32,
                    Color4F(
                        0.02f,
                        0.04f,
                        0.08f,
                        0.88f));

                root->addChild(card, i);
            }
        };

    // 左侧抽牌堆
    createPile(
        Vec2(73, 66),
        Color4F(0.06f, 0.17f, 0.31f, 1.0f),
        Color4F(0.52f, 0.79f, 1.0f, 1.0f));

    // 右侧弃牌堆
    createPile(
        Vec2(1185, 165),
        Color4F(0.23f, 0.10f, 0.11f, 1.0f),
        Color4F(0.85f, 0.62f, 0.44f, 1.0f));
}

// =========================================
// 接收战斗动画状态
// =========================================

void BattleHUDLayer::SetAnimationBusy(bool busy)
{
    if (animation_busy_ == busy)
    {
        return;
    }

    animation_busy_ = busy;

    UpdateEndTurnButton();
}


// =========================================
// 更新结束回合按钮
// =========================================

void BattleHUDLayer::UpdateEndTurnButton()
{
    if (!end_turn_button_)
    {
        return;
    }

    const bool enabled =
        my_turn_ && !animation_busy_;

    end_turn_button_->setEnabled(enabled);

    end_turn_button_->setBright(enabled);

    end_turn_button_->setOpacity(
        enabled ? 255 : 135);
}
