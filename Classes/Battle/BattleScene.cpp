/*#include "BattleScene.h"

#include "BattleHUDLayer.h"
#include "BattleLogPanel.h"

#include "GameSession.h"

#include "Cards/CardFactory.h"
#include "Cards/Character.h"
#include "Cards/HandLayer.h"
#include "Cards/RelicLayer.h"

#include "Adventure/EnemyView.h"

#include "UI/UIHelper.h"

#include <algorithm>
#include <new>
#include <string>

USING_NS_CC;

BattleScene* BattleScene::CreateScene(
    GameSession* session)
{
    auto scene = new (std::nothrow) BattleScene();

    if (scene && scene->InitWithSession(session))
    {
        scene->autorelease();

        return scene;
    }

    delete scene;

    return nullptr;
}

bool BattleScene::InitWithSession(
    GameSession* session)
{
    if (!session || !Scene::init())
    {
        return false;
    }

    session_ = session;

    local_player_id_ = session_->LocalPlayerId();

    CreateBackground();

    CreateBattleAreas();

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

void BattleScene::CreateBattleAreas()
{
    player_area_ = Node::create();

    addChild(player_area_, 1);

    enemy_area_ = Node::create();

    addChild(enemy_area_, 1);

    hand_layer_ = HandLayer::create();

    hand_layer_->setContentSize(
        Size(920, 210));

    hand_layer_->setPosition(
        Vec2(145, 0));

    addChild(hand_layer_, 3);

    relic_layer_ = RelicLayer::create();

    relic_layer_->setContentSize(
        Size(390, 55));

    relic_layer_->setPosition(
        Vec2(30, 270));

    addChild(relic_layer_, 3);

    hint_label_ = ui_helper::CreateLabel(
        "",
        19,
        Color4B(255, 225, 150, 255));

    hint_label_->setPosition(620, 244);

    addChild(hint_label_, 5);

    cancel_button_ = ui_helper::CreateButton(
        "取消选择",
        Size(130, 42),
        [this]()
        {
            CancelSelection();
        });

    cancel_button_->setPosition(Vec2(920, 244));

    cancel_button_->setVisible(false);

    addChild(cancel_button_, 5);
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
    if (!session_)
    {
        return;
    }

    snapshot_ = session_->GetSnapshot();

    local_player_id_ = session_->LocalPlayerId();

    if (!IsMyTurn() || !GetSelectedCard())
    {
        selected_card_id_ = 0;
    }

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

    cancel_button_->setVisible(
        selected_card_id_ != 0);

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
    else if (selected_card_id_ != 0)
    {
        const auto* selected = GetSelectedCard();

        auto card = card_factory::Create(
            selected->card_id);

        if (card->Info().target ==
            TargetType::AllyOrSelf)
        {
            hint_label_->setString(
                "请选择自己或队友");
        }
        else
        {
            hint_label_->setString(
                "请选择攻击目标");
        }
    }
    else
    {
        hint_label_->setString(
            "请选择需要使用的卡牌");
    }
}
void BattleScene::RefreshPlayers()
{
    player_area_->removeAllChildren();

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

        if (targetable)
        {
            auto target = ui::Widget::create();

            target->setContentSize(
                Size(380, 112));

            target->setAnchorPoint(
                Vec2(0.5f, 0.5f));

            target->setPosition(Vec2(x, y));

            target->setTouchEnabled(true);

            const PlayerId id = player.id;

            target->addClickEventListener(
                [this, id](Ref*)
                {
                    OnTargetClicked(id);
                });

            player_area_->addChild(target, 5);
        }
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

        for (std::size_t i = 0; i < count; ++i)
        {
            const auto& enemy = snapshot_.enemies[i];

            const bool targetable =
                selected_card_id_ != 0 &&
                IsValidTarget(enemy.id);

            auto view = EnemyView::Create(
                enemy,
                targetable,
                [this](EnemyId id)
                {
                    OnTargetClicked(id);
                });

            const float spacing = 280.0f;

            const float start_x =
                855.0f -
                (static_cast<float>(count) - 1.0f) *
                spacing * 0.5f;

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
        const auto& enemy = snapshot_.enemies[i];

        const bool targetable =
            selected_card_id_ != 0 &&
            IsValidTarget(enemy.id);

        enemy_views_[i]->Refresh(
            enemy,
            targetable);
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
        selected_card_id_,
        IsMyTurn(),
        [this](CardInstanceId instance_id)
        {
            OnCardClicked(instance_id);
        });
}
void BattleScene::OnCardClicked(
    CardInstanceId instance_id)
{
    if (!IsMyTurn())
    {
        ui_helper::ShowToast(
            this,
            "当前不是你的回合",
            true);

        return;
    }

    if (selected_card_id_ == instance_id)
    {
        CancelSelection();

        return;
    }

    const auto* player = GetLocalPlayer();

    if (!player)
    {
        return;
    }

    auto it = std::find_if(
        player->hand.begin(),
        player->hand.end(),
        [instance_id](const CardSnapshot& card)
        {
            return card.instance_id == instance_id;
        });

    if (it == player->hand.end())
    {
        return;
    }

    auto card = card_factory::Create(
        it->card_id);

    const auto& info = card->Info();

    if (player->energy < info.cost)
    {
        ui_helper::ShowToast(
            this,
            "能量不足",
            true);

        return;
    }

    selected_card_id_ = instance_id;

    switch (info.target)
    {
        case TargetType::Self:
            SubmitCard(local_player_id_);
            break;

        case TargetType::NoTarget:
        case TargetType::AllEnemies:
            SubmitCard(0);
            break;

        case TargetType::SingleEnemy:
        case TargetType::AllyOrSelf:
            RefreshFromSnapshot();
            break;
    }
}

void BattleScene::OnTargetClicked(
    EntityId target_id)
{
    if (!IsMyTurn() ||
        selected_card_id_ == 0)
    {
        return;
    }

    if (!IsValidTarget(target_id))
    {
        ui_helper::ShowToast(
            this,
            "无法选择该目标",
            true);

        return;
    }

    SubmitCard(target_id);
}

void BattleScene::SubmitCard(
    EntityId target_id)
{
    if (!IsMyTurn() ||
        !GetSelectedCard() ||
        !IsValidTarget(target_id))
    {
        return;
    }

    const auto instance_id = selected_card_id_;

    selected_card_id_ = 0;

    session_->PlayCard(
        instance_id,
        target_id);

    RefreshFromSnapshot();
}

void BattleScene::CancelSelection()
{
    selected_card_id_ = 0;

    RefreshFromSnapshot();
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

    selected_card_id_ = 0;

    session_->EndTurn();

    RefreshFromSnapshot();
}

void BattleScene::OnReturnToMenu()
{
    ui_helper::ShowConfirmDialog(
        this,
        "返回菜单",
        "确定要退出当前战斗并返回主菜单吗？",
        [this]()
        {
            session_->ReturnToMenu();
        });
}

void BattleScene::OnRestart()
{
    ui_helper::ShowConfirmDialog(
        this,
        "重新开始",
        "确定要重新开始当前模式吗？",
        [this]()
        {
            selected_card_id_ = 0;

            victory_effect_played_ = false;

            session_->RestartCurrentMode();
        });
}
void BattleScene::update(float dt)
{
    if (!session_)
    {
        return;
    }

    if (session_->IsCoop())
    {
        session_->Tick();
    }

    refresh_timer_ += dt;

    if (refresh_timer_ < 0.1f)
    {
        return;
    }

    refresh_timer_ = 0.0f;

    const auto& notice = session_->LastNotice();

    if (notice != last_notice_)
    {
        last_notice_ = notice;

        if (!notice.empty())
        {
            ui_helper::ShowToast(
                this,
                notice);
        }
    }

    if (!session_->IsCoop())
    {
        return;
    }

    const auto current = session_->GetSnapshot();

    if (current.round != snapshot_.round ||
        current.phase != snapshot_.phase ||
        current.active_player_id !=
        snapshot_.active_player_id ||
        current.log != snapshot_.log ||
        current.players.size() !=
        snapshot_.players.size() ||
        current.enemies.size() !=
        snapshot_.enemies.size())
    {
        RefreshFromSnapshot();
    }
}*/