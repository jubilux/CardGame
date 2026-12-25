#include "BattleScene.h"
#include "Network/NetworkBattleSync.h"

#include "BattleHUDLayer.h"
#include "BattleLogPanel.h"

#include "Cards/CardFactory.h"

#include "Cards/HandLayer.h"
#include "Cards/CardView.h"
#include "Cards/RelicLayer.h"
#include "Cards/PotionFactory.h"
#include "Cards/PotionLayer.h"

#include "Adventure/EnemyView.h"

#include "UI/UIHelper.h"

#include <algorithm>
#include <new>
#include <utility>
#include <string>
#include <cmath>

USING_NS_CC;

namespace
{
    // 回合结束时播放剩余手牌进入弃牌堆的动画
    float PlayEndTurnDiscardAnimation(
        Node* scene,
        HandLayer* handLayer,
        const PlayerSnapshot& player)
    {
        if (!scene || !handLayer || player.hand.empty())
        {
            return 0.0f;
        }

        // 单张卡牌飞行时间
        constexpr float flightTime = 0.28f;

        // 相邻卡牌飞出的时间间隔
        constexpr float interval = 0.05f;

        // 弃牌堆中心位置
        const Vec2 discardPosition(1185.0f, 165.0f);

        int index = 0;

        for (const auto& card : player.hand)
        {
            // 获取原有手牌节点
            const std::string cardName =
                "hand." + std::to_string(card.instance_id);

            auto* original =
                handLayer->getChildByName(cardName);

            if (!original)
            {
                continue;
            }

            // 创建临时卡牌副本
            // 避免影响 HandLayer 内部的手牌管理
            auto* copy =
                CardView::Create(card.card_id);

            if (!copy)
            {
                continue;
            }

            // 获取实际卡牌显示节点
            Node* visual = original;

            for (auto* child : original->getChildren())
            {
                if (child->getChildByName("card.body"))
                {
                    visual = child;
                    break;
                }
            }

            // 获取原卡牌的实际中心
            const auto size =
                visual->getContentSize();

            const Vec2 worldPosition =
                visual->convertToWorldSpace(
                    Vec2(
                        size.width * 0.5f,
                        size.height * 0.5f));

            const Vec2 startPosition =
                scene->convertToNodeSpace(worldPosition);

            // 继承原卡牌缩放比例
            float startScale =
                original->getScaleX();

            if (visual != original)
            {
                startScale *= visual->getScaleX();
            }

            copy->setPosition(startPosition);

            copy->setScale(startScale);

            copy->setRotation(original->getRotation());

            scene->addChild(copy, 12);

            // =====================================
            // 贝塞尔曲线飞行轨迹
            // =====================================

            const Vec2 delta =
                discardPosition - startPosition;

            ccBezierConfig path;

            path.controlPoint_1 =
                startPosition +
                delta * 0.20f +
                Vec2(0, 130);

            path.controlPoint_2 =
                startPosition +
                delta * 0.75f +
                Vec2(0, 100);

            path.endPosition = discardPosition;

            // 弧线飞行
            auto* fly =
                EaseSineInOut::create(
                    BezierTo::create(
                        flightTime,
                        path));

            // 飞行过程中逐渐缩小
            auto* shrink =
                ScaleTo::create(
                    flightTime,
                    0.035f);

            // 飞行过程中轻微旋转
            auto* rotate =
                RotateTo::create(
                    flightTime,
                    35.0f);

            // 同时执行移动、缩放、旋转
            auto* animation =
                Spawn::create(
                    fly,
                    shrink,
                    rotate,
                    nullptr);

            // 每张牌依次飞出
            copy->runAction(
                Sequence::create(
                    DelayTime::create(
                        interval * index),
                    animation,
                    RemoveSelf::create(),
                    nullptr));

            ++index;
        }

        if (index == 0)
        {
            return 0.0f;
        }

        // 计算所有卡牌完成动画所需时间
        const float totalTime =
            flightTime +
            interval * (index - 1);

        // =====================================
        // 弃牌堆金色光圈反馈
        // =====================================

        auto* ring = DrawNode::create();

        ring->drawCircle(
            Vec2::ZERO,
            32.0f,
            0.0f,
            48,
            false,
            Color4F(
                1.0f,
                0.80f,
                0.35f,
                0.95f));

        ring->setPosition(discardPosition);

        ring->setScale(0.0f);

        scene->addChild(ring, 11);

        ring->runAction(
            Sequence::create(
                DelayTime::create(totalTime),
                Spawn::create(
                    ScaleTo::create(
                        0.16f,
                        1.4f),
                    FadeOut::create(
                        0.16f),
                    nullptr),
                RemoveSelf::create(),
                nullptr));

        return totalTime;
    }
}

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

BattleScene* BattleScene::CreateOnline(std::shared_ptr<NetworkBattleSync> link)
{
    if (!link || !link->Revision() || link->Snapshot().players.size() != 2) return nullptr;
    auto* page = new (std::nothrow) BattleScene();
    if (!page) return nullptr;
    page->link_ = std::move(link);
    page->local_player_id_ = page->link_->LocalPlayerId();
    BattleSetup setup;
    setup.mode = GameMode::Cooperative;
    if (!page->InitWithSetup(setup)) { delete page; return nullptr; }
    page->autorelease();
    return page;
}

bool BattleScene::InitWithSetup(const BattleSetup& setup)
{
    if (!Scene::init() || (!link_ && !battle_.StartBattle(setup).IsOk())) return false;
    setup_ = setup;

    CreateBackground();

    if (!CreateBattleAreas()) return false;

    CreateHUD();

    RefreshFromSnapshot();

    scheduleUpdate();

    return true;
}


namespace
{
    // 坐标按 harbor.png 在 1280×720 设计画布上的可见区域标定。
    // 整层在背景图和压暗遮罩之间，不修改角色、手牌或触摸区域。
    void AddHarborAmbience(Node* scene)
    {
        auto* fx = DrawNode::create();
        scene->addChild(fx, -14);
        fx->schedule([fx, t = 0.f](float dt) mutable {
            t += dt;
            fx->clear();

            const Vec2 beacon(672.f, 617.f);
            // 灯塔光束由内到外逐段衰减；模拟灯头转向远处时的透视收缩。
            const float sweep = t * .53f;
            const float side = std::cos(sweep);
            const float strength = .45f + .55f * std::abs(side);
            const Vec2 ray(405.f * side, -72.f + 34.f * std::sin(sweep));
            for (int pass = 1; pass <= 3; ++pass)
            {
                const Vec2 spread(0.f, pass * 14.f * strength);
                for (int j = 0; j < 16; ++j)
                {
                    const float u = j / 16.f, v = (j + 1) / 16.f;
                    const Vec2 p = beacon + (ray - spread) * u;
                    const Vec2 q = beacon + (ray + spread) * u;
                    const Vec2 r = beacon + (ray + spread) * v;
                    const Vec2 s = beacon + (ray - spread) * v;
                    const float alpha = .053f * strength * (1.f - u) * (1.f - u);
                    const Color4F light(1.f, .87f, .53f, alpha);
                    fx->drawTriangle(p, q, r, light);
                    fx->drawTriangle(p, r, s, light);
                }
            }

            auto lamp = [fx, t](Vec2 center, float radius, float phase) {
                const float power = .83f + .11f * std::sin(3.1f * t + phase)
                    + .06f * std::sin(7.3f * t + 2.3f * phase);
                for (int i = 9; i > 0; --i)
                {
                    const float f = i / 9.f;
                    fx->drawSolidCircle(center, radius * f * power, 0, 32,
                        Color4F(1.f, .66f + .23f * (1.f - f), .24f, (.092f - .078f * f) * power));
                }
                };
            lamp(beacon, 39.f, 1.7f);
            lamp(Vec2(76.f, 426.f), 47.f, .2f);
            lamp(Vec2(1209.f, 426.f), 47.f, 3.6f);

            // 远处海面：细长的冷色碎光与灯塔正下方的暖色倒影。
            for (int i = 0; i < 52; ++i)
            {
                const float seed = i * 2.39996f;
                const float w = t * (1.15f + .17f * (i % 5)) + seed;
                const float pulse = .5f + .5f * std::sin(w);
                const bool warm = i % 4 == 0;
                const float x = warm ? 696.f + 22.f * std::sin(seed)
                    : 125.f + static_cast<float>((i * 317) % 1040);
                const float y = 309.f + static_cast<float>((i * 19) % 49);
                const Vec2 p(x + 6.f * std::sin(w * .66f), y + 1.4f * std::cos(w));
                const Vec2 half((2.f + i % 8) * (.35f + pulse), .22f * std::sin(w));
                const float alpha = pulse * pulse * (warm ? .53f : .39f);
                fx->drawSegment(p - half, p + half, warm ? .81f : .56f,
                    warm ? Color4F(1.f, .8f, .4f, alpha) : Color4F(.53f, 1.f, .97f, alpha));
            }
            }, 1.f / 30.f, "harbor.ambience");
    }
} // namespace
namespace
{
    std::string GetBattleBackgroundPath(
        const std::string& title)
    {
        const std::string directory =
            "res/backgrounds/";

        std::string filename = "harbor.png";

        if (title == "盐雾矿坑")
        {
            filename = "mine.png";
        }
        else if (title == "古旧钟楼" ||
            title == "旧灯塔廊")
        {
            filename = "clocktower.png";
        }
        else if (title == "潮汐港湾" ||
            title == "礁石水道")
        {
            filename = "coast.png";
        }
        else if (title == "废弃仓库")
        {
            filename = "warehouse.png";
        }
        else if (title == "守望哨站")
        {
            filename = "watchpost.png";
        }
        else if (title == "断钟尖塔")
        {
            filename = "boss.png";
        }

        const std::string path =
            directory + filename;

        if (!FileUtils::getInstance()
            ->isFileExist(path))
        {
            CCLOG(
                "Background missing: %s",
                path.c_str());

            return directory + "harbor.png";
        }

        return path;
    }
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

    // 根据地图节点选择战斗背景
    const std::string path =
        GetBattleBackgroundPath(setup_.node_title);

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
        Vec2(25, 592));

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

    if (!link_ && setup_.mode == GameMode::SinglePlayer)
    {
        potion_layer_ = PotionLayer::create();
        if (!potion_layer_) return false;
        potion_layer_->setPosition(Vec2(365, 663));
        potion_layer_->SetOnSelect([this](int index, PotionId id) {
            SelectPotion(index, id);
            });
        addChild(potion_layer_, 11);

        if (!InitPotionOverlay()) return false;
    }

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

    // 只查询已完成结算的单机玩家牌堆，查询不会从战斗层取走任何牌。
    hud_layer_->SetPileCallback([this](PileType type) {
        if (setup_.mode != GameMode::SinglePlayer || !IsMyTurn() ||
            dragging_ || played_card_id_ || resolving_turn_ ||
            has_pending_snapshot_ || IsPlayingBattleEvents() ||
            hud_layer_->IsPileOpen()) return;

        const auto* player = GetLocalPlayer();
        const auto cards = battle_.GetPileCards(local_player_id_, type);
        if (!player || !cards) return;
        const int count = type == PileType::Draw
            ? player->draw_count : player->discard_count;
        if (static_cast<int>(cards->size()) != count) return;

        CancelDrag();
        CancelPotionTarget();
        hud_layer_->OpenPile(type, *cards);
        RefreshPotions();
        });
}

// 纯表现层：短促上跳、回落、淡出。新的阶段替换旧动画，不阻塞操作。
void BattleScene::ShowPhase(
    const std::string& first,
    const std::string& next)
{
    constexpr int kPhaseTag = 61427;

    // 移除上一条尚未结束的回合提示
    if (auto* old = getChildByTag(kPhaseTag))
    {
        old->removeFromParent();
    }

    auto* banner = Node::create();

    auto* director = Director::getInstance();

    const auto visible = director->getVisibleSize();
    const auto origin = director->getVisibleOrigin();

    // 屏幕中央
    banner->setPosition(
        origin + Vec2(
            visible.width * 0.5f,
            visible.height * 0.5f));

    addChild(banner, 8, kPhaseTag);

    // 创建回合跳字
    auto jump = [banner](
        const std::string& text,
        float delay,
        float hold)
        {
            // 与敌人名称使用相同的字体和颜色
            auto* title = ui_helper::CreateLabel(
                text,
                44.0f,
                Color4B(239, 208, 137, 255));

            // 黑色阴影，不使用描边
            title->enableShadow(
                Color4B(0, 0, 0, 220),
                Size(2, -2),
                2);

            // 初始状态
            title->setPosition(Vec2(0, -16));
            title->setScale(0.78f);
            title->setOpacity(0);

            banner->addChild(title);

            // 跳字动画
            title->runAction(
                Sequence::create(

                    // 延迟出现
                    DelayTime::create(delay),

                    // 淡入、上移、放大
                    Spawn::create(
                        FadeIn::create(0.09f),

                        EaseSineOut::create(
                            MoveBy::create(
                                0.14f,
                                Vec2(0, 23))),

                        EaseSineOut::create(
                            ScaleTo::create(
                                0.14f,
                                1.08f)),

                        nullptr),

                    // 轻微回弹
                    Spawn::create(
                        MoveBy::create(
                            0.10f,
                            Vec2(0, -7)),

                        ScaleTo::create(
                            0.10f,
                            1.0f),

                        nullptr),

                    // 保持显示
                    DelayTime::create(hold),

                    // 向上漂浮并淡出
                    Spawn::create(
                        FadeOut::create(0.18f),

                        MoveBy::create(
                            0.18f,
                            Vec2(0, 12)),

                        nullptr),

                    nullptr));
        };

    // 根据提示类型调整停留时间
    const bool opening =
        first == "战斗开始";

    const bool result =
        first == "战斗胜利" ||
        first == "战斗失败";

    const float delay =
        opening ? 0.20f : 0.01f;

    const float hold =
        result ? 0.94f :
        (next.empty() ? 0.36f : 0.24f);

    // 第一条提示
    jump(first, delay, hold);

    // 第二条提示
    if (!next.empty())
    {
        jump(
            next,
            delay + hold + 0.43f,
            0.34f);
    }

    // 动画结束后自动释放节点
    banner->runAction(
        Sequence::create(
            DelayTime::create(
                delay + hold +
                (next.empty() ? 0.46f : 1.24f)),

            RemoveSelf::create(),

            nullptr));
}

bool BattleScene::CanUsePotion() const
{
    return potion_layer_ && !link_ && setup_.mode == GameMode::SinglePlayer &&
        IsMyTurn() && !dragging_ && !played_card_id_ && !resolving_turn_ &&
        !has_pending_snapshot_ && !IsPlayingBattleEvents() &&
        hud_layer_ && !hud_layer_->IsPileOpen();
}

void BattleScene::RefreshPotions()
{
    if (!potion_layer_) return;
    const auto* player = GetLocalPlayer();
    const bool allowed = CanUsePotion();
    if (!allowed) CancelPotionTarget();
    const bool visible = player && !snapshot_.IsFinished() &&
        hud_layer_ && !hud_layer_->IsPileOpen();
    if (visible != potion_layer_->isVisible()) potion_layer_->setVisible(visible);
    // PotionLayer 内部会跳过数据及可用性未变化的刷新。
    potion_layer_->Refresh(player ? player->potions : PotionSlots{},
        allowed && pending_potion_.slot_index < 0);
}

bool BattleScene::InitPotionOverlay()
{
    // 子按钮优先接收事件；余下的触点由遮罩吞掉，不穿透到手牌和结束回合。
    potion_overlay_ = Node::create();
    potion_overlay_->setVisible(false);
    addChild(potion_overlay_, 31);
    potion_menu_ = Node::create();
    potion_overlay_->addChild(potion_menu_);
    auto* panel = DrawNode::create();
    const Vec2 border[] = { { -109,-35 },{ -102,-42 },{ 102,-42 },{ 109,-35 },
                           { 109,35 },{ 102,42 },{ -102,42 },{ -109,35 } };
    panel->drawPolygon(border, 8, Color4F(.036f, .085f, .12f, .98f),
        .8f, Color4F(.76f, .63f, .38f, 1));
    potion_menu_->addChild(panel);

    const Color4B gold(245, 219, 157, 255);
    potion_title_ = ui_helper::CreateLabel("", 18, gold);
    potion_title_->setPosition(Vec2(0, 20));
    potion_menu_->addChild(potion_title_, 1);
    auto* use = ui_helper::CreateButton("使用", Size(92, 36),
        [this]() { ChoosePotionAction(false); });
    auto* drop = ui_helper::CreateButton("丢弃", Size(92, 36),
        [this]() { ChoosePotionAction(true); });
    if (!use || !drop) return false;
    use->setPosition(Vec2(-50, -16));
    drop->setPosition(Vec2(50, -16));
    potion_menu_->addChild(use, 1);
    potion_menu_->addChild(drop, 1);

    potion_aim_ = DrawNode::create();
    potion_overlay_->addChild(potion_aim_, 1);
    potion_tip_ = ui_helper::CreateLabel("", 17, gold);
    potion_tip_->setPosition(Vec2(848, 624));
    potion_tip_->enableOutline(Color4B(7, 14, 22, 240), 2);
    potion_overlay_->addChild(potion_tip_, 2);

    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
        if (pending_potion_.slot_index < 0) return;
        if (aiming_potion_) AimPotionAt(Vec2(e->getCursorX(), e->getCursorY()));
        e->stopPropagation();
        };
    mouse->onMouseDown = [this](EventMouse* e) {
        if (pending_potion_.slot_index >= 0 &&
            e->getMouseButton() == EventMouse::MouseButton::BUTTON_RIGHT) {
            CancelPotionTarget();
            e->stopPropagation();
        }
        };
    auto* keys = EventListenerKeyboard::create();
    keys->onKeyPressed = [this](EventKeyboard::KeyCode code, Event* e) {
        if (pending_potion_.slot_index >= 0 && code == EventKeyboard::KeyCode::KEY_ESCAPE) {
            CancelPotionTarget();
            e->stopPropagation();
        }
        };
    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* t, Event*) {
        if (pending_potion_.slot_index < 0) return false;
        if (potion_touch_ != -1) return true;
        potion_touch_ = t->getID();
        if (aiming_potion_) AimPotionAt(t->getLocation());
        return true;
        };
    touch->onTouchMoved = [this](Touch* t, Event*) {
        if (aiming_potion_ && t->getID() == potion_touch_) AimPotionAt(t->getLocation());
        };
    touch->onTouchCancelled = [this](Touch* t, Event*) {
        if (t->getID() == potion_touch_) CancelPotionTarget();
        };
    touch->onTouchEnded = [this](Touch* t, Event*) {
        if (t->getID() != potion_touch_) return;
        potion_touch_ = -1;
        if (!aiming_potion_) {
            if (!Rect(-109, -42, 218, 84).containsPoint(
                potion_menu_->convertToNodeSpace(t->getLocation()))) CancelPotionTarget();
            return;
        }
        auto cmd = pending_potion_;
        cmd.target_id = AimPotionAt(t->getLocation());
        if (cmd.target_id != 0) SubmitPotion(cmd);
        else CancelPotionTarget();
        };
    auto* dispatch = getEventDispatcher();
    dispatch->addEventListenerWithSceneGraphPriority(mouse, potion_overlay_);
    dispatch->addEventListenerWithSceneGraphPriority(keys, potion_overlay_);
    dispatch->addEventListenerWithSceneGraphPriority(touch, potion_overlay_);
    return true;
}

void BattleScene::CancelPotionTarget()
{
    if (pending_potion_.slot_index < 0) return;
    pending_potion_ = UsePotionCommand{};
    potion_touch_ = -1;
    aiming_potion_ = false;
    potion_aim_->clear();
    potion_overlay_->setVisible(false);
}

void BattleScene::SelectPotion(int index, PotionId id)
{
    if (!CanUsePotion() || pending_potion_.slot_index >= 0) return;
    const auto* player = GetLocalPlayer();
    const auto box = potion_layer_->GetSlotWorldBounds(index);
    auto potion = potion_factory::Create(id);
    if (!player || !box || !potion || index < 0 || index >= config::kPotionSlotCount ||
        player->potions[index] != id) return;

    pending_potion_ = UsePotionCommand{ local_player_id_, index, id, 0, 0 };
    // 通过药水栏自己的 setVisible 清空旧悬浮提示，不访问其内部节点。
    potion_layer_->setVisible(false);
    potion_layer_->setVisible(true);
    potion_origin_ = potion_overlay_->convertToNodeSpace(Vec2(box->getMidX(), box->getMidY()));
    potion_menu_->setPosition(Vec2(potion_origin_.x, potion_origin_.y - 73));
    potion_title_->setString(potion->Info().name);
    potion_menu_->setVisible(true);
    potion_tip_->setVisible(false);
    potion_overlay_->setVisible(true);
    RefreshPotions();
}

void BattleScene::ChoosePotionAction(bool discard)
{
    if (pending_potion_.slot_index < 0 || aiming_potion_) return;
    auto cmd = pending_potion_;
    auto potion = potion_factory::Create(cmd.potion_id);
    if (!CanUsePotion() || !potion) { CancelPotionTarget(); return; }
    const auto& info = potion->Info();
    if (discard) {
        CancelPotionTarget();
        ui_helper::ShowConfirmDialog(this, "丢弃药水", "确定丢弃" + info.name + "吗？",
            [this, cmd]() {
                if (!CanUsePotion() || pending_potion_.slot_index >= 0) return;
                const auto result = battle_.SubmitDiscardPotion(
                    cmd.player_id, cmd.slot_index, cmd.potion_id);
                if (result.IsOk()) RefreshFromSnapshot();
                else ui_helper::ShowToast(this, result.message, true);
            });
        return;
    }
    if (info.target == TargetType::Self) {
        cmd.target_id = cmd.player_id;
        SubmitPotion(cmd);
        return;
    }
    if (info.target != TargetType::SingleEnemy) { CancelPotionTarget(); return; }
    aiming_potion_ = true;
    potion_touch_ = -1;
    potion_menu_->setVisible(false);
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID || CC_TARGET_PLATFORM == CC_PLATFORM_IOS
    potion_tip_->setString("点击敌人使用" + info.name + " · 点空白取消");
#else
    potion_tip_->setString("点击确认使用" + info.name + " · Esc 或右键取消");
#endif
    potion_tip_->setVisible(true);
    AimPotionAt(potion_overlay_->convertToWorldSpace(potion_origin_ + Vec2(-50, -89)));
}

EntityId BattleScene::AimPotionAt(const Vec2& world)
{
    auto* ink = potion_aim_;
    ink->clear();
    Vec2 end = potion_overlay_->convertToNodeSpace(world);
    const Vec2 start = potion_origin_;
    const Color4F coral(1.f, .37f, .21f, 1.f);
    const Color4F glow(1.f, .23f, .10f, .24f);
    EntityId hit = 0;
    for (auto* view : enemy_views_) {
        if (!view || !view->isVisible()) continue;
        const auto id = view->GetEnemyId();
        const auto alive = std::any_of(snapshot_.enemies.begin(), snapshot_.enemies.end(),
            [id](const EnemySnapshot& e) { return e.id == id && e.hp > 0; });
        const auto size = view->getContentSize();
        if (!alive || !Rect(0, 0, size.width, size.height).containsPoint(
            view->convertToNodeSpace(world))) continue;
        hit = id;
        const auto corner = [this, view](Vec2 p) {
            return potion_overlay_->convertToNodeSpace(view->convertToWorldSpace(p));
            };
        end = corner(Vec2(size.width * .5f, size.height * .5f));
        for (int x : {-1, 1}) for (int y : {-1, 1}) {
            Vec2 c = corner(Vec2(x < 0 ? 0.f : size.width, y < 0 ? 0.f : size.height));
            ink->drawSegment(c, c - Vec2(16.f * x, 0), 1.35f, coral);
            ink->drawSegment(c, c - Vec2(0, 16.f * y), 1.35f, coral);
        }
        break;
    }
    if (start.distance(end) < 16.f) return hit;
    const Vec2 control(start.x + (end.x - start.x) * .55f, start.y + (end.y - start.y) * .18f);
    Vec2 dir = end - control;
    dir.normalize();
    const Vec2 side(-dir.y, dir.x);
    const Vec2 neck = end - dir * 13.f;
    Vec2 prev = start;
    for (int i = 1; i <= 40; ++i) {
        const float t = i / 40.f, u = 1.f - t;
        const Vec2 p = start * (u * u) + control * (2 * u * t) + neck * (t * t);
        ink->drawSegment(prev, p, 3.2f, glow);
        ink->drawSegment(prev, p, 1.35f, coral);
        prev = p;
    }
    ink->drawTriangle(end, neck + side * 6.f, neck - side * 6.f, coral);
    ink->drawSolidCircle(start, 3.f, 0, 16, coral);
    return hit;
}

void BattleScene::SubmitPotion(UsePotionCommand cmd)
{
    const bool allowed = CanUsePotion();
    CancelPotionTarget();
    if (!allowed) return;
    const auto result = battle_.SubmitUsePotion(cmd);
    if (!result.IsOk())
    {
        ui_helper::ShowToast(this, result.message, true);
        RefreshPotions();
        return;
    }
    // 与出牌共用战斗事件播放和最终快照提交，但不调用手牌出牌回调。
    RefreshFromSnapshot();
    RefreshPotions();
}

void BattleScene::RefreshFromSnapshot()
{
    CancelPotionTarget();
    if (link_) {
        CancelDrag();
        selected_card_id_ = 0;
        const bool opening = !display_initialized_;
        const int lastRound = snapshot_.round;
        const auto previous = snapshot_.active_player_id;
        seen_revision_ = link_->Revision();
        snapshot_ = link_->Snapshot();
        display_initialized_ = true;
        RefreshAllViews();
        // 联机通常只收到结算后快照；跨轮时补一次敌方提示，不在出牌时重播。
        if (!snapshot_.IsFinished() && snapshot_.phase == BattlePhase::PlayerTurn) {
            const std::string turn = IsMyTurn() ? "我方回合" : "队友回合";
            if (opening) ShowPhase("战斗开始", turn);
            else if (snapshot_.round > lastRound) ShowPhase("敌方回合", turn);
            else if (previous != snapshot_.active_player_id) ShowPhase(turn);
        }
        return;
    }
    CancelDrag();

    selected_card_id_ = 0;

    // 获取本次战斗产生的事件
    CollectBattleEvents();

    // 读取战斗核心的最终状态
    const BattleSnapshot latest =
        battle_.GetSnapshot();

    // =====================================
    // 1. 首次进入战斗
    // =====================================

    if (!display_initialized_)
    {
        snapshot_ = latest;

        display_initialized_ = true;

        has_pending_snapshot_ = false;

        resolving_turn_ = false;

        // 初始快照已包含开局遗物、抽牌等效果
        // 避免再次通过动画事件重复加盾
        event_queue_.clear();

        event_wait_time_ = 0.0f;

        RefreshAllViews();
        if (!snapshot_.IsFinished())
            ShowPhase("战斗开始", IsMyTurn() ? "我方回合" : "队友回合");

        PlayFullHandDraw();

        return;
    }

    // =====================================
    // 2. 没有需要播放的事件
    // =====================================

    if (event_queue_.empty() &&
        event_wait_time_ <= 0.0f)
    {
        snapshot_ = latest;

        has_pending_snapshot_ = false;

        resolving_turn_ = false;

        RefreshAllViews();

        return;
    }

    // =====================================
    // 3. 保存最终战斗状态
    // =====================================

    pending_snapshot_ = latest;

    has_pending_snapshot_ = true;

    // 判断本次是否为结束回合
    resolving_turn_ = std::any_of(
        event_queue_.begin(),
        event_queue_.end(),

        [](const BattleEvent& event)
        {
            return event.type ==
                BattleEventType::PlayerTurnEnd;
        });

    // =====================================
    // 4. 普通出牌
    // =====================================

    if (!resolving_turn_)
    {
        // 出牌后手牌、能量、牌堆立即变化
        // 生命、护盾、中毒留给动画事件更新
        for (auto& player : snapshot_.players)
        {
            for (const auto& next :
                pending_snapshot_.players)
            {
                if (player.id != next.id)
                {
                    continue;
                }

                player.energy = next.energy;

                player.hand = next.hand;

                player.draw_count =
                    next.draw_count;

                player.discard_count =
                    next.discard_count;

                player.relics = next.relics;
                player.potions = next.potions;

                break;
            }
        }

        RefreshHand();

        hud_layer_->Refresh(
            snapshot_,
            local_player_id_);
    }
    else
    {
        // =====================================
        // 5. 结束回合
        // =====================================

        // 隐藏已结束回合的手牌
        // 避免下一轮手牌提前出现
        hand_layer_->setVisible(false);

        hint_label_->setString("");
    }

    RefreshPotions();

    // 禁止动画期间提前进入下一关
    continue_button_->setVisible(false);

    // 动画期间禁用结束回合按钮
    hud_layer_->SetAnimationBusy(true);
}

// =========================================
// 刷新完整战斗界面
// =========================================

void BattleScene::RefreshAllViews()
{
    if (!link_ && snapshot_.active_player_id > 0)
    {
        local_player_id_ =
            snapshot_.active_player_id;
    }

    selected_card_id_ = 0;

    // 顶部状态栏
    hud_layer_->Refresh(
        snapshot_,
        local_player_id_);

    // 战斗日志
    log_panel_->Refresh(
        snapshot_.log);

    // 玩家界面
    RefreshPlayers();

    // 敌人界面
    RefreshEnemies();

    // 手牌
    RefreshHand();

    // 遗物
    const auto* player =
        GetLocalPlayer();

    if (player)
    {
        relic_layer_->Refresh(
            player->relics);
    }
    else
    {
        relic_layer_->Refresh({});
    }

    RefreshPotions();

    // 重置继续按钮
    continue_button_->setEnabled(true);

    continue_button_->setVisible(false);

    // 保持原来的中央提示隐藏
    if (snapshot_.IsFinished())
    {
        hint_label_->setString("");

        hand_layer_->setVisible(false);
    }
    else if (!IsMyTurn())
    {
        hint_label_->setString(
            "等待其他角色行动");
    }
    else
    {
        hint_label_->setString("");
    }

    hud_layer_->SetAnimationBusy(
        IsPlayingBattleEvents());
}

// =========================================
// 仅刷新战斗中的生命、状态和意图
// =========================================

void BattleScene::RefreshCombatVisuals()
{
    // 玩家生命、护盾、中毒
    RefreshPlayers();

    // 敌人生命、护盾、中毒
    RefreshEnemies();

    // 顶部状态栏和能量球
    hud_layer_->Refresh(
        snapshot_,
        local_player_id_);

    // 动画播放时继续禁止操作
    hud_layer_->SetAnimationBusy(
        IsPlayingBattleEvents() ||
        has_pending_snapshot_);
}

// =========================================
// 所有动画结束后，同步真实战斗结果
// =========================================

void BattleScene::CommitPendingSnapshot()
{
    if (!has_pending_snapshot_)
    {
        return;
    }

    if (IsPlayingBattleEvents())
    {
        return;
    }

    // 保存本次是否为回合切换
    const bool newTurn = resolving_turn_;

    // 提交最新战斗状态
    snapshot_ = std::move(
        pending_snapshot_);

    pending_snapshot_ = BattleSnapshot{};

    has_pending_snapshot_ = false;

    resolving_turn_ = false;

    // 先创建并刷新手牌
    RefreshAllViews();

    // 再调用抽牌动画
    if (newTurn &&
        !snapshot_.IsFinished() &&
        IsMyTurn())
    {
        PlayFullHandDraw();
    }

    hud_layer_->SetAnimationBusy(
        IsPlayingBattleEvents());
}

// =========================================
// 根据单个战斗事件更新显示快照
// 不修改 BattleManager 中的实际数据
// =========================================

void BattleScene::ApplyVisualEvent(
    const BattleEvent& event)
{
    if (!has_pending_snapshot_)
    {
        return;
    }

    Vitals* target = nullptr;

    // =====================================
    // 1. 查找玩家
    // =====================================

    for (auto& player : snapshot_.players)
    {
        if (player.id == event.target_id)
        {
            target = &player;

            break;
        }
    }

    // =====================================
    // 2. 查找敌人
    // =====================================

    if (!target)
    {
        for (auto& enemy : snapshot_.enemies)
        {
            if (enemy.id == event.target_id)
            {
                target = &enemy;

                break;
            }
        }
    }

    // =====================================
    // 3. 根据事件更新状态
    // =====================================

    switch (event.type)
    {
        // 普通生命伤害
        case BattleEventType::Damage:
        {
            if (target)
            {
                target->hp = std::max(
                    0,
                    target->hp - event.value);
            }

            break;
        }

        // 护盾抵挡伤害
        case BattleEventType::BlockAbsorbed:
        {
            if (target)
            {
                target->block = std::max(
                    0,
                    target->block - event.value);
            }

            break;
        }

        // 获得护盾
        case BattleEventType::GainBlock:
        {
            if (target)
            {
                target->block += event.value;
            }

            break;
        }

        // 施加中毒
        case BattleEventType::ApplyPoison:
        {
            if (target)
            {
                target->poison += event.value;
            }

            break;
        }

        // 中毒伤害
        case BattleEventType::PoisonDamage:
        {
            if (target)
            {
                target->hp = std::max(
                    0,
                    target->hp - event.value);

                target->poison = std::max(
                    0,
                    target->poison - 1);
            }

            break;
        }

        // 消耗中毒
        case BattleEventType::ConsumePoison:
        {
            if (target)
            {
                target->poison = std::max(
                    0,
                    target->poison - event.value);
            }

            break;
        }

        // Boss 狂暴
        case BattleEventType::BossEnrage:
        {
            for (auto& enemy : snapshot_.enemies)
            {
                if (enemy.id != event.target_id)
                {
                    continue;
                }

                enemy.enraged = true;

                // 同步 Boss 更新后的行动意图
                for (const auto& next :
                    pending_snapshot_.enemies)
                {
                    if (next.id == enemy.id &&
                        !resolving_turn_)
                    {
                        enemy.intent = next.intent;

                        break;
                    }
                }

                break;
            }

            break;
        }

        // 敌方回合开始
        case BattleEventType::EnemyTurnStart:
        {
            snapshot_.phase =
                BattlePhase::EnemyTurn;

            snapshot_.active_player_id = 0;

            // 敌人回合开始时清除旧护盾
            for (auto& enemy : snapshot_.enemies)
            {
                if (enemy.hp > 0)
                {
                    enemy.block = 0;
                }
            }

            break;
        }

        // 实体死亡

        {
            if (target)
            {
                target->hp = 0;
            }

            break;
        }

        default:

            return;
    }

    // 局部刷新界面
    RefreshCombatVisuals();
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

            const float y = 360.0f;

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
        65.0f,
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

        // 角色立绘整体缩放比例
        constexpr float kPlayerArtScale = 0.90f;

        view.base_scale = std::min(
            max_width / size.width,
            max_height / size.height)
            * kPlayerArtScale;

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
    // 3. 左上角的 HUD 已显示角色名，立绘上方留空。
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

    view.guard = BattleHUDLayer::CreateGuard(view.hp_width, view.guard_value);
    view.guard->setPosition(Vec2(0, -143));
    view.root->addChild(view.guard, 6);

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
    BattleHUDLayer::RefreshGuard(view.guard, view.guard_value, dead ? 0 : player.block);
    const std::string status = player.poison > 0
        ? "中毒 " + std::to_string(player.poison) : "";
    view.status_label->setTextColor(
        Color4B(130, 255, 100, 255));

    if (view.status_label->getString() != status)
    {
        view.status_label->setString(status);
    }

    view.status_label->setVisible(
        !status.empty() && !dead);

    // 阵亡时的显示状态
    if (dead)
    {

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
   // 有护盾时蓝色，无护盾时红色
    const Color4F hp_color =
        player.block > 0
        ? Color4F(0.12f, 0.52f, 0.92f, 1.0f)
        : Color4F(0.82f, 0.16f, 0.18f, 1.0f);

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

        const float spacing = 245.0f;

        // 单个敌人时靠右，多个敌人时避免遮挡战斗日志
        const float centerX =
            count == 1 ? 1000.0f :
            count == 2 ? 885.0f :
            855.0f;

        const float start_x =
            centerX -
            (static_cast<float>(count) - 1.0f) *
            spacing * 0.5f;

        const float formation_spacing = count == 3 ? 225.0f : spacing;
        const float formation_start_x =
            count == 3 ? centerX - formation_spacing : start_x;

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
                formation_start_x +
                static_cast<float>(i) * formation_spacing,
                228.0f);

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

void BattleScene::PlayDrawCards(
    const std::vector<CardInstanceId>& ids)
{
    if (!hand_layer_ ||
        ids.empty() ||
        !IsMyTurn() ||
        snapshot_.IsFinished())
    {
        return;
    }

    // 调用成员二提供的抽牌动画
    const float duration =
        hand_layer_->PlayDrawAnimation(ids);

    if (duration > 0.0f)
    {
        // 等待抽牌动画播放完成
        event_wait_time_ = std::max(
            event_wait_time_,
            duration);
        RefreshPotions();

        if (hud_layer_)
        {
            hud_layer_->SetAnimationBusy(true);
        }
    }
}

void BattleScene::PlayFullHandDraw()
{
    const auto* player = GetLocalPlayer();

    if (!player)
    {
        return;
    }

    std::vector<CardInstanceId> ids;

    ids.reserve(player->hand.size());

    for (const auto& card : player->hand)
    {
        ids.push_back(card.instance_id);
    }

    PlayDrawCards(ids);
}

bool BattleScene::SubmitCard(EntityId target_id)
{
    if (played_card_id_ || !IsValidTarget(target_id)) return false;
    const auto id = selected_card_id_;
    if (link_) {
        // 不在拖拽回调内销毁卡牌，下一帧收到权威快照后才确认出牌。
        link_->SubmitAction(id, target_id, false);
        awaiting_ = true;
        reply_time_ = 0;
        played_card_id_ = id;
        selected_card_id_ = 0;
        return true;
    }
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
    if (link_ && (awaiting_ || link_->Stage() != NetStage::Fight)) return false;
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
    CancelPotionTarget();
    if (hud_layer_ && hud_layer_->IsPileOpen()) return;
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
    if (link_) {
        link_->SubmitAction(0, 0, true);
        awaiting_ = true;
        reply_time_ = 0;
        return;
    }
    auto result = battle_.SubmitEndTurn(local_player_id_);
    if (!result.IsOk()) ui_helper::ShowToast(this, result.message, true);
    RefreshFromSnapshot();
}

void BattleScene::OnReturnToMenu()
{
    CancelPotionTarget();
    if (hud_layer_ && hud_layer_->IsPileOpen()) return;
    CancelDrag();

    if (menu_)
    {
        ui_helper::ShowConfirmDialog(
            this,
            "返回菜单",
            link_ ? "退出将断开与队友的连接，确定返回吗？" : "本次冒险进度将丢失，确定返回吗？",
            menu_);
    }
}
void BattleScene::OnRestart()
{
    CancelPotionTarget();
    if (link_) {
        ui_helper::ShowToast(this, "双人战斗请返回大厅重新建房");
        return;
    }
    if (hud_layer_ && hud_layer_->IsPileOpen()) return;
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

            unschedule("auto_finish_battle");
            victory_effect_played_ = false;
            result_shown_ = false;

            RefreshFromSnapshot();
        });
}

// 联机只显示房主已确认的快照。等待响应时锁住输入，避免重复扣费。
bool BattleScene::PumpOnline(float dt)
{
    link_->Tick();
    if (snapshot_.IsFinished()) return true;
    if (link_->Stage() == NetStage::Failed || (awaiting_ && (reply_time_ += dt) > 15.f)) {
        CancelDrag();
        unscheduleUpdate();
        if (auto* title = getChildByTag(61427)) title->removeFromParent();
        hud_layer_->SetAnimationBusy(true);
        hand_layer_->setVisible(false);
        auto* info = ui_helper::CreateLabel("连接中断，请重新进入大厅", 24, Color4B(255, 225, 160, 255));
        info->setPosition(Vec2(640, 390));
        addChild(info, 100);
        auto* quit = ui_helper::CreateButton("返回菜单", Size(190, 54), menu_);
        quit->setPosition(Vec2(640, 318));
        addChild(quit, 101);
        return false;
    }
    const bool changed = link_->Revision() != seen_revision_;
    const bool rejected = awaiting_ && !changed && !link_->Notice().empty();
    if (changed || rejected) {
        if (played_card_id_) hand_layer_->NotifyPlayResult(played_card_id_, changed);
        played_card_id_ = 0;
        awaiting_ = false;
        if (rejected) ui_helper::ShowToast(this, link_->Notice(), true);
        RefreshFromSnapshot();
    }
    if (awaiting_) hud_layer_->SetAnimationBusy(true);
    return !awaiting_;
}

void BattleScene::update(float dt)
{
    if (link_ && !PumpOnline(dt)) return;
    RefreshPotions();
    // =====================================
    // 1. 处理成功出牌
    // =====================================

    if (played_card_id_ != 0)
    {
        const auto id =
            std::exchange(
                played_card_id_,
                0);

        hand_layer_->NotifyPlayResult(
            id,
            true);

        RefreshFromSnapshot();
    }

    // =====================================
    // 2. 播放战斗事件
    // =====================================

    UpdateBattleEvents(dt);

    // =====================================
    // 3. 动画期间暂停其他操作
    // =====================================

    if (IsPlayingBattleEvents())
    {
        if (hud_layer_)
        {
            hud_layer_->SetAnimationBusy(true);
        }

        return;
    }

    // =====================================
    // 4. 动画完成，同步最终战斗快照
    // =====================================

    if (has_pending_snapshot_)
    {
        CommitPendingSnapshot();
    }

    // 提交快照后可能刚刚启动抽牌动画
    if (IsPlayingBattleEvents())
    {
        if (hud_layer_)
        {
            hud_layer_->SetAnimationBusy(true);
        }

        return;
    }

    if (hud_layer_)
    {
        hud_layer_->SetAnimationBusy(false);
    }

    // =====================================
    // 5. 战斗仍在继续
    // =====================================

    if (!snapshot_.IsFinished())
    {
        return;
    }

    // =====================================
    // 结算只弹出一次，避免逐帧重启动画。
    if (!result_shown_) {
        result_shown_ = true;
        ShowPhase(snapshot_.phase == BattlePhase::Victory ? "战斗胜利" : "战斗失败");
    }

    // =====================================
    // 6. 战斗胜利，自动进入结算
    // =====================================

    if (snapshot_.phase == BattlePhase::Victory)
    {
        continue_button_->setVisible(false);

        if (!victory_effect_played_)
        {
            victory_effect_played_ = true;

            hint_label_->setString("");

            // 播放胜利粒子特效
            ui_helper::SpawnVictoryParticles(
                this,
                Vec2(640, 390));

            // 等待胜利跳字结束，自动进入结算
            scheduleOnce(
                [this](float)
                {
                    if (finish_ &&
                        snapshot_.phase == BattlePhase::Victory &&
                        Director::getInstance()->getRunningScene() == this)
                    {
                        finish_(snapshot_);
                    }
                },
                1.5f,
                "auto_finish_battle");
        }
    }

    // =====================================
    // 7. 战斗失败
    // =====================================

    else if (snapshot_.phase == BattlePhase::Defeat)
    {
        hint_label_->setString("");

        if (finish_ && continue_button_)
        {
            continue_button_->setVisible(true);
        }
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
        convertToWorldSpace(Vec2(1185, 165)));
    // 设置抽牌堆动画起点
    hand_layer_->SetDrawAnimationLayout(
        convertToWorldSpace(Vec2(73, 66)));
}

bool BattleScene::BeginDrag(CardInstanceId id)
{
    if (pending_potion_.slot_index >= 0) return false;
    if (hud_layer_ && hud_layer_->IsPileOpen()) return false;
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
    RefreshPotions();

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

bool BattleScene::MoveDrag(
    CardInstanceId id,
    const Vec2& world)
{
    if (!dragging_ ||
        id != selected_card_id_ ||
        !IsMyTurn())
    {
        return false;
    }

    const Vec2 point =
        convertToNodeSpace(world);

    aim_->clear();

    drag_target_ = 0;

    // =====================================
    // 颜色配置
    // =====================================

    const Color4F gold(
        1.0f, 0.82f, 0.36f, 1.0f);

    const Color4F red(
        1.0f, 0.23f, 0.16f, 1.0f);

    const Color4F green(
        0.28f, 1.0f, 0.65f, 1.0f);

    // =====================================
    // 绘制四角锁定标记
    // =====================================

    auto drawCorners =
        [this](
            const Rect& box,
            const Color4F& color,
            float length)
        {
            const float left = box.getMinX();
            const float right = box.getMaxX();

            const float bottom = box.getMinY();
            const float top = box.getMaxY();

            auto line =
                [this, color](Vec2 a, Vec2 b)
                {
                    // 外层光晕
                    aim_->drawSegment(
                        a,
                        b,
                        4.0f,
                        Color4F(
                            color.r,
                            color.g,
                            color.b,
                            0.18f));

                    // 内层亮线
                    aim_->drawSegment(
                        a,
                        b,
                        1.6f,
                        color);
                };

            // 左上角
            line(
                Vec2(left, top),
                Vec2(left + length, top));

            line(
                Vec2(left, top),
                Vec2(left, top - length));

            // 右上角
            line(
                Vec2(right, top),
                Vec2(right - length, top));

            line(
                Vec2(right, top),
                Vec2(right, top - length));

            // 左下角
            line(
                Vec2(left, bottom),
                Vec2(left + length, bottom));

            line(
                Vec2(left, bottom),
                Vec2(left, bottom + length));

            // 右下角
            line(
                Vec2(right, bottom),
                Vec2(right - length, bottom));

            line(
                Vec2(right, bottom),
                Vec2(right, bottom + length));
        };

    // =====================================
    // 绘制角色脚底光圈
    // =====================================

    auto drawGroundRing =
        [this](
            const Rect& box,
            const Color4F& color)
        {
            const Vec2 center(
                box.getMidX(),
                box.getMinY() + 2.0f);

            const float radiusX =
                box.size.width * 0.43f;

            const float radiusY = 13.0f;

            constexpr int segments = 64;

            constexpr float pi = 3.14159265f;

            Vec2 last(
                center.x + radiusX,
                center.y);

            for (int i = 1; i <= segments; ++i)
            {
                const float angle =
                    2.0f * pi * i / segments;

                Vec2 next(
                    center.x +
                    radiusX * std::cos(angle),

                    center.y +
                    radiusY * std::sin(angle));

                // 柔和外圈
                aim_->drawSegment(
                    last,
                    next,
                    5.0f,
                    Color4F(
                        color.r,
                        color.g,
                        color.b,
                        0.10f));

                // 中间光圈
                aim_->drawSegment(
                    last,
                    next,
                    2.5f,
                    Color4F(
                        color.r,
                        color.g,
                        color.b,
                        0.35f));

                // 核心亮线
                aim_->drawSegment(
                    last,
                    next,
                    1.1f,
                    color);

                last = next;
            }
        };

    // =====================================
    // 获取敌人实际碰撞区域
    // =====================================

    auto enemyBox =
        [this](EnemyView* view)
        {
            const auto size =
                view->getContentSize();

            const Vec2 a =
                convertToNodeSpace(
                    view->convertToWorldSpace(
                        Vec2::ZERO));

            const Vec2 b =
                convertToNodeSpace(
                    view->convertToWorldSpace(
                        Vec2(size.width, size.height)));

            return Rect(
                a.x,
                a.y,
                b.x - a.x,
                b.y - a.y);
        };

    const bool enemyCard =
        drag_type_ == TargetType::SingleEnemy;

    const bool allyCard =
        drag_type_ == TargetType::AllyOrSelf;

    // =====================================
    // 非指定目标卡牌
    // 例如格挡、增益、群体攻击
    // =====================================

    if (!enemyCard && !allyCard)
    {
        // 保留原来的战场释放范围
        const Rect zone(
            310,
            275,
            650,
            295);

        const bool inside =
            zone.containsPoint(point);

        const Color4F zoneColor =
            inside ? green : gold;

        // 进入释放区域后增加淡色背景
        if (inside)
        {
            aim_->drawSolidRect(
                Vec2(
                    zone.getMinX(),
                    zone.getMinY()),

                Vec2(
                    zone.getMaxX(),
                    zone.getMaxY()),

                Color4F(
                    0.25f,
                    0.85f,
                    0.55f,
                    0.045f));
        }

        // 用四角代替完整矩形框
        drawCorners(
            zone,
            zoneColor,
            38.0f);

        // 自身增益
        if (drag_type_ == TargetType::Self)
        {
            drag_target_ = local_player_id_;

            if (inside)
            {
                for (std::size_t i = 0;
                    i < player_bounds_.size() &&
                    i < snapshot_.players.size();
                    ++i)
                {
                    if (snapshot_.players[i].id ==
                        local_player_id_)
                    {
                        drawGroundRing(
                            player_bounds_[i],
                            green);

                        break;
                    }
                }
            }
        }

        // 群体攻击
        if (inside &&
            drag_type_ == TargetType::AllEnemies)
        {
            for (std::size_t i = 0;
                i < enemy_views_.size() &&
                i < snapshot_.enemies.size();
                ++i)
            {
                if (snapshot_.enemies[i].hp <= 0)
                {
                    continue;
                }

                const auto box =
                    enemyBox(enemy_views_[i]);

                drawGroundRing(box, red);

                drawCorners(box, red, 20.0f);
            }
        }

        hint_label_->setString(
            inside
            ? "松开出牌"
            : "拖至战场中央");

        return inside;
    }

    // =====================================
    // 获取实际手牌位置作为箭头起点
    // =====================================

    if (!have_anchor_)
    {
        const std::string cardName =
            "hand." + std::to_string(id);

        auto* cardNode =
            hand_layer_->getChildByName(cardName);

        if (cardNode)
        {
            const auto size =
                cardNode->getContentSize();

            // 当前手牌悬停后会放大并向上移动
            const Vec2 cardTop =
                cardNode->convertToWorldSpace(
                    Vec2(
                        size.width * 0.5f,
                        size.height));

            arrow_start_ =
                convertToNodeSpace(cardTop);

            // 补偿悬停放大后的高度
            arrow_start_.y += 105.0f;
        }
        else
        {
            // 未找到手牌时保留降级方案
            arrow_start_ = Vec2(
                std::clamp(
                    point.x,
                    145.0f,
                    1065.0f),
                210.0f);
        }

        have_anchor_ = true;
    }

    // =====================================
    // 单体攻击：锁定敌人
    // =====================================

    Vec2 arrowEnd = point;

    if (enemyCard)
    {
        for (std::size_t i = 0;
            i < enemy_views_.size() &&
            i < snapshot_.enemies.size();
            ++i)
        {
            const auto& enemy =
                snapshot_.enemies[i];

            if (enemy.hp <= 0)
            {
                continue;
            }

            const Rect box =
                enemyBox(enemy_views_[i]);

            if (!box.containsPoint(point))
            {
                continue;
            }

            drag_target_ = enemy.id;

            // 脚底红色锁定光圈
            drawGroundRing(box, red);

            // 四角锁定提示
            drawCorners(box, red, 22.0f);

            // 箭头适当吸附到敌人身体中央
            const Vec2 center(
                box.getMidX(),
                box.getMidY());

            arrowEnd =
                point * 0.35f +
                center * 0.65f;

            break;
        }
    }

    // =====================================
    // 选择自己或队友
    // =====================================

    else
    {
        for (std::size_t i = 0;
            i < player_bounds_.size() &&
            i < snapshot_.players.size();
            ++i)
        {
            const auto& player =
                snapshot_.players[i];

            if (player.hp <= 0)
            {
                continue;
            }

            const Rect& box =
                player_bounds_[i];

            if (!box.containsPoint(point))
            {
                continue;
            }

            drag_target_ = player.id;

            drawGroundRing(box, green);

            drawCorners(box, green, 22.0f);

            const Vec2 center(
                box.getMidX(),
                box.getMidY());

            arrowEnd =
                point * 0.35f +
                center * 0.65f;

            break;
        }
    }

    // =====================================
    // 绘制瞄准箭头
    // =====================================

    const bool valid =
        drag_target_ != 0;

    const Color4F arrowColor =
        valid
        ? (enemyCard ? red : green)
        : gold;

    DrawArrow(
        arrowEnd,
        arrowColor);

    if (valid)
    {
        hint_label_->setString(
            enemyCard
            ? "松开攻击"
            : "松开使用");
    }
    else
    {
        hint_label_->setString(
            enemyCard
            ? "拖向敌人"
            : "拖向自己或队友");
    }

    return valid;
}

void BattleScene::DrawArrow(
    Vec2 end,
    const Color4F& color)
{
    const Vec2 start = arrow_start_;

    const Vec2 delta = end - start;

    const float length = delta.length();

    if (length < 18.0f)
    {
        return;
    }

    // =====================================
    // 1. 贝塞尔曲线控制点
    // =====================================

    Vec2 control =
        (start + end) * 0.5f;

    // 根据距离动态调整弯曲程度
    const float bend =
        std::min(
            145.0f,
            length * 0.32f);

    control.y += bend;

    // 接近垂直时增加横向弯曲
    if (std::abs(delta.x) < 100.0f)
    {
        const float factor =
            1.0f -
            std::abs(delta.x) / 100.0f;

        control.x +=
            std::min(
                65.0f,
                length * 0.25f) * factor;
    }

    // =====================================
    // 2. 箭头方向
    // =====================================

    Vec2 direction =
        end - control;

    if (direction.lengthSquared() < 0.001f)
    {
        direction = delta;
    }

    direction.normalize();

    const Vec2 normal(
        -direction.y,
        direction.x);

    const float headLength =
        std::min(
            27.0f,
            length * 0.25f);

    const float headWidth =
        headLength * 0.58f;

    const Vec2 base =
        end - direction * headLength;

    // =====================================
    // 3. 曲线颜色
    // =====================================

    const Color4F shadowColor(
        0.02f,
        0.01f,
        0.01f,
        0.60f);

    const Color4F glowColor(
        color.r,
        color.g,
        color.b,
        0.20f);

    const Color4F highlightColor(
        std::min(1.0f, color.r + 0.30f),
        std::min(1.0f, color.g + 0.30f),
        std::min(1.0f, color.b + 0.30f),
        0.88f);

    // =====================================
    // 4. 计算贝塞尔曲线
    // =====================================

    constexpr int segments = 40;

    Vec2 points[segments + 1];

    for (int i = 0; i <= segments; ++i)
    {
        const float t =
            static_cast<float>(i) / segments;

        const float u = 1.0f - t;

        points[i] =
            start * (u * u) +
            control * (2.0f * u * t) +
            base * (t * t);
    }

    // =====================================
    // 5. 外层阴影、光晕
    // =====================================

    for (int i = 1; i <= segments; ++i)
    {
        const float t =
            static_cast<float>(i) / segments;

        const float width =
            1.5f + t * 3.5f;

        aim_->drawSegment(
            points[i - 1] + Vec2(1, -2),
            points[i] + Vec2(1, -2),
            width + 1.8f,
            shadowColor);

        aim_->drawSegment(
            points[i - 1],
            points[i],
            width + 4.0f,
            glowColor);
    }

    // =====================================
    // 6. 箭身主体
    // =====================================

    for (int i = 1; i <= segments; ++i)
    {
        const float t =
            static_cast<float>(i) / segments;

        const float width =
            1.5f + t * 3.5f;

        aim_->drawSegment(
            points[i - 1],
            points[i],
            width,
            color);
    }

    // =====================================
    // 7. 箭身高光
    // =====================================

    for (int i = 1; i <= segments; ++i)
    {
        aim_->drawSegment(
            points[i - 1],
            points[i],
            0.85f,
            highlightColor);
    }

    // =====================================
    // 8. 沿曲线分布的引导光点
    // =====================================

    if (length > 120.0f)
    {
        for (int i = 6;
            i < segments - 3;
            i += 7)
        {
            const float t =
                static_cast<float>(i) / segments;

            const float radius =
                2.5f + t * 2.0f;

            aim_->drawSolidCircle(
                points[i],
                radius + 2.8f,
                0,
                16,
                glowColor);

            aim_->drawSolidCircle(
                points[i],
                radius,
                0,
                16,
                highlightColor);
        }
    }

    // =====================================
    // 9. 箭头外层阴影
    // =====================================

    const Vec2 wing =
        normal * headWidth;

    const Vec2 left = base + wing;
    const Vec2 right = base - wing;

    aim_->drawTriangle(
        end + Vec2(1, -2),
        left + Vec2(1, -2),
        right + Vec2(1, -2),
        shadowColor);

    // =====================================
    // 10. 箭头光晕
    // =====================================

    aim_->drawTriangle(
        end + direction * 3.0f,
        left + normal * 4.0f,
        right - normal * 4.0f,
        glowColor);

    // =====================================
    // 11. 箭头主体
    // =====================================

    aim_->drawTriangle(
        end,
        left,
        right,
        color);

    // 箭头内部高光
    aim_->drawTriangle(
        end - direction * 2.0f,
        base + normal * (headWidth * 0.45f),
        base - normal * (headWidth * 0.45f),
        highlightColor);

    // =====================================
    // 12. 箭头起点光点
    // =====================================

    aim_->drawSolidCircle(
        start,
        10.0f,
        0,
        24,
        glowColor);

    aim_->drawSolidCircle(
        start,
        5.0f,
        0,
        24,
        color);

    aim_->drawSolidCircle(
        start,
        2.5f,
        0,
        16,
        highlightColor);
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
            " ");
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
    CancelPotionTarget();
    if (hud_layer_) hud_layer_->ClosePile();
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
        snapshot_.phase == BattlePhase::Defeat &&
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
    // 清空尚未播放的事件
    event_queue_.clear();

    event_wait_time_ = 0.0f;

    // 清空待同步快照
    pending_snapshot_ = BattleSnapshot{};

    has_pending_snapshot_ = false;

    resolving_turn_ = false;

    display_initialized_ = false;

    // 取消尚未执行的命中回调
    stopAllActionsByTag(3102);

    // 清除飘字与特效
    ClearFloatingTexts();

    if (hud_layer_)
    {
        hud_layer_->SetAnimationBusy(false);
    }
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

            // 命中瞬间才更新生命值
            auto hit = Sequence::create(

                DelayTime::create(0.15f),

                CallFunc::create(
                    [this, event]()
                    {
                        // 同步伤害数值
                        ApplyVisualEvent(event);

                        // 攻击斩击
                        PlaySlashEffect(
                            event.target_id,
                            event.value >= 10);

                        // 受击震动
                        PlayHitAnimation(
                            event.target_id);

                        // 伤害飘字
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

            const bool hasDamage =
                !event_queue_.empty() &&
                event_queue_.front().type ==
                BattleEventType::Damage &&
                event_queue_.front().source_id == source &&
                event_queue_.front().target_id == target;

            // =====================================
            // 护盾被击穿
            // =====================================

            if (hasDamage)
            {
                // 将下一条生命伤害事件合并播放
                const BattleEvent damageEvent =
                    event_queue_.front();

                event_queue_.pop_front();

                if (source > 0 && source != target)
                {
                    PlayAttackAnimation(source);
                }

                auto hit = Sequence::create(

                    DelayTime::create(0.15f),

                    CallFunc::create(
                        [this, event, damageEvent]()
                        {
                            // 先扣护盾
                            ApplyVisualEvent(event);

                            // 再扣生命
                            ApplyVisualEvent(damageEvent);

                            // 护盾破碎
                            PlayShieldEffect(
                                event.target_id,
                                true);

                            // 攻击刀光
                            PlaySlashEffect(
                                damageEvent.target_id,
                                damageEvent.value >= 10);

                            // 受击震动
                            PlayHitAnimation(
                                damageEvent.target_id);

                            // 护盾及生命飘字
                            PlayFloatingEffect(event);

                            PlayFloatingEffect(
                                damageEvent);
                        }),

                    nullptr);

                hit->setTag(3102);

                runAction(hit);

                return 0.42f;
            }

            // =====================================
            // 完全格挡
            // =====================================

            if (source > 0 && source != target)
            {
                PlayAttackAnimation(source);
            }

            auto block = Sequence::create(

                DelayTime::create(0.15f),

                CallFunc::create(
                    [this, event]()
                    {
                        ApplyVisualEvent(event);

                        // 检查护盾是否恰好用完
                        bool broken = false;

                        for (const auto& player :
                            snapshot_.players)
                        {
                            if (player.id ==
                                event.target_id)
                            {
                                broken =
                                    player.block == 0;

                                break;
                            }
                        }

                        for (const auto& enemy :
                            snapshot_.enemies)
                        {
                            if (enemy.id ==
                                event.target_id)
                            {
                                broken =
                                    enemy.block == 0;

                                break;
                            }
                        }

                        PlayShieldEffect(
                            event.target_id,
                            broken);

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
            if (event.value > 0)
            {
                ApplyVisualEvent(event);

                PlayShieldEffect(
                    target,
                    false);

                PlayFloatingEffect(event);
            }

            return 0.15f;
        }

        // =====================================
        // 施加中毒
        // =====================================

        case BattleEventType::ApplyPoison:
        {
            if (event.value > 0)
            {
                ApplyVisualEvent(event);

                PlayPoisonEffect(
                    target,
                    false);

                PlayFloatingEffect(event);
            }

            return 0.15f;
        }

        // =====================================
        // 中毒扣血
        // =====================================

        case BattleEventType::PoisonDamage:
        {
            if (event.value > 0)
            {
                ApplyVisualEvent(event);

                PlayHitAnimation(target);

                PlayPoisonEffect(
                    target,
                    false);

                Vec2 position;

                if (GetEntityPosition(
                    target,
                    position))
                {
                    PlayShockwaveEffect(
                        position,
                        Color4F(
                            0.40f,
                            0.95f,
                            0.10f,
                            0.75f),
                        75.0f,
                        0.25f);
                }

                PlayFloatingEffect(event);
            }

            return 0.30f;
        }

        // =====================================
        // 消耗中毒
        // =====================================

        case BattleEventType::ConsumePoison:
        {
            if (event.value > 0)
            {
                ApplyVisualEvent(event);

                PlayPoisonEffect(
                    target,
                    true);

                PlayFloatingEffect(event);
            }

            return 0.18f;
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
            ApplyVisualEvent(event);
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
            ApplyVisualEvent(event);

            PlayEnrageEffect(target);

            ShowFloatingText(
                target,
                "狂暴！",
                Color4B(255, 65, 35, 255),
                42.0f);

            PlayHitAnimation(target);

            return 0.55f;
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

        // =====================================
// 玩家回合结束
// =====================================

        case BattleEventType::PlayerTurnEnd:
        {
            // 获取回合结束前的玩家手牌
            const auto* player = GetLocalPlayer();

            if (!player ||
                player->id != event.source_id)
            {
                return 0.0f;
            }

            // 播放剩余手牌弃置动画
            const float duration =
                PlayEndTurnDiscardAnimation(
                    this,
                    hand_layer_,
                    *player);

            // 等待所有手牌进入弃牌堆
            // 随后再播放敌人的行动
            return duration;
        }

        // =====================================
        // 敌人回合开始
        // =====================================

        case BattleEventType::EnemyTurnStart:
        {
            ShowPhase("敌方回合");
            ApplyVisualEvent(event);

            return 0.35f;
        }

        // =====================================
        // 敌人准备行动
        // =====================================

        case BattleEventType::EnemyAction:
        {
            return 0.12f;
        }

        // =====================================
        // 玩家新回合开始
        // =====================================

        case BattleEventType::PlayerTurnStart:
        {
            if (!has_pending_snapshot_ || !pending_snapshot_.IsFinished())
                ShowPhase(event.source_id == local_player_id_ ? "我方回合" : "队友回合");
            // 新回合手牌和意图在最终快照提交时更新
            return 0.12f;
        }

        // =====================================
        // 无需额外等待的事件
        // =====================================

        case BattleEventType::CardPlayed:
        case BattleEventType::DrawCard:
        case BattleEventType::DiscardCard:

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
// =========================================
// 通用爆裂粒子特效
// =========================================

void BattleScene::PlayBurstEffect(
    const Vec2& position,
    const Color4F& color,
    int count,
    float distance)
{
    if (!floating_layer_ || count <= 0)
    {
        return;
    }

    constexpr float pi = 3.14159265f;

    for (int i = 0; i < count; ++i)
    {
        auto particle = DrawNode::create();

        const float angle =
            2.0f * pi * i / count +
            RandomHelper::random_real(
                -0.20f,
                0.20f);

        const float speed =
            RandomHelper::random_real(
                distance * 0.45f,
                distance);

        const float duration =
            RandomHelper::random_real(
                0.20f,
                0.42f);

        const float length =
            RandomHelper::random_real(
                5.0f,
                15.0f);

        const Vec2 direction(
            std::cos(angle),
            std::sin(angle));

        // 外层光晕
        particle->drawSegment(
            Vec2::ZERO,
            direction * length,
            2.8f,
            Color4F(
                color.r,
                color.g,
                color.b,
                0.28f));

        // 明亮粒子主体
        particle->drawSegment(
            Vec2::ZERO,
            direction * length,
            1.2f,
            color);

        particle->setPosition(position);

        floating_layer_->addChild(
            particle,
            -1);

        // 向外扩散并逐渐消失
        auto move = EaseSineOut::create(
            MoveBy::create(
                duration,
                direction * speed));

        auto fade = FadeOut::create(duration);

        auto shrink = ScaleTo::create(
            duration,
            0.25f);

        particle->runAction(
            Sequence::create(

                Spawn::create(
                    move,
                    fade,
                    shrink,
                    nullptr),

                RemoveSelf::create(),

                nullptr));
    }
}
// =========================================
// 圆形冲击波
// =========================================

void BattleScene::PlayShockwaveEffect(
    const Vec2& position,
    const Color4F& color,
    float radius,
    float duration)
{
    if (!floating_layer_)
    {
        return;
    }

    auto wave = DrawNode::create();

    constexpr int segments = 56;

    constexpr float pi = 3.14159265f;

    Vec2 previous(radius, 0);

    for (int i = 1; i <= segments; ++i)
    {
        const float angle =
            2.0f * pi * i / segments;

        const Vec2 next(
            std::cos(angle) * radius,
            std::sin(angle) * radius);

        // 外层柔光
        wave->drawSegment(
            previous,
            next,
            5.0f,
            Color4F(
                color.r,
                color.g,
                color.b,
                0.12f));

        // 主体亮线
        wave->drawSegment(
            previous,
            next,
            1.8f,
            color);

        previous = next;
    }

    wave->setPosition(position);

    wave->setScale(0.15f);

    floating_layer_->addChild(wave, -2);

    auto expand = EaseSineOut::create(
        ScaleTo::create(
            duration,
            1.0f));

    auto fade = FadeOut::create(duration);

    wave->runAction(
        Sequence::create(

            Spawn::create(
                expand,
                fade,
                nullptr),

            RemoveSelf::create(),

            nullptr));
}
// =========================================
// 斩击特效
// =========================================

void BattleScene::PlaySlashEffect(
    EntityId target,
    bool heavy)
{
    if (!floating_layer_)
    {
        return;
    }

    Vec2 position;

    if (!GetEntityPosition(target, position))
    {
        return;
    }

    // 普通攻击与重击使用不同颜色
    const Color4F mainColor =
        heavy
        ? Color4F(1.0f, 0.45f, 0.12f, 1.0f)
        : Color4F(1.0f, 0.88f, 0.55f, 1.0f);

    const Color4F coreColor(
        1.0f,
        1.0f,
        0.95f,
        1.0f);

    // =====================================
    // 绘制一道刀光
    // =====================================

    auto createSlash =
        [this, position, mainColor, coreColor](
            bool reverse,
            float scale)
        {
            auto slash = DrawNode::create();

            const float direction =
                reverse ? -1.0f : 1.0f;

            const Vec2 start(
                -82.0f * direction * scale,
                -72.0f * scale);

            const Vec2 end(
                82.0f * direction * scale,
                72.0f * scale);

            const Vec2 middle =
                (start + end) * 0.5f;

            const Vec2 delta =
                (end - start).getNormalized();

            const Vec2 normal(
                -delta.y,
                delta.x);

            // 外层发光刀痕
            Vec2 outer[] =
            {
                start,
                middle + normal * (13.0f * scale),
                end,
                middle - normal * (13.0f * scale)
            };

            slash->drawSolidPoly(
                outer,
                4,
                Color4F(
                    mainColor.r,
                    mainColor.g,
                    mainColor.b,
                    0.25f));

            // 中间刀光
            Vec2 inner[] =
            {
                start,
                middle + normal * (6.0f * scale),
                end,
                middle - normal * (6.0f * scale)
            };

            slash->drawSolidPoly(
                inner,
                4,
                mainColor);

            // 白色高光
            slash->drawSegment(
                start * 0.83f,
                end * 0.83f,
                1.8f,
                coreColor);

            slash->setPosition(position);

            slash->setScale(0.45f);

            floating_layer_->addChild(
                slash,
                -1);

            // 刀光瞬间展开并消失
            slash->runAction(
                Sequence::create(

                    EaseExponentialOut::create(
                        ScaleTo::create(
                            0.07f,
                            1.0f)),

                    Spawn::create(

                        FadeOut::create(0.16f),

                        ScaleTo::create(
                            0.16f,
                            1.15f),

                        nullptr),

                    RemoveSelf::create(),

                    nullptr));
        };

    // 普通攻击单道斩击
    createSlash(
        false,
        heavy ? 1.15f : 0.92f);

    // 重击额外交叉斩击
    if (heavy)
    {
        createSlash(true, 1.05f);

        PlayShockwaveEffect(
            position,
            Color4F(
                1.0f,
                0.45f,
                0.10f,
                0.85f),
            125.0f,
            0.32f);
    }

    // 命中火花
    PlayBurstEffect(
        position,
        mainColor,
        heavy ? 22 : 12,
        heavy ? 115.0f : 75.0f);
}
// =========================================
// 护盾生成、格挡、破碎特效
// =========================================

void BattleScene::PlayShieldEffect(
    EntityId target,
    bool broken)
{
    if (!floating_layer_)
    {
        return;
    }

    Vec2 position;

    if (!GetEntityPosition(target, position))
    {
        return;
    }

    const Color4F blue(
        0.30f,
        0.75f,
        1.0f,
        1.0f);

    // =====================================
    // 护盾破碎
    // =====================================

    if (broken)
    {
        PlayBurstEffect(
            position,
            blue,
            20,
            110.0f);

        PlayShockwaveEffect(
            position,
            Color4F(
                0.40f,
                0.85f,
                1.0f,
                0.80f),
            95.0f,
            0.30f);

        return;
    }

    // =====================================
    // 六边形护盾
    // =====================================

    auto shield = DrawNode::create();

    constexpr float pi = 3.14159265f;

    Vec2 points[6];

    for (int i = 0; i < 6; ++i)
    {
        const float angle =
            pi / 6.0f +
            i * pi / 3.0f;

        points[i] = Vec2(
            std::cos(angle) * 78.0f,
            std::sin(angle) * 98.0f);
    }

    // 半透明内部
    shield->drawSolidPoly(
        points,
        6,
        Color4F(
            0.12f,
            0.55f,
            1.0f,
            0.18f));

    for (int i = 0; i < 6; ++i)
    {
        const Vec2 a = points[i];

        const Vec2 b =
            points[(i + 1) % 6];

        // 外层光晕
        shield->drawSegment(
            a,
            b,
            5.0f,
            Color4F(
                0.15f,
                0.65f,
                1.0f,
                0.20f));

        // 主体蓝色边框
        shield->drawSegment(
            a,
            b,
            1.8f,
            blue);

        // 内层细线
        shield->drawSegment(
            a * 0.90f,
            b * 0.90f,
            0.8f,
            Color4F(
                0.60f,
                0.90f,
                1.0f,
                0.75f));
    }

    // =====================================
    // 中央盾牌纹样
    // =====================================

    Vec2 emblem[] =
    {
        Vec2(-18, 15),
        Vec2(0, 22),
        Vec2(18, 15),
        Vec2(16, -5),
        Vec2(0, -23),
        Vec2(-16, -5)
    };

    shield->drawSolidPoly(
        emblem,
        6,
        Color4F(
            0.15f,
            0.55f,
            0.95f,
            0.55f));

    shield->drawPoly(
        emblem,
        6,
        true,
        Color4F(
            0.75f,
            0.95f,
            1.0f,
            1.0f));

    shield->drawSegment(
        Vec2(0, 14),
        Vec2(0, -12),
        1.8f,
        Color4F::WHITE);

    shield->drawSegment(
        Vec2(-10, 5),
        Vec2(10, 5),
        1.8f,
        Color4F::WHITE);

    shield->setPosition(position);

    shield->setScale(0.55f);

    floating_layer_->addChild(
        shield,
        -1);

    shield->runAction(
        Sequence::create(

            EaseBackOut::create(
                ScaleTo::create(
                    0.16f,
                    1.0f)),

            DelayTime::create(0.08f),

            Spawn::create(

                FadeOut::create(0.24f),

                ScaleTo::create(
                    0.24f,
                    1.12f),

                nullptr),

            RemoveSelf::create(),

            nullptr));
}
// =========================================
// 中毒与引爆特效
// =========================================

void BattleScene::PlayPoisonEffect(
    EntityId target,
    bool explode)
{
    if (!floating_layer_)
    {
        return;
    }

    Vec2 position;

    if (!GetEntityPosition(target, position))
    {
        return;
    }

    const Color4F green(
        0.45f,
        1.0f,
        0.20f,
        1.0f);

    // =====================================
    // 中毒引爆
    // =====================================

    if (explode)
    {
        PlayBurstEffect(
            position,
            green,
            26,
            120.0f);

        PlayShockwaveEffect(
            position,
            Color4F(
                0.40f,
                1.0f,
                0.12f,
                0.85f),
            115.0f,
            0.38f);
    }

    // =====================================
    // 绿色毒液气泡
    // =====================================

    const int count =
        explode ? 18 : 10;

    for (int i = 0; i < count; ++i)
    {
        auto bubble = DrawNode::create();

        const float radius =
            RandomHelper::random_real(
                3.0f,
                8.0f);

        const float offsetX =
            RandomHelper::random_real(
                -58.0f,
                58.0f);

        const float offsetY =
            RandomHelper::random_real(
                -65.0f,
                20.0f);

        const float duration =
            RandomHelper::random_real(
                0.40f,
                0.75f);

        const float rise =
            RandomHelper::random_real(
                55.0f,
                120.0f);

        // 外层毒雾
        bubble->drawSolidCircle(
            Vec2::ZERO,
            radius * 1.7f,
            0,
            24,
            Color4F(
                0.22f,
                0.85f,
                0.08f,
                0.16f));

        // 气泡主体
        bubble->drawSolidCircle(
            Vec2::ZERO,
            radius,
            0,
            24,
            Color4F(
                0.30f,
                0.90f,
                0.12f,
                0.70f));

        // 气泡外框
        bubble->drawCircle(
            Vec2::ZERO,
            radius,
            0,
            24,
            false,
            green);

        // 气泡高光
        bubble->drawSolidCircle(
            Vec2(
                -radius * 0.30f,
                radius * 0.30f),
            radius * 0.30f,
            0,
            12,
            Color4F(
                0.80f,
                1.0f,
                0.60f,
                0.90f));

        bubble->setPosition(
            position +
            Vec2(offsetX, offsetY));

        bubble->setScale(0.20f);

        floating_layer_->addChild(
            bubble,
            -1);

        const float drift =
            RandomHelper::random_real(
                -24.0f,
                24.0f);

        bubble->runAction(
            Sequence::create(

                DelayTime::create(
                    RandomHelper::random_real(
                        0.0f,
                        0.12f)),

                Spawn::create(

                    EaseSineOut::create(
                        MoveBy::create(
                            duration,
                            Vec2(drift, rise))),

                    ScaleTo::create(
                        duration,
                        1.25f),

                    FadeOut::create(duration),

                    nullptr),

                RemoveSelf::create(),

                nullptr));
    }
}
// =========================================
// Boss 狂暴特效
// =========================================

void BattleScene::PlayEnrageEffect(
    EntityId target)
{
    if (!floating_layer_)
    {
        return;
    }

    Vec2 position;

    if (!GetEntityPosition(target, position))
    {
        return;
    }

    // 第一层红色冲击波
    PlayShockwaveEffect(
        position,
        Color4F(
            1.0f,
            0.10f,
            0.06f,
            0.90f),
        165.0f,
        0.45f);

    // 第二层橙色冲击波
    PlayShockwaveEffect(
        position,
        Color4F(
            1.0f,
            0.55f,
            0.08f,
            0.85f),
        115.0f,
        0.30f);

    // 爆裂火花
    PlayBurstEffect(
        position,
        Color4F(
            1.0f,
            0.32f,
            0.08f,
            1.0f),
        32,
        155.0f);

    // Boss 脚下红色能量光环
    auto aura = DrawNode::create();

    aura->drawSolidCircle(
        Vec2::ZERO,
        115,
        0,
        64,
        Color4F(
            1.0f,
            0.08f,
            0.03f,
            0.20f));

    aura->drawCircle(
        Vec2::ZERO,
        115,
        0,
        64,
        false,
        Color4F(
            1.0f,
            0.35f,
            0.08f,
            0.95f));

    Vec2 ground = position;

    if (auto* enemy = FindEnemyView(target))
    {
        const auto size =
            enemy->getContentSize();

        ground = convertToNodeSpace(
            enemy->convertToWorldSpace(
                Vec2(
                    size.width * 0.5f,
                    0)));
    }

    aura->setPosition(ground);

    aura->setScaleX(0.40f);
    aura->setScaleY(0.08f);

    floating_layer_->addChild(
        aura,
        -2);

    aura->runAction(
        Sequence::create(

            EaseSineOut::create(
                ScaleTo::create(
                    0.25f,
                    1.25f,
                    0.24f)),

            FadeOut::create(0.40f),

            RemoveSelf::create(),

            nullptr));
}
