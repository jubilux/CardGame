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
    auto background = LayerGradient::create(
        Color4B(29, 49, 70, 255),
        Color4B(10, 17, 29, 255));

    background->setContentSize(Size(1280, 720));

    addChild(background, -10);

    auto hand_background = LayerColor::create(
        Color4B(9, 17, 29, 210),
        1280,
        220);

    addChild(hand_background, -5);

    auto separator = DrawNode::create();

    separator->drawSegment(
        Vec2(0, 220),
        Vec2(1280, 220),
        1.5f,
        Color4F(0.72f, 0.58f, 0.32f, 1.0f));

    separator->drawSegment(
        Vec2(460, 275),
        Vec2(460, 585),
        1.0f,
        Color4F(0.45f, 0.55f, 0.65f, 0.5f));

    addChild(separator, -4);

    auto player_title = ui_helper::CreateLabel(
        "我方阵营",
        22,
        Color4B(170, 220, 255, 255));

    player_title->setPosition(225, 599);

    addChild(player_title);

    auto enemy_title = ui_helper::CreateLabel(
        "敌方阵营",
        22,
        Color4B(255, 170, 145, 255));

    enemy_title->setPosition(855, 599);

    addChild(enemy_title);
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
        Vec2(30, 270));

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

    addChild(hint_label_, 5);

    aim_ = DrawNode::create();
    addChild(aim_, 8);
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

    continue_button_->setVisible(
        finish_ && snapshot_.IsFinished());

    if (snapshot_.phase == BattlePhase::Victory)
    {
        hint_label_->setString("战斗胜利");

        if (!victory_effect_played_)
        {
            victory_effect_played_ = true;

            ui_helper::SpawnVictoryParticles(
                this,
                Vec2(640, 390));
        }
    }
    else if (snapshot_.phase == BattlePhase::Defeat)
    {
        hint_label_->setString("战斗失败");
    }
    else if (!IsMyTurn())
    {
        hint_label_->setString("等待其他角色行动");
    }
    else
    {
        hint_label_->setString(
            "拖动手牌至目标或战场中央释放");
    }
}

void BattleScene::RefreshPlayers()
{
    player_area_->removeAllChildren();
    player_bounds_.clear();

    const bool two_players =
        snapshot_.players.size() == 2;

    for (std::size_t i = 0;
        i < snapshot_.players.size();
        ++i)
    {
        const auto& player = snapshot_.players[i];

        const float x = 225.0f;

        const float y = two_players
            ? 515.0f - static_cast<float>(i) * 130.0f
            : 450.0f;

        const bool targetable =
            selected_card_id_ != 0 &&
            IsValidTarget(player.id);

        player_bounds_.emplace_back(x - 190, y - 56, 380, 112);
        auto panel = LayerColor::create(
            targetable
            ? Color4B(35, 95, 90, 230)
            : Color4B(22, 39, 59, 215),
            380,
            112);

        panel->setPosition(x - 190, y - 56);

        player_area_->addChild(panel);

        auto border = DrawNode::create();

        border->drawRect(
            Vec2(x - 190, y - 56),
            Vec2(x + 190, y + 56),
            targetable
            ? Color4F(0.3f, 1.0f, 0.65f, 1.0f)
            : Color4F(0.4f, 0.55f, 0.7f, 0.8f));

        player_area_->addChild(border, 1);

        auto role = Character::Create(
            player.character_id);

        std::string name =
            "P" +
            std::to_string(player.id) +
            "  " +
            role->Name();

        if (player.id == local_player_id_)
        {
            name += "（自己）";
        }

        if (player.hp <= 0)
        {
            name += "  已阵亡";
        }

        auto name_label = ui_helper::CreateLabel(
            name,
            21,
            Color4B(245, 225, 180, 255));

        name_label->setPosition(x, y + 34);

        player_area_->addChild(name_label, 2);

        const float hp_ratio =
            player.max_hp > 0
            ? std::clamp(
                static_cast<float>(player.hp) /
                player.max_hp,
                0.0f,
                1.0f)
            : 0.0f;

        auto hp_bar = DrawNode::create();

        hp_bar->drawSolidRect(
            Vec2(x - 155, y - 5),
            Vec2(x + 155, y + 15),
            Color4F(0.12f, 0.15f, 0.19f, 1.0f));

        if (hp_ratio > 0.0f)
        {
            hp_bar->drawSolidRect(
                Vec2(x - 155, y - 5),
                Vec2(x - 155 + 310 * hp_ratio,
                    y + 15),
                Color4F(0.25f, 0.67f, 0.43f, 1.0f));
        }

        player_area_->addChild(hp_bar, 2);

        auto hp_label = ui_helper::CreateLabel(
            std::to_string(player.hp) +
            " / " +
            std::to_string(player.max_hp),
            16,
            Color4B::WHITE);

        hp_label->setPosition(x, y + 5);

        player_area_->addChild(hp_label, 3);

        std::string status =
            "护盾 " +
            std::to_string(player.block) +
            "    中毒 " +
            std::to_string(player.poison) +
            "    能量 " +
            std::to_string(player.energy);

        auto status_label = ui_helper::CreateLabel(
            status,
            17,
            Color4B(190, 220, 240, 255));

        status_label->setPosition(x, y - 27);

        player_area_->addChild(status_label, 2);
    }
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
                435.0f);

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
    if (played_card_id_) return;
    CancelDrag();
    ui_helper::ShowConfirmDialog(
        this, "重新开始", "确定要重新开始本场战斗吗？",
        [this]()
        {
            const auto result = battle_.StartBattle(setup_);
            if (!result.IsOk())
            {
                ui_helper::ShowToast(this, result.message, true);
                return;
            }
            selected_card_id_ = 0;
            victory_effect_played_ = false;
            RefreshFromSnapshot();
        });
}

void BattleScene::update(float)
{
    if (!played_card_id_) return;
    const auto id = std::exchange(played_card_id_, 0);
    hand_layer_->NotifyPlayResult(id, true);
    RefreshFromSnapshot();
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
    Scene::onExit();
}
void BattleScene::SetSoloCallbacks(
    std::function<void(const BattleSnapshot&)> finish,
    std::function<void()> menu)
{
    finish_ = std::move(finish);
    menu_ = std::move(menu);

    continue_button_->setVisible(
        finish_ && snapshot_.IsFinished());
}