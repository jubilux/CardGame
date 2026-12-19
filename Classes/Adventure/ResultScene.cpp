#include "Adventure/ResultScene.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>
#include <stdexcept>

#include "Adventure/AdventureManager.h"
#include "Cards/Character.h"
#include "UI/UIHelper.h"

USING_NS_CC;

namespace
{
    constexpr const char* kVictorySfxPath =
        "ui/confirm/accept.ogg";

    // =====================================
    // 获取地图中文名称
    // =====================================

    const char* GetResultNodeName(NodeId id)
    {
        switch (id)
        {
            case 0:
                return "雾港码头";

            case 1:
                return "盐雾矿坑";

            case 2:
                return "古旧钟楼";

            case 3:
                return "潮汐港湾";

            case 4:
                return "灯塔营地";

            case 5:
                return "废弃仓库";

            case 6:
                return "守望哨站";

            case 7:
                return "断钟尖塔";

            default:
                return "未知区域";
        }
    }

    // =====================================
    // 获取角色立绘路径
    // =====================================

    std::string GetPortraitPath(int characterId)
    {
        switch (characterId)
        {
            case 1:
                return "ui/menu/warrior.png";

            case 2:
                return "ui/menu/alchemist.png";

            default:
                return "";
        }
    }

    // =====================================
    // 创建结算背景
    // =====================================

    void CreateResultBackground(
        Scene* scene,
        bool victory,
        const Size& visibleSize,
        const Vec2& origin)
    {
        // 默认底色
        auto fallback = LayerColor::create(
            Color4B(8, 15, 26, 255),
            visibleSize.width,
            visibleSize.height);

        fallback->setPosition(origin);

        scene->addChild(fallback, -20);

        const std::string path =
            victory
            ? "res/backgrounds/map_harbor.png"
            : "res/backgrounds/harbor.png";

        if (FileUtils::getInstance()->isFileExist(path))
        {
            auto background = Sprite::create(path);

            if (background)
            {
                const auto size =
                    background->getContentSize();

                if (size.width > 0 &&
                    size.height > 0)
                {
                    const float scale =
                        std::max(
                            visibleSize.width / size.width,
                            visibleSize.height / size.height);

                    background->setScale(scale);

                    background->setPosition(
                        origin + Vec2(
                            visibleSize.width * 0.5f,
                            visibleSize.height * 0.5f));

                    // 失败时背景降低亮度
                    if (!victory)
                    {
                        background->setColor(
                            Color3B(160, 155, 170));
                    }

                    scene->addChild(background, -15);
                }
            }
        }

        // 胜利与失败使用不同颜色的遮罩
        auto mask = LayerColor::create(
            victory
            ? Color4B(5, 12, 24, 100)
            : Color4B(24, 5, 12, 155),
            visibleSize.width,
            visibleSize.height);

        mask->setPosition(origin);

        scene->addChild(mask, -10);

        // 底部渐变
        auto gradient = LayerGradient::create(
            Color4B(0, 0, 0, 0),
            Color4B(3, 7, 16, 230),
            Vec2(0, -1));

        gradient->setContentSize(
            Size(visibleSize.width, 260));

        gradient->setPosition(origin);

        scene->addChild(gradient, -5);
    }
}


// =========================================
// 保留原有 GameSession 接口
// =========================================

ResultScene* ResultScene::CreateScene(
    GameSession* /*session*/)
{
    return nullptr;
}


// =========================================
// 构建单人冒险结算数据
// =========================================

ResultSceneData ResultScene::BuildDataFromAdventure(
    const AdventureManager& adventure)
{
    ResultSceneData data;

    data.victory =
        adventure.Step() == AdventureStep::Won;

    data.is_coop = false;

    const auto& hero = adventure.Hero();

    data.remaining_hp = hero.hp;

    data.max_hp = adventure.MaxHp();

    data.final_deck_size = hero.deck.size();

    data.relic_count = hero.relics.size();

    data.character_id = hero.character_id;

    data.seed = adventure.Seed();

    data.final_node_title =
        GetResultNodeName(
            adventure.Route().CurrentNode().id);

    data.character_name = "冒险者";

    // 从现有角色工厂读取名称
    try
    {
        const auto role =
            Character::Create(hero.character_id);

        if (role && role->Name())
        {
            data.character_name = role->Name();
        }
    }
    catch (const std::invalid_argument&)
    {
        data.character_name = "冒险者";
    }

    return data;
}


// =========================================
// 构建双人战斗结算数据
// =========================================

ResultSceneData ResultScene::BuildDataFromCoopSnapshot(
    const BattleSnapshot& snapshot)
{
    ResultSceneData data;

    data.victory =
        snapshot.phase == BattlePhase::Victory;

    data.is_coop = true;

    data.final_round = snapshot.round;

    data.seed = snapshot.seed;

    data.character_name = "合作小队";

    for (const auto& player : snapshot.players)
    {
        data.remaining_hp += player.hp;

        data.max_hp += player.max_hp;

        data.relic_count += player.relics.size();
    }

    return data;
}


// =========================================
// 创建结算场景
// =========================================

ResultScene* ResultScene::CreateWithData(
    const ResultSceneData& data,
    ResultSceneCallbacks callbacks)
{
    auto* scene =
        new (std::nothrow) ResultScene();

    if (scene &&
        scene->InitWithData(
            data,
            std::move(callbacks)))
    {
        scene->autorelease();

        return scene;
    }

    delete scene;

    return nullptr;
}
// =========================================
// 初始化结算界面
// =========================================

bool ResultScene::InitWithData(
    const ResultSceneData& data,
    ResultSceneCallbacks callbacks)
{
    if (!Scene::init())
    {
        return false;
    }

    data_ = data;

    callbacks_ = std::move(callbacks);

    const auto visibleSize =
        Director::getInstance()->getVisibleSize();

    const auto origin =
        Director::getInstance()->getVisibleOrigin();

    const float w = visibleSize.width;
    const float h = visibleSize.height;

    const bool victory = data_.victory;

    // =====================================
    // 1. 结算背景
    // =====================================

    CreateResultBackground(
        this,
        victory,
        visibleSize,
        origin);

    // =====================================
    // 2. 颜色配置
    // =====================================

    const Color4B titleColor =
        victory
        ? Color4B(255, 221, 135, 255)
        : Color4B(255, 110, 95, 255);

    const Color4F accent =
        victory
        ? Color4F(0.87f, 0.70f, 0.35f, 1.0f)
        : Color4F(0.78f, 0.24f, 0.20f, 1.0f);

    const Color4B textColor(
        220, 228, 240, 255);

    // =====================================
    // 3. 左侧角色展示
    // =====================================

    const float portraitX =
        origin.x + w * 0.245f;

    const float portraitY =
        origin.y + h * 0.51f;

    const std::string portraitPath =
        GetPortraitPath(
            data_.character_id);

    const bool hasPortrait =
        !data_.is_coop &&
        !portraitPath.empty() &&
        FileUtils::getInstance()
        ->isFileExist(portraitPath);

    Sprite* portrait = nullptr;

    if (hasPortrait)
    {
        portrait = Sprite::create(portraitPath);
    }

    if (portrait)
    {
        const auto size =
            portrait->getContentSize();

        if (size.width > 0 &&
            size.height > 0)
        {
            const float scale =
                std::min(
                    460.0f / size.width,
                    540.0f / size.height);

            portrait->setScale(scale);

            portrait->setAnchorPoint(
                Vec2(0.5f, 0.5f));

            portrait->setPosition(
                Vec2(
                    portraitX - 85,
                    portraitY));

            portrait->setOpacity(0);

            if (!victory)
            {
                // 失败时角色变暗
                portrait->setColor(
                    Color3B(150, 145, 155));
            }

            addChild(portrait, 2);

            // 角色滑入
            auto enter = Spawn::create(

                FadeTo::create(
                    0.65f,
                    victory ? 255 : 205),

                EaseSineOut::create(
                    MoveTo::create(
                        0.65f,
                        Vec2(
                            portraitX,
                            portraitY))),

                nullptr);

            portrait->runAction(enter);

            // 胜利状态下轻微呼吸
            if (victory)
            {
                auto breathe =
                    RepeatForever::create(
                        Sequence::create(

                            EaseSineInOut::create(
                                ScaleTo::create(
                                    1.8f,
                                    scale * 1.018f)),

                            EaseSineInOut::create(
                                ScaleTo::create(
                                    1.8f,
                                    scale)),

                            nullptr));

                portrait->runAction(breathe);
            }
        }

        // 角色名称
        auto roleName =
            ui_helper::CreateLabel(
                data_.character_name,
                27,
                titleColor);

        roleName->setPosition(
            Vec2(
                portraitX,
                origin.y + 65));

        roleName->enableShadow(
            Color4B(0, 0, 0, 255),
            Size(2, -2),
            2);

        addChild(roleName, 3);
    }

    // =====================================
    // 4. 结算信息面板
    // =====================================

    const float panelX =
        origin.x + w *
        (portrait ? 0.708f : 0.5f);

    const float panelY =
        origin.y + h * 0.5f;

    const float panelWidth = 590.0f;
    const float panelHeight = 580.0f;

    const float halfW =
        panelWidth * 0.5f;

    const float halfH =
        panelHeight * 0.5f;

    auto panel = Node::create();

    panel->setPosition(
        Vec2(panelX + 65, panelY));

    addChild(panel, 4);

    // 面板从右侧滑入
    panel->runAction(
        EaseSineOut::create(
            MoveTo::create(
                0.45f,
                Vec2(panelX, panelY))));

    auto frame = DrawNode::create();

    // =====================================
    // 5. 金属切角边框
    // =====================================

    Vec2 points[] =
    {
        Vec2(-halfW + 20, halfH),
        Vec2(halfW - 20, halfH),
        Vec2(halfW, halfH - 20),
        Vec2(halfW, -halfH + 20),
        Vec2(halfW - 20, -halfH),
        Vec2(-halfW + 20, -halfH),
        Vec2(-halfW, -halfH + 20),
        Vec2(-halfW, halfH - 20)
    };

    frame->drawSolidPoly(
        points,
        8,
        Color4F(
            0.025f,
            0.045f,
            0.075f,
            0.91f));

    frame->drawPoly(
        points,
        8,
        true,
        accent);

    // 内层装饰边框
    Vec2 innerPoints[] =
    {
        Vec2(-halfW + 24, halfH - 6),
        Vec2(halfW - 24, halfH - 6),
        Vec2(halfW - 6, halfH - 24),
        Vec2(halfW - 6, -halfH + 24),
        Vec2(halfW - 24, -halfH + 6),
        Vec2(-halfW + 24, -halfH + 6),
        Vec2(-halfW + 6, -halfH + 24),
        Vec2(-halfW + 6, halfH - 24)
    };

    frame->drawPoly(
        innerPoints,
        8,
        true,
        Color4F(
            accent.r,
            accent.g,
            accent.b,
            0.35f));

    // 标题分隔线
    frame->drawSegment(
        Vec2(-245, 165),
        Vec2(245, 165),
        1.0f,
        accent);

    // 按钮分隔线
    frame->drawSegment(
        Vec2(-245, -165),
        Vec2(245, -165),
        0.8f,
        accent);

    panel->addChild(frame, 0);

    // =====================================
    // 6. 菱形装饰
    // =====================================

    auto drawDiamond =
        [frame, accent](float x, float y)
        {
            Vec2 diamond[] =
            {
                Vec2(x, y + 6),
                Vec2(x + 5, y),
                Vec2(x, y - 6),
                Vec2(x - 5, y)
            };

            frame->drawSolidPoly(
                diamond,
                4,
                accent);
        };

    drawDiamond(-245, 165);
    drawDiamond(245, 165);

    drawDiamond(-245, -165);
    drawDiamond(245, -165);

    // =====================================
    // 7. 胜负标题
    // =====================================

    auto title = ui_helper::CreateLabel(
        victory ? "冒险胜利" : "冒险失败",
        43,
        titleColor);

    title->setPosition(
        Vec2(0, 238));

    title->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(3, -3),
        3);

    title->setScale(0.75f);

    panel->addChild(title, 3);

    title->runAction(
        EaseBackOut::create(
            ScaleTo::create(
                0.50f,
                1.0f)));

    // =====================================
    // 8. 结算副标题
    // =====================================

    std::string subtitle;

    if (data_.is_coop)
    {
        subtitle =
            victory
            ? "你们并肩赢得了这场战斗"
            : "小队未能抵挡敌人的进攻";
    }
    else
    {
        subtitle =
            victory
            ? "断钟守卫已被击败，雾港重归平静"
            : "迷雾仍未散去，冒险就此终止";
    }

    auto subtitleLabel =
        ui_helper::CreateLabel(
            subtitle,
            17,
            textColor);

    subtitleLabel->setPosition(
        Vec2(0, 192));

    panel->addChild(subtitleLabel, 2);
    // =====================================
// 9. 创建结算数据行
// =====================================

    auto createRow =
        [panel](
            const std::string& name,
            const std::string& value,
            float y,
            const Color4B& valueColor)
        {
            auto nameLabel =
                ui_helper::CreateLabel(
                    name,
                    18,
                    Color4B(165, 190, 215, 255));

            nameLabel->setAnchorPoint(
                Vec2(0.0f, 0.5f));

            nameLabel->setPosition(
                Vec2(-220, y));

            panel->addChild(nameLabel, 2);

            auto valueLabel =
                ui_helper::CreateLabel(
                    value,
                    20,
                    valueColor);

            valueLabel->setAnchorPoint(
                Vec2(1.0f, 0.5f));

            valueLabel->setPosition(
                Vec2(220, y));

            valueLabel->enableShadow(
                Color4B(0, 0, 0, 220),
                Size(1, -1),
                1);

            panel->addChild(valueLabel, 2);
        };

    // =====================================
    // 10. 游戏模式
    // =====================================

    createRow(
        "游戏模式",
        data_.is_coop
        ? "双人合作"
        : "单人冒险",
        130,
        Color4B(220, 235, 250, 255));

    // =====================================
    // 11. 使用角色
    // =====================================

    createRow(
        data_.is_coop ? "队伍" : "冒险角色",
        data_.character_name.empty()
        ? "冒险者"
        : data_.character_name,
        88,
        titleColor);

    // =====================================
    // 12. 最终地点或回合数
    // =====================================

    if (data_.is_coop)
    {
        createRow(
            "战斗回合",
            "第 " +
            std::to_string(data_.final_round) +
            " 回合",
            46,
            textColor);
    }
    else
    {
        createRow(
            "最终抵达",
            data_.final_node_title.empty()
            ? "雾港码头"
            : data_.final_node_title,
            46,
            textColor);
    }

    // =====================================
    // 13. 最终牌组
    // =====================================

    if (!data_.is_coop)
    {
        createRow(
            "最终牌组",
            std::to_string(
                data_.final_deck_size) + " 张",
            4,
            Color4B(155, 210, 255, 255));
    }

    // =====================================
    // 14. 遗物数量
    // =====================================

    createRow(
        "持有遗物",
        std::to_string(
            data_.relic_count) + " 件",
        -38,
        Color4B(255, 215, 135, 255));

    // =====================================
    // 15. 剩余生命值
    // =====================================

    auto hpTitle =
        ui_helper::CreateLabel(
            "剩余生命",
            18,
            Color4B(165, 190, 215, 255));

    hpTitle->setAnchorPoint(
        Vec2(0.0f, 0.5f));

    hpTitle->setPosition(
        Vec2(-220, -80));

    panel->addChild(hpTitle, 2);

    const float hpRatio =
        data_.max_hp > 0
        ? std::clamp(
            static_cast<float>(
                data_.remaining_hp) /
            static_cast<float>(
                data_.max_hp),
            0.0f,
            1.0f)
        : 0.0f;

    const float barLeft = -70.0f;
    const float barRight = 220.0f;

    auto hpBackground =
        DrawNode::create();

    hpBackground->drawSolidRect(
        Vec2(barLeft, -92),
        Vec2(barRight, -68),
        Color4F(
            0.12f,
            0.065f,
            0.08f,
            1.0f));

    hpBackground->drawRect(
        Vec2(barLeft, -92),
        Vec2(barRight, -68),
        accent);

    panel->addChild(hpBackground, 1);

    // 生命条填充动画
    if (hpRatio > 0.0f)
    {
        auto hpFill = DrawNode::create();

        const float fillWidth =
            (barRight - barLeft - 6.0f) *
            hpRatio;

        hpFill->drawSolidRect(
            Vec2(0, -9),
            Vec2(fillWidth, 9),
            victory
            ? Color4F(
                0.16f,
                0.72f,
                0.42f,
                1.0f)
            : Color4F(
                0.80f,
                0.15f,
                0.15f,
                1.0f));

        hpFill->setPosition(
            Vec2(barLeft + 3, -80));

        hpFill->setScaleX(0.0f);

        panel->addChild(hpFill, 2);

        hpFill->runAction(
            Sequence::create(

                DelayTime::create(0.35f),

                EaseSineOut::create(
                    ScaleTo::create(
                        0.55f,
                        1.0f,
                        1.0f)),

                nullptr));
    }

    auto hpText =
        ui_helper::CreateLabel(
            std::to_string(
                data_.remaining_hp) +
            " / " +
            std::to_string(
                data_.max_hp),
            16,
            Color4B::WHITE);

    hpText->setPosition(
        Vec2(
            (barLeft + barRight) * 0.5f,
            -80));

    hpText->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(1, -1),
        1);

    panel->addChild(hpText, 3);

    // =====================================
    // 16. 本局随机种子
    // =====================================

    auto seedLabel =
        ui_helper::CreateLabel(
            "本局种子  #" +
            std::to_string(data_.seed),
            15,
            Color4B(150, 165, 185, 255));

    seedLabel->setPosition(
        Vec2(0, -130));

    panel->addChild(seedLabel, 2);
    // =====================================
// 17. 重新挑战按钮
// =====================================

    auto restartButton =
        ui_helper::CreateButton(
            "重新挑战",
            Size(205, 56),

            [this]()
            {
                if (callbacks_.on_restart)
                {
                    callbacks_.on_restart();
                }
            });

    restartButton->setPosition(
        Vec2(-122, -222));

    panel->addChild(restartButton, 5);

    // =====================================
    // 18. 返回主菜单按钮
    // =====================================

    auto menuButton =
        ui_helper::CreateButton(
            "返回主菜单",
            Size(205, 56),

            [this]()
            {
                if (callbacks_.on_return_menu)
                {
                    callbacks_.on_return_menu();
                }
            });

    menuButton->setPosition(
        Vec2(122, -222));

    panel->addChild(menuButton, 5);

    // =====================================
    // 19. 胜利特效
    // =====================================

    if (victory)
    {
        ui_helper::PlaySfx(
            kVictorySfxPath);

        auto effect =
            Sequence::create(

                DelayTime::create(0.45f),

                CallFunc::create(
                    [this, panelX, panelY]()
                    {
                        ui_helper::SpawnVictoryParticles(
                            this,
                            Vec2(panelX, panelY + 235));
                    }),

                nullptr);

        runAction(effect);
    }

    return true;
}