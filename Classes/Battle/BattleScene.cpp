#include "BattleScene.h"

#include "BattleHUDLayer.h"
#include "BattleLogPanel.h"

#include "Cards/CardFactory.h"
#include "Cards/Character.h"
#include "Cards/HandLayer.h"
#include "Cards/RelicLayer.h"

#include "Adventure/EnemyView.h"

#include "UI/UIHelper.h"

#include <algorithm>
#include <new>
#include <utility>
#include <string>
#include <cmath>

USING_NS_CC;

BattleScene* BattleScene::CreateScene()
{
    BattleSetup setup;
    setup.players.resize(1);
    setup.players.front().deck = { 1, 2, 3, 5, 10 };
    setup.enemy_kinds = { 1, 4 };
    setup.seed = 12345;
    return CreateScene(setup);
}

BattleScene* BattleScene::CreateScene(const BattleSetup& setup)
{
    auto scene = new (std::nothrow) BattleScene();

    if (scene && scene->InitWithSetup(setup))
    {
        scene->autorelease();

        return scene;
    }

    delete scene;

    return nullptr;
}

bool BattleScene::InitWithSetup(const BattleSetup& setup)
{
    if (!Scene::init() || !battle_.StartBattle(setup).IsOk()) return false;
    setup_ = setup;

    CreateBackground();

    if (!CreateBattleAreas()) return false;

    CreateHUD();

    RefreshFromSnapshot();

    scheduleUpdate();

    return true;
}

void BattleScene::CreateBackground()
{
    // 默认背景，防止图片加载失败
    auto* fallback = LayerGradient::create(
        Color4B(29, 49, 70, 255),
        Color4B(10, 17, 29, 255));

    fallback->setContentSize(
        Size(1280, 720));

    addChild(fallback, -20);

    // 战斗背景图片
    const std::string path =
        "res/backgrounds/harbor.png";

    if (FileUtils::getInstance()
        ->isFileExist(path))
    {
        auto* background =
            Sprite::create(path);

        if (background)
        {
            const auto size =
                background->getContentSize();

            if (size.width > 0 &&
                size.height > 0)
            {
                const float scale_x =
                    1280.0f / size.width;

                const float scale_y =
                    720.0f / size.height;

                background->setScale(
                    std::max(scale_x, scale_y));

                background->setAnchorPoint(
                    Vec2(0.5f, 0.5f));

                background->setPosition(
                    Vec2(640, 360));

                addChild(background, -15);
            }
        }
    }
    else
    {
        CCLOG(
            "Battle background not found: %s",
            path.c_str());
    }

    // 轻微压暗整体背景，突出角色
    auto* mask = LayerColor::create(
        Color4B(5, 12, 25, 28),
        1280,
        720);

    addChild(mask, -10);

    // 手牌区域渐变阴影
    auto* hand_shadow =
        LayerGradient::create(
            Color4B(3, 8, 18, 235),
            Color4B(3, 8, 18, 0),
            Vec2(0, 1));

    hand_shadow->setContentSize(
        Size(1280, 270));

    hand_shadow->setPosition(
        Vec2::ZERO);

    addChild(hand_shadow, -5);
}

bool BattleScene::CreateBattleAreas()
{
    player_area_ = Node::create();

    addChild(player_area_, 1);

    enemy_area_ = Node::create();

    addChild(enemy_area_, 1);

    hand_layer_ = HandLayer::create();
    if (!hand_layer_) return false;

    hand_layer_->setContentSize(
        Size(920, 210));

    hand_layer_->setPosition(
        Vec2(145, 0));

    addChild(hand_layer_, 3);

    // 创建遗物栏
    relic_layer_ = new (std::nothrow) RelicLayer();

    if (!relic_layer_)
    {
        return false;
    }

    if (!relic_layer_->init())
    {
        delete relic_layer_;
        relic_layer_ = nullptr;
        return false;
    }

    relic_layer_->autorelease();

    // 设置遗物栏大小
    relic_layer_->setContentSize(
        Size(390, 55));

    // 设置遗物栏位置
    relic_layer_->setPosition(
        Vec2(25, 570));

    // 遗物说明框需要显示在手牌上方
    addChild(relic_layer_, 9);

    continue_button_ = ui_helper::CreateButton(
        "继续",
        Size(132, 44),
        [this]()
        {
            if (!finish_ || !snapshot_.IsFinished())
                return;

            continue_button_->setEnabled(false);

            finish_(snapshot_);
        });

    continue_button_->setPosition(Vec2(820, 244));
    continue_button_->setVisible(false);

    addChild(continue_button_, 6);

    hint_label_ = ui_helper::CreateLabel(
        "",
        19,
        Color4B(255, 225, 150, 255));

    hint_label_->setPosition(640, 244);

    hint_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        1);

    hint_label_->enableOutline(
        Color4B(5, 12, 20, 230),
        1);

    addChild(hint_label_, 5);

    aim_ = DrawNode::create();

    addChild(aim_, 8);

    // 创建战斗数值飘字层
    floating_layer_ = Node::create();

    if (!floating_layer_)
    {
        return false;
    }

    floating_layer_->setPosition(Vec2::ZERO);

    addChild(floating_layer_, 7);

    BindDrag();

    return true;
}

void BattleScene::CreateHUD()
{
    hud_layer_ = BattleHUDLayer::create();

    hud_layer_->SetCallbacks(
        [this]()
        {
            OnEndTurn();
        },
        [this]()
        {
            OnReturnToMenu();
        },
        [this]()
        {
            OnRestart();
        });

    addChild(hud_layer_, 10);

    log_panel_ = BattleLogPanel::create();

    log_panel_->setPosition(965, 223);

    addChild(log_panel_, 15);
}

void BattleScene::RefreshFromSnapshot()
{
    CancelDrag();

    CollectBattleEvents();

    snapshot_ = battle_.GetSnapshot();

    if (snapshot_.active_player_id > 0)
    {
        local_player_id_ =
            snapshot_.active_player_id;
    }

    selected_card_id_ = 0;

    hud_layer_->Refresh(
        snapshot_,
        local_player_id_);

    log_panel_->Refresh(snapshot_.log);

    RefreshPlayers();

    RefreshEnemies();

    RefreshHand();

    const auto* player = GetLocalPlayer();

    if (player)
    {
        relic_layer_->Refresh(player->relics);
    }
    else
    {
        relic_layer_->Refresh({});
    }

    continue_button_->setEnabled(true);

    continue_button_->setVisible(false);

    if (snapshot_.IsFinished())
    {
        // 等待事件队列播放完成
        hint_label_->setString("");
    }
    else if (!IsMyTurn())
    {
        hint_label_->setString(
            "等待其他角色行动");
    }
    else
    {
        hint_label_->setString(
            "拖动手牌至目标或战场中央释放");
    }
}

void BattleScene::RefreshPlayers()
{
    bool rebuild =
        player_views_.size() !=
        snapshot_.players.size();

    if (!rebuild)
    {
        for (std::size_t i = 0;
            i < snapshot_.players.size();
            ++i)
        {
            const auto& player =
                snapshot_.players[i];

            if (player_views_[i].id != player.id ||
                player_views_[i].character_id !=
                player.character_id)
            {
                rebuild = true;
                break;
            }
        }
    }

    if (rebuild)
    {
        player_views_.clear();

        player_area_->removeAllChildren();

        player_bounds_.clear();

        player_views_.resize(
            snapshot_.players.size());

        const bool two_players =
            snapshot_.players.size() == 2;

        for (std::size_t i = 0;
            i < snapshot_.players.size();
            ++i)
        {
            const auto& player =
                snapshot_.players[i];

            // 单人模式与双人模式的角色位置
            const float x = two_players
                ? 125.0f +
                static_cast<float>(i) * 230.0f
                : 260.0f;

            const float y = 420.0f;

            CreatePlayerView(
                player_views_[i],
                player,
                Vec2(x, y));

            // 拖拽援护牌使用的目标范围
            const float hit_width =
                two_players ? 200.0f : 235.0f;

            player_bounds_.emplace_back(
                x - hit_width * 0.5f,
                y - 130.0f,
                hit_width,
                260.0f);
        }
    }

    for (std::size_t i = 0;
        i < snapshot_.players.size();
        ++i)
    {
        UpdatePlayerView(
            player_views_[i],
            snapshot_.players[i]);
    }
}

void BattleScene::CreatePlayerView(
    PlayerView& view,
    const PlayerSnapshot& player,
    const Vec2& position)
{
    view.id = player.id;

    view.character_id =
        player.character_id;

    auto role = Character::Create(
        player.character_id);

    view.character_name = role->Name();

    view.home_position = position;

    const bool two_players =
        snapshot_.players.size() == 2;

    view.hp_width =
        two_players ? 185.0f : 220.0f;

    // 创建角色根节点
    view.root = Node::create();

    view.root->setPosition(position);

    player_area_->addChild(view.root);
    // 独立的玩家动作节点
    view.motion_node = Node::create();

    view.motion_node->setPosition(Vec2::ZERO);

    view.motion_node->setCascadeOpacityEnabled(true);
    view.motion_node->setCascadeColorEnabled(true);

    view.root->addChild(view.motion_node, 2);
    // ============================
    // 1. 创建地面阴影
    // ============================

    view.shadow = DrawNode::create();

    view.shadow->drawSolidCircle(
        Vec2::ZERO,
        72.0f,
        0.0f,
        48,
        Color4F(0, 0, 0, 0.40f));

    view.shadow->setScaleX(
        two_players ? 0.9f : 1.2f);

    view.shadow->setScaleY(0.18f);

    view.shadow->setPosition(
        Vec2(0, -121));

    view.root->addChild(
        view.shadow,
        0);

    // ============================
    // 2. 加载角色立绘
    // ============================

    const std::string filename =
        player.character_id == 1
        ? "warrior.png"
        : "alchemist.png";

    std::string path =
        "res/characters/" + filename;

    // 未找到战斗立绘时尝试菜单立绘
    if (!FileUtils::getInstance()
        ->isFileExist(path))
    {
        path = "ui/menu/" + filename;
    }

    if (FileUtils::getInstance()
        ->isFileExist(path))
    {
        view.portrait =
            Sprite::create(path);
    }

    if (view.portrait)
    {
        const auto size =
            view.portrait->getContentSize();

        const float max_width =
            two_players ? 185.0f : 235.0f;

        const float max_height = 245.0f;

        view.base_scale = std::min(
            max_width / size.width,
            max_height / size.height);

        // 以脚底为缩放中心
        view.portrait->setAnchorPoint(
            Vec2(0.5f, 0.0f));

        view.portrait->setPosition(
            Vec2(0, -122));

        view.portrait->setScale(
            view.base_scale);

        // 让角色朝向右侧敌人
        view.portrait->setFlippedX(true);

        view.motion_node->addChild(
            view.portrait,
            1);

        // 轻微待机呼吸动画
        auto* breathe_in =
            EaseSineInOut::create(
                ScaleTo::create(
                    1.6f,
                    view.base_scale * 1.008f,
                    view.base_scale * 1.018f));

        auto* breathe_out =
            EaseSineInOut::create(
                ScaleTo::create(
                    1.6f,
                    view.base_scale,
                    view.base_scale));

        auto* breathe =
            RepeatForever::create(
                Sequence::create(
                    breathe_in,
                    breathe_out,
                    nullptr));

        breathe->setTag(2001);

        view.portrait->runAction(breathe);
    }
    else
    {
        // 图片缺失时使用临时占位
        auto* placeholder =
            DrawNode::create();

        placeholder->drawSolidCircle(
            Vec2::ZERO,
            55.0f,
            0.0f,
            40,
            Color4F(
                0.25f,
                0.55f,
                0.75f,
                0.95f));

        placeholder->setPosition(0, -50);

        view.motion_node->addChild(
            placeholder,
            1);

        CCLOG(
            "Character image not found: %s",
            path.c_str());
    }

    // ============================
    // 3. 角色名称
    // ============================

    view.name_label =
        ui_helper::CreateLabel(
            "",
            19,
            Color4B(255, 226, 166, 255));

    view.name_label->setPosition(
        Vec2(0, 136));

    view.name_label->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        1);

    view.root->addChild(
        view.name_label,
        3);

    // ============================
    // 4. 血条背景
    // ============================

    const float half_width =
        view.hp_width * 0.5f;

    view.hp_background =
        DrawNode::create();

    view.hp_background->drawSolidRect(
        Vec2(-half_width - 3, -155),
        Vec2(half_width + 3, -131),
        Color4F(
            0.025f,
            0.055f,
            0.075f,
            0.95f));

    view.root->addChild(
        view.hp_background,
        2);

    // ============================
    // 5. 血条前景
    // ============================

    view.hp_fill = DrawNode::create();

    view.hp_fill->setPosition(
        Vec2(-half_width, -152));

    view.root->addChild(
        view.hp_fill,
        3);

    // ============================
    // 6. 金色血条边框
    // ============================

    view.hp_border = DrawNode::create();

    view.hp_border->drawRect(
        Vec2(-half_width - 3, -155),
        Vec2(half_width + 3, -131),
        Color4F(
            0.78f,
            0.65f,
            0.39f,
            0.95f));

    view.root->addChild(
        view.hp_border,
        4);

    // ============================
    // 7. 生命值文字
    // ============================

    view.hp_label =
        ui_helper::CreateLabel(
            "",
            16,
            Color4B::WHITE);

    view.hp_label->setPosition(
        Vec2(0, -143));

    view.hp_label->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(1, -1),
        1);

    view.root->addChild(
        view.hp_label,
        5);

    // ============================
    // 8. 状态文字
    // ============================

    view.status_label =
        ui_helper::CreateLabel(
            "",
            16,
            Color4B(210, 235, 255, 255));

    view.status_label->setPosition(
        Vec2(0, -173));

    view.status_label->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(1, -1),
        1);

    view.root->addChild(
        view.status_label,
        5);
}

void BattleScene::UpdatePlayerView(
    PlayerView& view,
    const PlayerSnapshot& player)
{
    const bool dead = player.hp <= 0;

    const bool two_players =
        snapshot_.players.size() == 2;

    // 更新玩家姓名
    std::string name =
        view.character_name;

    if (two_players)
    {
        name =
            "P" +
            std::to_string(player.id) +
            "  " +
            view.character_name;
    }

    if (dead)
    {
        name += "（阵亡）";
    }

    if (view.name_label->getString() != name)
    {
        view.name_label->setString(name);
    }

    // 更新护盾和中毒状态
    std::string status;

    if (player.block > 0)
    {
        status +=
            "护盾 " +
            std::to_string(player.block);
    }

    if (player.poison > 0)
    {
        if (!status.empty())
        {
            status += "    ";
        }

        status +=
            "中毒 " +
            std::to_string(player.poison);
    }

    if (view.status_label->getString() != status)
    {
        view.status_label->setString(status);
    }

    view.status_label->setVisible(
        !status.empty() && !dead);

    // 阵亡时的显示状态
    if (dead)
    {
        view.name_label->setColor(
            Color3B(150, 150, 150));

        if (view.portrait)
        {
            view.portrait->stopActionByTag(2001);

            view.portrait->setOpacity(100);

            view.portrait->setColor(
                Color3B(130, 130, 130));
        }

        if (view.shadow)
        {
            view.shadow->setVisible(false);
        }
    }
    else
    {
        view.name_label->setColor(
            Color3B(255, 226, 166));

        if (view.portrait)
        {
            view.portrait->setOpacity(255);

            view.portrait->setColor(
                Color3B::WHITE);

            // 重新开始战斗后恢复呼吸动画
            if (!view.portrait
                ->getActionByTag(2001))
            {
                auto* breathe =
                    RepeatForever::create(
                        Sequence::create(

                            EaseSineInOut::create(
                                ScaleTo::create(
                                    1.6f,
                                    view.base_scale * 1.008f,
                                    view.base_scale * 1.018f)),

                            EaseSineInOut::create(
                                ScaleTo::create(
                                    1.6f,
                                    view.base_scale,
                                    view.base_scale)),

                            nullptr));

                breathe->setTag(2001);

                view.portrait->runAction(breathe);
            }
        }

        if (view.shadow)
        {
            view.shadow->setVisible(true);
        }
    }

    UpdatePlayerHp(view, player);
}

void BattleScene::UpdatePlayerHp(
    PlayerView& view,
    const PlayerSnapshot& player)
{
    constexpr int kHpAnimationTag = 1001;

    constexpr float kHpAnimationDuration =
        0.25f;

    const float hp_ratio =
        player.max_hp > 0
        ? std::clamp(
            static_cast<float>(player.hp) /
            player.max_hp,
            0.0f,
            1.0f)
        : 0.0f;

    const std::string hp_text =
        std::to_string(player.hp) +
        " / " +
        std::to_string(player.max_hp);

    if (view.hp_label->getString() != hp_text)
    {
        view.hp_label->setString(hp_text);
    }

    // 首次进入直接显示当前生命
    if (view.last_hp_ratio < 0.0f)
    {
        view.hp_fill->setScaleX(hp_ratio);

        view.last_hp_ratio = hp_ratio;
    }
    else if (std::abs(
        view.last_hp_ratio - hp_ratio)
    > 0.0001f)
    {
        view.hp_fill->stopActionByTag(
            kHpAnimationTag);

        auto* scale = ScaleTo::create(
            kHpAnimationDuration,
            hp_ratio,
            1.0f);

        auto* animation =
            EaseSineOut::create(scale);

        animation->setTag(
            kHpAnimationTag);

        view.hp_fill->runAction(animation);

        view.last_hp_ratio = hp_ratio;
    }

    // 根据生命比例设置血条颜色
    Color4F hp_color;

    if (hp_ratio > 0.5f)
    {
        hp_color = Color4F(
            0.16f,
            0.72f,
            0.42f,
            1.0f);
    }
    else if (hp_ratio > 0.25f)
    {
        hp_color = Color4F(
            0.95f,
            0.62f,
            0.16f,
            1.0f);
    }
    else
    {
        hp_color = Color4F(
            0.90f,
            0.18f,
            0.18f,
            1.0f);
    }

    view.hp_fill->clear();

    // 血条主体
    view.hp_fill->drawSolidRect(
        Vec2(0, 0),
        Vec2(view.hp_width, 18),
        hp_color);

    // 血条顶部高光
    view.hp_fill->drawSolidRect(
        Vec2(0, 14),
        Vec2(view.hp_width, 18),
        Color4F(
            1.0f,
            1.0f,
            1.0f,
            0.18f));

    // 血条底部阴影
    view.hp_fill->drawSolidRect(
        Vec2(0, 0),
        Vec2(view.hp_width, 3),
        Color4F(
            0.0f,
            0.0f,
            0.0f,
            0.18f));
}

BattleScene::PlayerView*
BattleScene::FindPlayerView(PlayerId id)
{
    auto it = std::find_if(
        player_views_.begin(),
        player_views_.end(),
        [id](const PlayerView& view)
        {
            return view.id == id;
        });

    if (it == player_views_.end())
    {
        return nullptr;
    }

    return &(*it);
}

void BattleScene::RefreshEnemies()
{
    bool rebuild =
        enemy_views_.size() !=
        snapshot_.enemies.size();

    if (!rebuild)
    {
        for (std::size_t i = 0;
            i < snapshot_.enemies.size();
            ++i)
        {
            if (enemy_ids_[i] !=
                snapshot_.enemies[i].id)
            {
                rebuild = true;
                break;
            }
        }
    }

    if (rebuild)
    {
        enemy_area_->removeAllChildren();

        enemy_views_.clear();

        enemy_ids_.clear();

        const std::size_t count =
            snapshot_.enemies.size();

        const float spacing = 280.0f;

        const float start_x =
            855.0f -
            (static_cast<float>(count) - 1.0f) *
            spacing * 0.5f;

        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& enemy =
                snapshot_.enemies[i];

            auto view = EnemyView::Create(
                enemy,
                false,
                nullptr);

            if (!view)
            {
                enemy_area_->removeAllChildren();
                enemy_views_.clear();
                enemy_ids_.clear();

                ui_helper::ShowToast(
                    this,
                    "敌人界面创建失败",
                    true);

                return;
            }

            view->setPosition(
                start_x +
                static_cast<float>(i) * spacing,
                298.0f);

            enemy_area_->addChild(view);

            enemy_views_.push_back(view);

            enemy_ids_.push_back(enemy.id);
        }
    }

    for (std::size_t i = 0;
        i < snapshot_.enemies.size();
        ++i)
    {
        enemy_views_[i]->Refresh(
            snapshot_.enemies[i],
            false);
    }
}

void BattleScene::RefreshHand()
{
    const auto* player = GetLocalPlayer();

    if (!player)
    {
        hand_layer_->setVisible(false);
        return;
    }

    hand_layer_->setVisible(true);

    hand_layer_->Refresh(
        *player,
        0,
        IsMyTurn() && !played_card_id_,
        nullptr);
}


bool BattleScene::SubmitCard(EntityId target_id)
{
    if (played_card_id_ || !IsValidTarget(target_id)) return false;
    const auto id = selected_card_id_;
    const auto result = battle_.SubmitPlayCard({ local_player_id_, id, target_id, 0 });
    if (!result.IsOk())
    {
        ResetAim();
        ui_helper::ShowToast(this, result.message, true);
        return false;
    }
    selected_card_id_ = 0;
    // 下一帧再刷新，避免手牌层在 on_drop 回调中销毁正在拖动的节点。
    played_card_id_ = id;
    return true;
}

bool BattleScene::IsValidTarget(
    EntityId target_id) const
{
    const auto* selected = GetSelectedCard();

    if (!selected || !IsMyTurn())
    {
        return false;
    }

    auto card = card_factory::Create(
        selected->card_id);

    switch (card->Info().target)
    {
        case TargetType::Self:
            return target_id == local_player_id_;

        case TargetType::SingleEnemy:
            for (const auto& enemy : snapshot_.enemies)
            {
                if (enemy.id == target_id &&
                    enemy.hp > 0)
                {
                    return true;
                }
            }

            return false;

        case TargetType::AllyOrSelf:
            for (const auto& player : snapshot_.players)
            {
                if (player.id == target_id &&
                    player.hp > 0)
                {
                    return true;
                }
            }

            return false;

        case TargetType::AllEnemies:
        case TargetType::NoTarget:
            return target_id == 0;
    }

    return false;
}

bool BattleScene::IsMyTurn() const
{
    const auto* player = GetLocalPlayer();

    return player &&
        player->hp > 0 &&
        snapshot_.phase == BattlePhase::PlayerTurn &&
        snapshot_.active_player_id == local_player_id_;
}

const PlayerSnapshot*
BattleScene::GetLocalPlayer() const
{
    for (const auto& player : snapshot_.players)
    {
        if (player.id == local_player_id_)
        {
            return &player;
        }
    }

    return nullptr;
}

const CardSnapshot*
BattleScene::GetSelectedCard() const
{
    if (selected_card_id_ == 0)
    {
        return nullptr;
    }

    const auto* player = GetLocalPlayer();

    if (!player)
    {
        return nullptr;
    }

    for (const auto& card : player->hand)
    {
        if (card.instance_id == selected_card_id_)
        {
            return &card;
        }
    }

    return nullptr;
}

void BattleScene::OnEndTurn()
{
    if (IsPlayingBattleEvents())
    {
        return;
    }

    if (!IsMyTurn())
    {
        ui_helper::ShowToast(
            this,
            "当前无法结束回合",
            true);

        return;
    }

    if (played_card_id_) return;
    CancelDrag();
    selected_card_id_ = 0;
    auto result = battle_.SubmitEndTurn(local_player_id_);
    if (!result.IsOk()) ui_helper::ShowToast(this, result.message, true);
    RefreshFromSnapshot();
}

void BattleScene::OnReturnToMenu()
{
    CancelDrag();

    if (menu_)
    {
        ui_helper::ShowConfirmDialog(
            this,
            "返回菜单",
            "本次冒险进度将丢失，确定返回吗？",
            menu_);
    }
}
void BattleScene::OnRestart()
{
    if (played_card_id_ ||
        IsPlayingBattleEvents())
    {
        return;
    }

    CancelDrag();

    ui_helper::ShowConfirmDialog(
        this,
        "重新开始",
        "确定要重新开始本场战斗吗？",

        [this]()
        {
            const auto result =
                battle_.StartBattle(setup_);

            if (!result.IsOk())
            {
                ui_helper::ShowToast(
                    this,
                    result.message,
                    true);

                return;
            }

            // 清除上一场战斗事件
            ClearBattleEvents();

            // 清除玩家和敌人视图
            player_area_->removeAllChildren();
            enemy_area_->removeAllChildren();

            player_views_.clear();
            player_bounds_.clear();

            enemy_views_.clear();
            enemy_ids_.clear();

            // 重置操作状态
            selected_card_id_ = 0;
            played_card_id_ = 0;

            victory_effect_played_ = false;

            RefreshFromSnapshot();
        });
}

void BattleScene::update(float dt)
{
    // 成功出牌后的手牌刷新
    if (played_card_id_ != 0)
    {
        const auto id =
            std::exchange(played_card_id_, 0);

        hand_layer_->NotifyPlayResult(
            id,
            true);

        RefreshFromSnapshot();
    }

    // 更新战斗事件队列
    UpdateBattleEvents(dt);

    // 动画尚未播放完毕
    if (IsPlayingBattleEvents())
    {
        return;
    }

    // 战斗尚未结束
    if (!snapshot_.IsFinished())
    {
        return;
    }

    // 战斗胜利
    if (snapshot_.phase == BattlePhase::Victory)
    {
        if (!victory_effect_played_)
        {
            victory_effect_played_ = true;

            hint_label_->setString(
                "战斗胜利");

            ui_helper::SpawnVictoryParticles(
                this,
                Vec2(640, 390));
        }
    }
    // 战斗失败
    else if (snapshot_.phase == BattlePhase::Defeat)
    {
        hint_label_->setString(
            "战斗失败");
    }

    // 动画结束后显示继续按钮
    if (finish_ && continue_button_)
    {
        continue_button_->setVisible(true);
    }
}

void BattleScene::BindDrag()
{
    HandDragCallbacks callbacks;
    callbacks.on_begin = [this](CardInstanceId id) { return BeginDrag(id); };
    callbacks.on_move = [this](CardInstanceId id, const Vec2& world) {
        return MoveDrag(id, world);
        };
    callbacks.on_drop = [this](CardInstanceId id, const Vec2& world) {
        return DropCard(id, world);
        };
    callbacks.on_cancel = [this](CardInstanceId id) {
        if (dragging_ && selected_card_id_ == id) ResetAim();
        };
    hand_layer_->SetDragCallbacks(std::move(callbacks));
    hand_layer_->SetPlayAnimationLayout(
        convertToWorldSpace(Vec2(640, 360)),
        convertToWorldSpace(Vec2(1185, 140)));
}

bool BattleScene::BeginDrag(CardInstanceId id)
{
    if (dragging_ ||
        played_card_id_ ||
        IsPlayingBattleEvents() ||
        !IsMyTurn() ||
        id == 0)
    {
        return false;
    }

    const auto* player = GetLocalPlayer();

    if (!player)
    {
        return false;
    }

    auto it = std::find_if(
        player->hand.begin(),
        player->hand.end(),
        [id](const CardSnapshot& card)
        {
            return card.instance_id == id;
        });

    if (it == player->hand.end())
    {
        return false;
    }

    const auto card =
        card_factory::Create(it->card_id);

    if (player->energy < card->Info().cost)
    {
        ui_helper::ShowToast(
            this,
            "能量不足",
            true);

        return false;
    }

    selected_card_id_ = id;

    drag_type_ = card->Info().target;

    dragging_ = true;

    have_anchor_ = false;

    drag_target_ = 0;

    aim_->clear();

    switch (drag_type_)
    {
        case TargetType::SingleEnemy:

            hint_label_->setString(
                "拖向敌人，松开出牌");

            break;

        case TargetType::AllyOrSelf:

            hint_label_->setString(
                "拖向自己或队友，松开出牌");

            break;

        case TargetType::AllEnemies:

            hint_label_->setString(
                "拖至战场中央，攻击所有敌人");

            break;

        case TargetType::Self:
        case TargetType::NoTarget:

            hint_label_->setString(
                "拖至战场中央，松开出牌");

            break;
    }

    return true;
}

bool BattleScene::MoveDrag(CardInstanceId id, const Vec2& world)
{
    if (!dragging_ || id != selected_card_id_ || !IsMyTurn()) return false;
    const Vec2 point = convertToNodeSpace(world);
    aim_->clear();
    drag_target_ = 0;
    const Color4F gold(1.0f, 0.82f, 0.42f, 0.95f);
    const Color4F red(1.0f, 0.30f, 0.24f, 1.0f);
    const Color4F green(0.33f, 0.98f, 0.67f, 1.0f);
    auto frame = [this](const Rect& box, const Color4F& color) {
        Vec2 a(box.getMinX(), box.getMinY());
        Vec2 b(box.getMaxX(), box.getMaxY());
        aim_->drawRect(a, b, color);
        aim_->drawRect(a - Vec2(2, 2), b + Vec2(2, 2), color);
        };

    // 手势回调传世界坐标。将实际节点边界统一转换为场景坐标。
    auto enemyBox = [this](EnemyView* view) {
        const auto size = view->getContentSize();
        const Vec2 a = convertToNodeSpace(view->convertToWorldSpace(Vec2::ZERO));
        const Vec2 b = convertToNodeSpace(
            view->convertToWorldSpace(Vec2(size.width, size.height)));
        return Rect(a.x, a.y, b.x - a.x, b.y - a.y);
        };

    const bool enemyCard = drag_type_ == TargetType::SingleEnemy;
    const bool allyCard = drag_type_ == TargetType::AllyOrSelf;
    if (!enemyCard && !allyCard)
    {
        const Rect zone(310, 275, 650, 295);
        const bool inside = zone.containsPoint(point);
        frame(zone, inside ? green : gold);
        if (drag_type_ == TargetType::Self) drag_target_ = local_player_id_;
        if (inside && drag_type_ == TargetType::AllEnemies)
        {
            for (std::size_t i = 0; i < enemy_views_.size(); ++i)
                if (snapshot_.enemies[i].hp > 0) frame(enemyBox(enemy_views_[i]), red);
        }
        hint_label_->setString(inside ? "松开出牌" : "拖到中央金框内");
        return inside;
    }

    // on_begin 仅提供实例号，用首次移动时的横坐标定位手牌上沿。
    if (!have_anchor_)
    {
        arrow_start_ = Vec2(std::clamp(point.x, 145.0f, 1065.0f), 210.0f);
        have_anchor_ = true;
    }
    if (enemyCard)
    {
        for (std::size_t i = 0; i < enemy_views_.size(); ++i)
        {
            const auto& enemy = snapshot_.enemies[i];
            if (enemy.hp <= 0) continue;
            const auto box = enemyBox(enemy_views_[i]);
            if (!box.containsPoint(point)) continue;
            drag_target_ = enemy.id;
            frame(box, red);
            break;
        }
    }
    else
    {
        for (std::size_t i = 0; i < player_bounds_.size(); ++i)
        {
            const auto& player = snapshot_.players[i];
            if (player.hp <= 0 || !player_bounds_[i].containsPoint(point)) continue;
            drag_target_ = player.id;
            frame(player_bounds_[i], green);
            break;
        }
    }
    const bool valid = drag_target_ != 0;
    DrawArrow(point, valid ? (enemyCard ? red : green) : gold);
    hint_label_->setString(valid ? "松开出牌" :
        (enemyCard ? "拖向存活的敌人" : "拖向自己或队友"));
    return valid;
}

void BattleScene::DrawArrow(Vec2 end, const Color4F& color)
{
    const Vec2 start = arrow_start_;
    const float length = (end - start).length();
    if (length < 12.0f) return;
    Vec2 control = (start + end) * 0.5f;
    control.y += std::min(95.0f, length * 0.28f);
    const Vec2 direction = (end - control).getNormalized();
    const Vec2 normal(-direction.y, direction.x);
    const float head = std::min(20.0f, length * 0.24f);
    const Vec2 base = end - direction * head;
    Vec2 last = start;
    for (int i = 1; i <= 32; ++i)
    {
        const float t = i / 32.0f;
        const float u = 1.0f - t;
        const Vec2 next = start * (u * u) + control * (2 * u * t) + base * (t * t);
        aim_->drawSegment(last, next, 1.5f + t * 2.0f, color);
        last = next;
    }
    const Vec2 wing = normal * (head * 0.55f);
    aim_->drawTriangle(end, base + wing, base - wing, color);
}

bool BattleScene::DropCard(CardInstanceId id, const Vec2& world)
{
    if (!dragging_ || id != selected_card_id_) return false;
    // 即使松开前没收到最后一次 move，也按最终落点重新命中测试。
    const bool valid = MoveDrag(id, world);
    const auto target = drag_target_;
    if (!valid || !IsValidTarget(target))
    {
        ResetAim();
        return false;
    }
    dragging_ = false;
    aim_->clear();
    return SubmitCard(target);
}

void BattleScene::ResetAim()
{
    dragging_ = false;

    selected_card_id_ = 0;

    drag_target_ = 0;

    drag_type_ = TargetType::NoTarget;

    have_anchor_ = false;

    arrow_start_ = Vec2::ZERO;

    aim_->clear();

    if (snapshot_.phase == BattlePhase::Victory)
    {
        hint_label_->setString("战斗胜利");
    }
    else if (snapshot_.phase == BattlePhase::Defeat)
    {
        hint_label_->setString("战斗失败");
    }
    else if (!IsMyTurn())
    {
        hint_label_->setString(
            "等待其他角色行动");
    }
    else
    {
        hint_label_->setString(
            "拖动手牌至目标或战场中央释放");
    }
}

void BattleScene::CancelDrag()
{
    if (!dragging_) return;
    ResetAim();
    hand_layer_->CancelDrag();
}

void BattleScene::onExit()
{
    CancelDrag();

    ClearBattleEvents();

    Scene::onExit();
}
void BattleScene::SetSoloCallbacks(
    std::function<void(const BattleSnapshot&)> finish,
    std::function<void()> menu)
{
    finish_ = std::move(finish);
    menu_ = std::move(menu);

    continue_button_->setVisible(
        finish_ &&
        snapshot_.IsFinished() &&
        !IsPlayingBattleEvents());
}

void BattleScene::CollectBattleEvents()
{
    auto events = battle_.TakeEvents();

    for (auto& event : events)
    {
        event_queue_.push_back(
            std::move(event));
    }
}

void BattleScene::ClearBattleEvents()
{
    event_queue_.clear();

    event_wait_time_ = 0.0f;

    // 取消尚未执行的命中回调
    stopAllActionsByTag(3102);

    // 清除原有飘字
    ClearFloatingTexts();
}

void BattleScene::UpdateBattleEvents(float dt)
{
    if (event_wait_time_ > 0.0f)
    {
        event_wait_time_ -= dt;

        if (event_wait_time_ > 0.0f)
        {
            return;
        }

        event_wait_time_ = 0.0f;
    }

    while (!event_queue_.empty())
    {
        const BattleEvent event =
            event_queue_.front();

        event_queue_.pop_front();

        event_wait_time_ =
            PlayBattleEvent(event);

        // 需要等待动画结束时暂停处理
        if (event_wait_time_ > 0.0f)
        {
            break;
        }
    }
}

float BattleScene::PlayBattleEvent(
    const BattleEvent& event)
{
    const EntityId source = event.source_id;
    const EntityId target = event.target_id;

    CCLOG(
        "[BattleEvent] type=%d source=%d target=%d value=%d card=%d",
        static_cast<int>(event.type),
        source,
        target,
        event.value,
        event.card_id);

    switch (event.type)
    {
        // =====================================
        // 实际生命伤害
        // =====================================

        case BattleEventType::Damage:
        {
            if (event.value <= 0)
            {
                return 0.0f;
            }

            // 攻击者突进
            if (source > 0 && source != target)
            {
                PlayAttackAnimation(source);
            }

            // 等待攻击动作到达命中位置
            auto hit = Sequence::create(

                DelayTime::create(0.15f),

                CallFunc::create(
                    [this, event]()
                    {
                        // 目标受击震动
                        PlayHitAnimation(event.target_id);

                        // 使用已有的飘字系统
                        PlayFloatingEffect(event);
                    }),

                nullptr);

            hit->setTag(3102);

            runAction(hit);

            return 0.42f;
        }

        // =====================================
        // 护盾抵挡伤害
        // =====================================

        case BattleEventType::BlockAbsorbed:
        {
            if (event.value <= 0)
            {
                return 0.0f;
            }

            // 判断护盾抵挡后是否还有生命伤害
            const bool hasDamage =
                !event_queue_.empty() &&
                event_queue_.front().type ==
                BattleEventType::Damage &&
                event_queue_.front().source_id == source &&
                event_queue_.front().target_id == target;

            // 部分格挡时，只让后面的伤害事件播放攻击动作
            if (hasDamage)
            {
                PlayFloatingEffect(event);

                return 0.05f;
            }

            // 完全格挡时仍然播放攻击动作
            if (source > 0 && source != target)
            {
                PlayAttackAnimation(source);
            }

            auto block = Sequence::create(

                DelayTime::create(0.15f),

                CallFunc::create(
                    [this, event]()
                    {
                        PlayFloatingEffect(event);
                    }),

                nullptr);

            block->setTag(3102);

            runAction(block);

            return 0.42f;
        }

        // =====================================
        // 获得护盾
        // =====================================

        case BattleEventType::GainBlock:
        {
            PlayFloatingEffect(event);

            return 0.15f;
        }

        // =====================================
        // 施加中毒
        // =====================================

        case BattleEventType::ApplyPoison:
        {
            PlayFloatingEffect(event);

            return 0.15f;
        }

        // =====================================
        // 中毒扣血
        // =====================================

        case BattleEventType::PoisonDamage:
        {
            PlayHitAnimation(target);

            PlayFloatingEffect(event);

            return 0.25f;
        }

        // =====================================
        // 消耗中毒
        // =====================================

        case BattleEventType::ConsumePoison:
        {
            PlayFloatingEffect(event);

            return 0.0f;
        }

        // =====================================
        // 获得能量
        // =====================================

        case BattleEventType::GainEnergy:
        {
            PlayFloatingEffect(event);

            return 0.0f;
        }

        // =====================================
        // 角色死亡
        // =====================================

        case BattleEventType::EntityDeath:
        {
            // 敌人死亡
            if (auto* enemy = FindEnemyView(target))
            {
                enemy->PlayDeathAnimation();

                return 0.50f;
            }

            // 玩家死亡
            if (auto* player = FindPlayerView(target))
            {
                if (player->motion_node)
                {
                    player->motion_node->runAction(
                        FadeTo::create(0.4f, 100));
                }

                return 0.45f;
            }

            return 0.0f;
        }

        // =====================================
        // Boss 狂暴
        // =====================================

        case BattleEventType::BossEnrage:
        {
            ShowFloatingText(
                target,
                "狂暴！",
                Color4B(255, 65, 35, 255),
                42.0f);

            PlayHitAnimation(target);

            return 0.45f;
        }

        // =====================================
        // 胜利
        // =====================================

        case BattleEventType::Victory:
        {
            return 0.0f;
        }

        // =====================================
        // 失败
        // =====================================

        case BattleEventType::Defeat:
        {
            return 0.0f;
        }

        // =====================================
        // 其他事件
        // =====================================

        case BattleEventType::CardPlayed:
        case BattleEventType::DrawCard:
        case BattleEventType::DiscardCard:
        case BattleEventType::EnemyAction:
        case BattleEventType::PlayerTurnStart:
        case BattleEventType::PlayerTurnEnd:
        case BattleEventType::EnemyTurnStart:

            return 0.0f;

        default:

            return 0.0f;
    }
}

bool BattleScene::GetEntityPosition(
    EntityId id,
    Vec2& position)
{
    // 查找玩家
    auto* player_view = FindPlayerView(id);

    if (player_view && player_view->root)
    {
        const Vec2 world_position =
            player_view->root->convertToWorldSpace(
                Vec2::ZERO);

        position = convertToNodeSpace(
            world_position);

        return true;
    }

    // 查找敌人
    for (std::size_t i = 0;
        i < enemy_ids_.size() &&
        i < enemy_views_.size();
        ++i)
    {
        if (enemy_ids_[i] != id)
        {
            continue;
        }

        auto* enemy_view = enemy_views_[i];

        if (!enemy_view)
        {
            return false;
        }

        const auto size =
            enemy_view->getContentSize();

        const Vec2 center(
            size.width * 0.5f,
            size.height * 0.5f);

        const Vec2 world_position =
            enemy_view->convertToWorldSpace(
                center);

        position = convertToNodeSpace(
            world_position);

        return true;
    }

    return false;
}
void BattleScene::ShowFloatingText(
    EntityId target_id,
    const std::string& text,
    const Color4B& color,
    float font_size)
{
    if (!floating_layer_ || text.empty())
    {
        return;
    }

    Vec2 position;

    if (!GetEntityPosition(
        target_id,
        position))
    {
        return;
    }

    // 每个目标最多同时显示四行飘字
    constexpr int kMaxLines = 4;

    constexpr float kLineSpacing = 35.0f;

    constexpr float kRiseDistance = 46.0f;

    // 为不同目标分配独立的节点标签
    const int base_tag =
        10000 + target_id * 10;

    // 删除最早的一条飘字
    auto* oldest =
        floating_layer_->getChildByTag(
            base_tag + kMaxLines - 1);

    if (oldest)
    {
        oldest->removeFromParent();
    }

    // 将已有飘字向上移动一行
    for (int i = kMaxLines - 2;
        i >= 0;
        --i)
    {
        auto* previous =
            floating_layer_->getChildByTag(
                base_tag + i);

        if (!previous)
        {
            continue;
        }

        previous->setTag(
            base_tag + i + 1);

        previous->setPositionY(
            previous->getPositionY() +
            kLineSpacing);
    }

    // 创建独立容器，避免错位调整干扰文字动画
    auto* container = Node::create();

    if (!container)
    {
        return;
    }

    // 飘字初始位置
    position.y += 15.0f;

    // 避免飘字过于靠近屏幕顶部
    position.y = std::min(
        position.y,
        455.0f);

    container->setPosition(position);

    floating_layer_->addChild(
        container,
        1,
        base_tag);

    // 创建文字
    auto* label = ui_helper::CreateLabel(
        text,
        font_size,
        color);

    if (!label)
    {
        container->removeFromParent();
        return;
    }

    label->setAnchorPoint(
        Vec2(0.5f, 0.5f));

    label->setPosition(Vec2::ZERO);

    // 增加阴影，提高可读性
    label->enableShadow(
        Color4B(0, 0, 0, 220),
        Size(2, -2),
        1);

    // 初始缩放
    label->setScale(0.65f);

    label->setOpacity(255);

    container->addChild(label);

    // 快速放大
    auto* scale_up =
        EaseBackOut::create(
            ScaleTo::create(
                0.13f,
                1.20f));

    // 恢复正常大小
    auto* scale_down =
        EaseSineOut::create(
            ScaleTo::create(
                0.12f,
                1.0f));

    auto* scale_action =
        Sequence::create(
            scale_up,
            scale_down,
            nullptr);

    // 向上漂浮
    auto* move_action =
        EaseSineOut::create(
            MoveBy::create(
                0.90f,
                Vec2(0, kRiseDistance)));

    // 停留后淡出
    auto* fade_action =
        Sequence::create(
            DelayTime::create(0.52f),
            FadeOut::create(0.38f),
            nullptr);

    // 同时执行缩放、位移和淡出
    auto* animation =
        Spawn::create(
            scale_action,
            move_action,
            fade_action,
            nullptr);

    label->runAction(animation);

    // 动画结束后自动删除整个容器
    container->runAction(
        Sequence::create(
            DelayTime::create(0.95f),
            RemoveSelf::create(),
            nullptr));
}
void BattleScene::PlayFloatingEffect(
    const BattleEvent& event)
{
    if (event.value <= 0)
    {
        return;
    }

    const std::string value =
        std::to_string(event.value);

    switch (event.type)
    {
        // 普通伤害
        case BattleEventType::Damage:
        {
            ShowFloatingText(
                event.target_id,
                "-" + value,
                Color4B(255, 82, 82, 255),
                34.0f);

            break;
        }

        // 护盾抵消伤害
        case BattleEventType::BlockAbsorbed:
        {
            ShowFloatingText(
                event.target_id,
                "格挡 " + value,
                Color4B(145, 225, 255, 255),
                24.0f);

            break;
        }

        // 获得护盾
        case BattleEventType::GainBlock:
        {
            ShowFloatingText(
                event.target_id,
                "护盾 +" + value,
                Color4B(90, 180, 255, 255),
                26.0f);

            break;
        }

        // 施加中毒
        case BattleEventType::ApplyPoison:
        {
            ShowFloatingText(
                event.target_id,
                "中毒 +" + value,
                Color4B(200, 115, 255, 255),
                26.0f);

            break;
        }

        // 中毒造成伤害
        case BattleEventType::PoisonDamage:
        {
            ShowFloatingText(
                event.target_id,
                "-" + value,
                Color4B(120, 255, 110, 255),
                32.0f);

            break;
        }

        // 消耗中毒
        case BattleEventType::ConsumePoison:
        {
            ShowFloatingText(
                event.target_id,
                "消耗中毒 " + value,
                Color4B(225, 170, 255, 255),
                23.0f);

            break;
        }

        // 获得能量
        case BattleEventType::GainEnergy:
        {
            ShowFloatingText(
                event.target_id,
                "能量 +" + value,
                Color4B(255, 215, 75, 255),
                26.0f);

            break;
        }

        default:
            break;
    }
}
void BattleScene::ClearFloatingTexts()
{
    if (floating_layer_)
    {
        floating_layer_->removeAllChildren();
    }
}

// =========================================
// 根据实体 ID 查找敌人
// =========================================

EnemyView* BattleScene::FindEnemyView(EntityId id)
{
    for (auto* view : enemy_views_)
    {
        if (view && view->GetEnemyId() == id)
        {
            return view;
        }
    }

    return nullptr;
}

// =========================================
// 获取玩家或敌人的动作节点
// =========================================

Node* BattleScene::GetEntityArt(EntityId id)
{
    // 查找玩家
    if (auto* player = FindPlayerView(id))
    {
        return player->motion_node;
    }

    // 查找敌人
    if (auto* enemy = FindEnemyView(id))
    {
        return enemy->GetArtNode();
    }

    return nullptr;
}
// =========================================
// 判断战斗事件是否仍在播放
// =========================================

bool BattleScene::IsPlayingBattleEvents() const
{
    return !event_queue_.empty() ||
        event_wait_time_ > 0.0f;
}
// =========================================
// 攻击突进动画
// =========================================

void BattleScene::PlayAttackAnimation(EntityId id)
{
    auto* node = GetEntityArt(id);

    if (!node)
    {
        return;
    }

    const bool isPlayer =
        FindPlayerView(id) != nullptr;

    // 玩家向右攻击，敌人向左攻击
    const float direction =
        isPlayer ? 1.0f : -1.0f;

    // 使用固定的初始位置，避免连续攻击造成偏移
    Vec2 origin = Vec2::ZERO;

    if (!isPlayer)
    {
        auto* enemy = FindEnemyView(id);

        if (!enemy)
        {
            return;
        }

        origin = Vec2(
            enemy->getContentSize().width * 0.5f,
            0.0f);
    }

    constexpr int kMotionTag = 3101;

    node->stopActionByTag(kMotionTag);
    node->setPosition(origin);

    // 攻击前稍微后撤蓄力
    auto prepare = EaseSineOut::create(
        MoveTo::create(
            0.065f,
            origin + Vec2(-10.0f * direction, 0)));

    // 快速向前突进
    auto attack = EaseExponentialOut::create(
        MoveTo::create(
            0.10f,
            origin + Vec2(55.0f * direction, 5)));

    // 命中时短暂停顿
    auto pause = DelayTime::create(0.045f);

    // 返回原来的位置
    auto back = EaseSineInOut::create(
        MoveTo::create(
            0.18f,
            origin));

    auto action = Sequence::create(
        prepare,
        attack,
        pause,
        back,
        nullptr);

    action->setTag(kMotionTag);

    node->runAction(action);
}
// =========================================
// 受击震动动画
// =========================================

void BattleScene::PlayHitAnimation(EntityId id)
{
    auto* node = GetEntityArt(id);

    if (!node)
    {
        return;
    }

    const bool isPlayer =
        FindPlayerView(id) != nullptr;

    const float direction =
        isPlayer ? -1.0f : 1.0f;

    Vec2 origin = Vec2::ZERO;

    if (!isPlayer)
    {
        auto* enemy = FindEnemyView(id);

        if (!enemy)
        {
            return;
        }

        origin = Vec2(
            enemy->getContentSize().width * 0.5f,
            0.0f);
    }

    constexpr int kMotionTag = 3101;

    node->stopActionByTag(kMotionTag);
    node->setPosition(origin);

    auto shake = Sequence::create(

        MoveTo::create(
            0.035f,
            origin + Vec2(14.0f * direction, 3)),

        MoveTo::create(
            0.035f,
            origin + Vec2(-7.0f * direction, -2)),

        MoveTo::create(
            0.035f,
            origin + Vec2(5.0f * direction, 1)),

        MoveTo::create(
            0.035f,
            origin + Vec2(-3.0f * direction, 0)),

        MoveTo::create(
            0.035f,
            origin),

        nullptr);

    shake->setTag(kMotionTag);

    node->runAction(shake);
}