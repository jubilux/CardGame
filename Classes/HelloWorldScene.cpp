/****************************************************************************
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

 http://www.cocos2d-x.org

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
 ****************************************************************************/

#include "HelloWorldScene.h"
#include "Cards/CharacterSelectScene.h"
#include "GameSession.h"
#include "Common/GameConfig.h"
#include "Network/NetworkBattleSync.h"
#include "Network/LanDiscovery.h"
#include "ui/UITextField.h"

#include "Adventure/AdventureManager.h"
#include "Adventure/EventScene.h"
#include "Adventure/MapScene.h"
#include "Adventure/RewardScene.h"
#include "Adventure/ResultScene.h"

#include "Battle/BattleScene.h"
#include "UI/UIHelper.h"
#include "Cards/Character.h"
#include "Cards/CardView.h"
#include "Cards/CardFactory.h"

#include <map>
#include <functional>
#include <memory>
#include <utility>
#include <string>
#include <random>
#include <algorithm>

USING_NS_CC;

namespace
{
    using Run = std::shared_ptr<AdventureManager>;

    constexpr unsigned kSeed = 12345;

    constexpr bool kDirectBattle = false;

    Scene* ModePage();

    Scene* CharacterPage(
        bool fixed_seed,
        int selected_role = 1,
        Difficulty selected_difficulty = Difficulty::Normal);

    Scene* HelpPage();

    void CreateMenuBackground(Scene* scene);

    // 创建角色立绘
    void CreateCharacterPortrait(
        Scene* scene,
        int role_id);

    // 创建初始牌组展示
    void CreateStarterDeck(
        Scene* scene,
        int role_id);

    // 放大查看卡牌
    void ShowCardPreview(
        Scene* scene,
        CardId card_id);

    // 创建菜单环境粒子
    void CreateMenuParticles(Scene* scene);

    // 菜单按钮入场动画
    void PlayMenuButtonAnimation(
        cocos2d::ui::Button* button,
        float delay);

    // 标题入场及呼吸动画
    void PlayTitleAnimation(
        cocos2d::Label* title);

    Scene* MenuPage();

    Scene* NextPage(Run run);

    Scene* Fight(
        Run run,
        const BattleSetup& setup);

    void Go(Scene* page)
    {
        auto* director = Director::getInstance();

        auto* current =
            director->getRunningScene();

        if (!page)
        {
            if (current)
            {
                ui_helper::ShowToast(
                    current,
                    "场景加载失败，请检查运行资源",
                    true);
            }

            return;
        }

        // 防止场景切换过程中重复触发
        if (dynamic_cast<TransitionScene*>(current))
        {
            return;
        }

        if (!current)
        {
            director->runWithScene(page);
            return;
        }

        // 深色渐变过渡
        auto* transition = TransitionFade::create(
            0.40f,
            page,
            Color3B(5, 12, 22));

        if (transition)
        {
            director->replaceScene(transition);
        }
        else
        {
            director->replaceScene(page);
        }
    }

    void Back()
    {
        Go(MenuPage());
    }

    void CreateMenuBackground(Scene* scene)
    {
        // 默认渐变背景
        auto* background = LayerGradient::create(
            Color4B(29, 49, 70, 255),
            Color4B(10, 17, 29, 255));

        background->setContentSize(
            Size(1280, 720));

        scene->addChild(background, -10);

        const std::string path =
            "ui/menu/menu_bg.png";

        if (FileUtils::getInstance()
            ->isFileExist(path))
        {
            auto* image = Sprite::create(path);

            if (image)
            {
                const auto size =
                    image->getContentSize();

                if (size.width > 0 &&
                    size.height > 0)
                {
                    const float scale_x =
                        1280.0f / size.width;

                    const float scale_y =
                        720.0f / size.height;

                    const float base_scale =
                        std::max(scale_x, scale_y);

                    image->setAnchorPoint(
                        Vec2(0.5f, 0.5f));

                    image->setPosition(640, 360);

                    image->setScale(
                        base_scale * 1.015f);

                    scene->addChild(image, -9);

                    // 背景缓慢推近
                    auto* zoom_in =
                        EaseSineInOut::create(
                            ScaleTo::create(
                                12.0f,
                                base_scale * 1.065f));

                    // 背景缓慢拉远
                    auto* zoom_out =
                        EaseSineInOut::create(
                            ScaleTo::create(
                                12.0f,
                                base_scale * 1.015f));

                    image->runAction(
                        RepeatForever::create(
                            Sequence::create(
                                zoom_in,
                                zoom_out,
                                nullptr)));
                }
            }
        }

        // 整体暗色遮罩
        auto* mask = LayerColor::create(
            Color4B(3, 8, 18, 45),
            1280,
            720);

        scene->addChild(mask, -8);

        // 左侧渐变阴影，提高文字可读性
        auto* shadow = LayerGradient::create(
            Color4B(3, 10, 20, 165),
            Color4B(3, 10, 20, 0),
            Vec2(1, 0));

        shadow->setContentSize(
            Size(850, 720));

        shadow->setPosition(Vec2::ZERO);

        scene->addChild(shadow, -7);
    }

    void CreateMenuParticles(Scene* scene)
    {
        // 独立环境粒子层
        auto* particle_layer = Node::create();

        particle_layer->setPosition(Vec2::ZERO);

        scene->addChild(particle_layer, -2);

        // 独立随机数，不影响战斗随机种子
        static std::mt19937 rng(
            std::random_device{}());

        std::uniform_real_distribution<float>
            random_x(20.0f, 1260.0f);

        std::uniform_real_distribution<float>
            random_y(20.0f, 530.0f);

        std::uniform_real_distribution<float>
            random_radius(0.9f, 2.4f);

        std::uniform_real_distribution<float>
            random_duration(4.0f, 9.0f);

        std::uniform_real_distribution<float>
            random_delay(0.0f, 5.0f);

        std::uniform_real_distribution<float>
            random_distance(80.0f, 175.0f);

        std::uniform_real_distribution<float>
            random_offset(-35.0f, 35.0f);

        constexpr int particle_count = 55;

        for (int i = 0; i < particle_count; ++i)
        {
            auto* particle = DrawNode::create();

            const float radius =
                random_radius(rng);

            const float duration =
                random_duration(rng);

            const float delay =
                random_delay(rng);

            const float distance =
                random_distance(rng);

            const float offset =
                random_offset(rng);

            const Vec2 start_position(
                random_x(rng),
                random_y(rng));

            // 外层柔光
            particle->drawDot(
                Vec2::ZERO,
                radius * 2.6f,
                Color4F(
                    1.0f,
                    0.67f,
                    0.21f,
                    0.10f));

            // 中间光晕
            particle->drawDot(
                Vec2::ZERO,
                radius * 1.6f,
                Color4F(
                    1.0f,
                    0.76f,
                    0.31f,
                    0.25f));

            // 中心亮点
            particle->drawDot(
                Vec2::ZERO,
                radius,
                Color4F(
                    1.0f,
                    0.87f,
                    0.54f,
                    0.85f));

            particle->setPosition(
                start_position);

            particle->setScale(0.0f);

            particle_layer->addChild(particle);

            // 向上漂浮
            auto* move = MoveBy::create(
                duration,
                Vec2(offset, distance));

            // 光点逐渐出现、消失
            auto* glow = Sequence::create(
                EaseSineOut::create(
                    ScaleTo::create(
                        duration * 0.25f,
                        1.0f)),

                DelayTime::create(
                    duration * 0.45f),

                EaseSineIn::create(
                    ScaleTo::create(
                        duration * 0.30f,
                        0.0f)),

                nullptr);

            auto* animation = Spawn::create(
                move,
                glow,
                nullptr);

            auto* reset = CallFunc::create(
                [particle, start_position]()
                {
                    particle->setPosition(
                        start_position);

                    particle->setScale(0.0f);
                });

            auto* loop = RepeatForever::create(
                Sequence::create(
                    DelayTime::create(delay),
                    animation,
                    reset,
                    nullptr));

            particle->runAction(loop);
        }
    }

    void PlayTitleAnimation(Label* title)
    {
        if (!title)
        {
            return;
        }

        const Vec2 final_position =
            title->getPosition();

        // 初始位置稍微偏上
        title->setPosition(
            final_position + Vec2(0, 35));

        title->setScale(0.88f);

        title->setOpacity(0);

        // 标题进入
        auto* enter = Spawn::create(

            FadeIn::create(0.85f),

            EaseSineOut::create(
                MoveTo::create(
                    0.85f,
                    final_position)),

            EaseBackOut::create(
                ScaleTo::create(
                    0.85f,
                    1.0f)),

            nullptr);

        // 入场结束后开始轻微呼吸
        auto* breathing = CallFunc::create(
            [title]()
            {
                auto* scale_up =
                    EaseSineInOut::create(
                        ScaleTo::create(
                            2.8f,
                            1.025f));

                auto* scale_down =
                    EaseSineInOut::create(
                        ScaleTo::create(
                            2.8f,
                            1.0f));

                title->runAction(
                    RepeatForever::create(
                        Sequence::create(
                            scale_up,
                            scale_down,
                            nullptr)));
            });

        title->runAction(
            Sequence::create(
                enter,
                breathing,
                nullptr));
    }

    void PlayMenuButtonAnimation(
        cocos2d::ui::Button* button,
        float delay)
    {
        if (!button)
        {
            return;
        }

        const Vec2 final_position =
            button->getPosition();

        // 动画期间暂时禁止点击
        button->setTouchEnabled(false);

        button->setCascadeOpacityEnabled(true);

        button->setPosition(
            final_position + Vec2(-85, 0));

        button->setOpacity(0);

        button->setScale(0.94f);

        auto* move = EaseSineOut::create(
            MoveTo::create(
                0.38f,
                final_position));

        auto* fade = FadeIn::create(
            0.32f);

        auto* scale = EaseBackOut::create(
            ScaleTo::create(
                0.38f,
                1.0f));

        auto* enter = Spawn::create(
            move,
            fade,
            scale,
            nullptr);

        auto* enable = CallFunc::create(
            [button]()
            {
                button->setTouchEnabled(true);
            });

        button->runAction(
            Sequence::create(
                DelayTime::create(delay),
                enter,
                enable,
                nullptr));
    }

    void CreateCharacterPortrait(
        Scene* scene,
        int role_id)
    {
        const std::string path =
            role_id == 1
            ? "ui/menu/warrior.png"
            : "ui/menu/alchemist.png";

        if (!FileUtils::getInstance()
            ->isFileExist(path))
        {
            auto* missing =
                ui_helper::CreateLabel(
                    "角色立绘暂未加载",
                    24,
                    Color4B(210, 210, 210, 255));

            missing->setPosition(950, 380);

            scene->addChild(missing, 2);

            return;
        }

        auto* portrait = Sprite::create(path);

        if (!portrait)
        {
            return;
        }

        const auto size =
            portrait->getContentSize();

        if (size.width <= 0 ||
            size.height <= 0)
        {
            return;
        }

        // 限制角色立绘最大尺寸
        const float max_width = 500.0f;
        const float max_height = 600.0f;

        const float scale = std::min(
            max_width / size.width,
            max_height / size.height);

        portrait->setScale(scale);

        portrait->setAnchorPoint(
            Vec2(0.5f, 0.5f));

        // 初始位置略微偏右
        portrait->setPosition(1010, 390);

        portrait->setOpacity(0);

        scene->addChild(portrait, 2);

        // 入场动画
        auto* enter = Spawn::create(
            FadeIn::create(0.45f),

            EaseSineOut::create(
                MoveTo::create(
                    0.45f,
                    Vec2(960, 390))),

            nullptr);

        portrait->runAction(
            Sequence::create(
                enter,

                CallFunc::create(
                    [portrait]()
                    {
                        auto* floating =
                            RepeatForever::create(
                                Sequence::create(

                                    EaseSineInOut::create(
                                        MoveBy::create(
                                            2.0f,
                                            Vec2(0, 6))),

                                    EaseSineInOut::create(
                                        MoveBy::create(
                                            2.0f,
                                            Vec2(0, -6))),

                                    nullptr));

                        portrait->runAction(floating);
                    }),

                nullptr));
    }

    void ShowCardPreview(
        Scene* scene,
        CardId card_id)
    {
        if (!scene)
        {
            return;
        }

        // 防止重复打开
        if (scene->getChildByName("card_preview"))
        {
            return;
        }

        auto* overlay = LayerColor::create(
            Color4B(0, 0, 0, 205),
            1280,
            720);

        overlay->setName("card_preview");

        scene->addChild(overlay, 100);

        // 拦截底层鼠标操作
        auto* listener =
            EventListenerTouchOneByOne::create();

        listener->setSwallowTouches(true);

        listener->onTouchBegan =
            [](Touch*, Event*)
            {
                return true;
            };

        listener->onTouchEnded =
            [overlay](Touch*, Event*)
            {
                overlay->removeFromParent();
            };

        overlay->getEventDispatcher()
            ->addEventListenerWithSceneGraphPriority(
                listener,
                overlay);

        // 创建实际卡牌
        auto* card = CardView::Create(
            card_id,
            false,
            nullptr);

        if (!card)
        {
            overlay->removeFromParent();

            ui_helper::ShowToast(
                scene,
                "卡牌加载失败",
                true);

            return;
        }

        card->setPosition(640, 385);

        card->setScale(0.45f);

        overlay->addChild(card, 2);

        // 卡牌弹出动画
        card->runAction(
            EaseBackOut::create(
                ScaleTo::create(
                    0.25f,
                    0.82f)));

        auto* hint = ui_helper::CreateLabel(
            "点击任意位置关闭",
            20,
            Color4B(220, 225, 235, 255));

        hint->setPosition(640, 48);

        overlay->addChild(hint, 3);
    }

    void CreateStarterDeck(
        Scene* scene,
        int role_id)
    {
        auto role = Character::Create(role_id);

        const auto deck = role->StarterDeck();

        // 统计相同卡牌的数量
        std::map<CardId, int> card_counts;

        for (CardId id : deck)
        {
            ++card_counts[id];
        }

        auto* title = ui_helper::CreateLabel(
            "初始牌组  " +
            std::to_string(deck.size()) +
            " 张",
            23,
            Color4B(246, 211, 146, 255));

        title->setAnchorPoint(
            Vec2(0, 0.5f));

        title->setPosition(70, 305);

        scene->addChild(title, 4);

        const float start_x = 115.0f;

        const float spacing = 100.0f;

        const float y = 205.0f;

        int index = 0;

        for (const auto& item : card_counts)
        {
            const CardId card_id = item.first;

            const int count = item.second;

            auto* card = CardView::Create(
                card_id,
                false,

                [scene](CardId id)
                {
                    ShowCardPreview(scene, id);
                });

            if (!card)
            {
                continue;
            }

            const float x =
                start_x + index * spacing;

            card->setPosition(x, y);

            card->setScale(0.17f);

            scene->addChild(card, 4);

            // 卡牌数量
            auto* count_label =
                ui_helper::CreateLabel(
                    "×" + std::to_string(count),
                    19,
                    Color4B(250, 220, 160, 255));

            count_label->setPosition(
                Vec2(x, 125));

            scene->addChild(count_label, 5);

            ++index;
        }
    }

    Scene* MenuPage()
    {
        auto* scene = Scene::create();

        // 创建动态背景
        CreateMenuBackground(scene);

        // 创建环境粒子
        CreateMenuParticles(scene);

        // 游戏主标题
        auto* title = ui_helper::CreateLabel(
            "雾港尖塔",
            80,
            Color4B(250, 218, 153, 255));

        title->setPosition(290, 530);

        title->enableShadow(
            Color4B(0, 0, 0, 230),
            Size(4, -4),
            2);

        title->enableOutline(
            Color4B(70, 43, 15, 230),
            2);

        scene->addChild(title, 2);

        PlayTitleAnimation(title);

        // 英文副标题
        auto* subtitle =
            ui_helper::CreateLabel(
                "SPIRE OF THE MIST HARBOR",
                19,
                Color4B(191, 209, 216, 255));

        subtitle->setPosition(290, 467);

        subtitle->setOpacity(0);

        scene->addChild(subtitle, 2);

        subtitle->runAction(
            Sequence::create(
                DelayTime::create(0.35f),
                FadeIn::create(0.65f),
                nullptr));

        // 标题下方分隔线
        auto* line = DrawNode::create();

        line->setPosition(290, 435);

        line->drawSegment(
            Vec2(-175, 0),
            Vec2(175, 0),
            1.0f,
            Color4F(
                0.83f,
                0.69f,
                0.39f,
                0.85f));

        // 中心菱形装饰
        Vec2 diamond[4] =
        {
            Vec2(0, 6),
            Vec2(6, 0),
            Vec2(0, -6),
            Vec2(-6, 0)
        };

        line->drawSolidPoly(
            diamond,
            4,
            Color4F(
                1.0f,
                0.83f,
                0.48f,
                1.0f));

        line->setScaleX(0.0f);

        scene->addChild(line, 2);

        line->runAction(
            Sequence::create(
                DelayTime::create(0.50f),

                EaseSineOut::create(
                    ScaleTo::create(
                        0.55f,
                        1.0f,
                        1.0f)),

                nullptr));

        // 开始游戏
        auto* start_button =
            ui_helper::CreateButton(
                "开始游戏",
                Size(280, 65),
                []()
                {
                    Go(ModePage());
                });

        start_button->setPosition(
            Vec2(290, 355));

        scene->addChild(start_button, 3);

        PlayMenuButtonAnimation(
            start_button,
            0.65f);

        // 游戏说明
        auto* help_button =
            ui_helper::CreateButton(
                "游戏说明",
                Size(280, 65),
                []()
                {
                    Go(HelpPage());
                });

        help_button->setPosition(
            Vec2(290, 267));

        scene->addChild(help_button, 3);

        PlayMenuButtonAnimation(
            help_button,
            0.80f);

        // 退出游戏
        auto* exit_button =
            ui_helper::CreateButton(
                "退出游戏",
                Size(280, 65),

                [scene]()
                {
                    ui_helper::ShowConfirmDialog(
                        scene,
                        "退出游戏",
                        "确定要离开雾港尖塔吗？",
                        []()
                        {
                            Director::getInstance()
                                ->end();
                        });
                });

        exit_button->setPosition(
            Vec2(290, 179));

        scene->addChild(exit_button, 3);

        PlayMenuButtonAnimation(
            exit_button,
            0.95f);

        return scene;
    }

    // 房间持有同步器；进入战场后由 BattleScene 继续轮询同一个连接。
    class HarborLobby final : public Scene
    {
        using Button = cocos2d::ui::Button;
        std::shared_ptr<NetworkBattleSync> sync;
        LanDiscovery discovery;
        Node* entry = nullptr, * room = nullptr;
        Label* status = nullptr, * seats[2] = {};
        Button* found = nullptr, * ready = nullptr, * start = nullptr;
        cocos2d::ui::TextField* ip = nullptr;
        std::vector<RoomAdvert> hosts;
        size_t index = 0;
        bool host = false, leaving = false, scanning = false;
        float elapsed = 0, scanTime = 1;
        std::string last;
        Difficulty coop_difficulty = Difficulty::Normal;
        Button* difficulty_btn = nullptr;

        Label* Caption(Node* parent, const std::string& value, float y, float size)
        {
            auto* p = ui_helper::CreateLabel(value, size, Color4B(243, 216, 160, 255));
            p->setPosition(Vec2(640, y));
            parent->addChild(p);
            return p;
        }
        Button* Add(Node* parent, const std::string& title, float x, float y,
            float width, std::function<void()> action)
        {
            auto* b = ui_helper::CreateButton(title, Size(width, 54), std::move(action));
            b->setPosition(Vec2(x, y));
            parent->addChild(b);
            return b;
        }
        void Scan()
        {
            sync.reset();
            discovery.StopAdvertising();
            discovery.StopScanning();
            scanning = discovery.StartScanning();
            hosts.clear();
            index = 0;
            scanTime = 1;
            last.clear();
            entry->setVisible(true);
            room->setVisible(false);
            found->setEnabled(false);
            found->setTitleText("搜索附近房间");
            status->setString(scanning ? "连接同一局域网，或输入房主的 IPv4 地址" :
                "自动发现不可用，请输入房主 IPv4 地址");
        }
        void Connect(bool create, std::string address)
        {
            if (sync || leaving) return;
            if (!create && address.empty()) {
                ui_helper::ShowToast(this, "请填写房主 IPv4 地址", true);
                return;
            }
            ip->didNotSelectSelf();
            entry->setVisible(false);
            discovery.StopScanning();
            elapsed = 0;
            host = create;
            sync = std::make_shared<NetworkBattleSync>();
            if (host) {
                sync->OpenHost();
                bool advertised = sync->Stage() == NetStage::Waiting &&
                    discovery.StartAdvertising("Fog Harbor", config::kTcpPort);
                status->setString(advertised ? "房间已创建，等待队友加入…" :
                    "请队友使用本机 IPv4 地址加入");
            }
            else {
                sync->OpenGuest(address);
                status->setString("正在连接 " + address);
            }
        }
        void Pick(int role)
        {
            if (sync && sync->Stage() == NetStage::Room) sync->SetReady(role, false);
        }
    public:
        CREATE_FUNC(HarborLobby);
        bool init() override
        {
            if (!Scene::init()) return false;
            CreateMenuBackground(this);
            auto* panel = LayerColor::create(Color4B(6, 17, 30, 218), 820, 530);
            panel->setPosition(Vec2(230, 115));
            addChild(panel);
            auto* rule = DrawNode::create();
            rule->drawSegment(Vec2(270, 555), Vec2(1010, 555), 1, Color4F(.78f, .62f, .32f, .9f));
            addChild(rule);
            Caption(this, "双人合作  ·  雾港会合", 599, 34);
            status = Caption(this, "", 510, 21);
            entry = Node::create();
            room = Node::create();
            addChild(entry);
            addChild(room);
            Add(entry, "创建房间", 640, 429, 300, [this] { Connect(true, ""); });
            found = Add(entry, "搜索附近房间", 592, 348, 360, [this] {
                if (!hosts.empty()) Connect(false, hosts[index].host_ip);
                });
            Add(entry, "换一个", 852, 348, 136, [this] {
                if (hosts.empty()) return;
                index = (index + 1) % hosts.size();
                found->setTitleText("加入  " + hosts[index].host_ip);
                });
            auto* fieldBg = LayerColor::create(Color4B(35, 57, 73, 245), 290, 48);
            fieldBg->setPosition(Vec2(360, 242));
            entry->addChild(fieldBg);
            ip = cocos2d::ui::TextField::create("房主 IPv4 地址", "fonts/SourceHanSerifSC-Regular.otf", 22);
            ip->setMaxLengthEnabled(true);
            ip->setMaxLength(15);
            ip->setPosition(Vec2(505, 266));
            ip->setTouchSize(Size(290, 48));
            ip->setTouchAreaEnabled(true);
            entry->addChild(ip);
            Add(entry, "直接加入", 810, 266, 220, [this] { Connect(false, ip->getString()); });
            seats[0] = Caption(room, "", 444, 23);
            seats[1] = Caption(room, "", 394, 23);
            Add(room, "铁壁战士", 495, 315, 246, [this] { Pick(1); });
            Add(room, "雾港毒术师", 785, 315, 246, [this] { Pick(2); });
            ready = Add(room, "准备", 495, 236, 246, [this] {
                if (!sync || sync->Stage() != NetStage::Room) return;
                const auto seat = sync->Lobby().Seats()[host ? 0 : 1];
                sync->SetReady(seat.role_id, !seat.ready);
                });
            start = Add(room, "开始战斗", 785, 236, 246, [this] {
                if (sync && host) sync->StartBattle(coop_difficulty);
                });
            difficulty_btn = Add(room, "难度：普通", 420, 158, 210, [this] {
                if (!host) return;
                const int next =
                    (static_cast<int>(coop_difficulty) + 1) %
                    static_cast<int>(difficulty_config::kProfiles.size());
                coop_difficulty = static_cast<Difficulty>(next);
                difficulty_btn->setTitleText(
                    std::string("难度：") +
                    difficulty_config::GetProfile(coop_difficulty).name);
                });
            Add(this, "返回", 640, 158, 174, [this] {
                if (leaving) return;
                if (sync) { Scan(); return; }
                leaving = true;
                discovery.StopScanning();
                Go(ModePage());
                });
            Scan();
            scheduleUpdate();
            return true;
        }
        void update(float dt) override
        {
            if (leaving || Director::getInstance()->getRunningScene() != this) return;
            if (!sync) {
                scanTime += dt;
                if (!scanning || scanTime < .45f) return;
                scanTime = 0;
                hosts = discovery.PollDiscoveredRooms();
                if (index >= hosts.size()) index = 0;
                found->setEnabled(!hosts.empty());
                found->setTitleText(hosts.empty() ? "搜索附近房间" : "加入  " + hosts[index].host_ip);
                return;
            }
            sync->Tick();
            const auto stage = sync->Stage();
            if (stage == NetStage::Waiting) {
                if (host) discovery.PollDiscoveredRooms();
                else if ((elapsed += dt) > 12.f) {
                    Scan();
                    ui_helper::ShowToast(this, "连接超时，请检查房主地址和网络", true);
                }
                return;
            }
            discovery.StopAdvertising();
            if (stage == NetStage::Failed) {
                const auto error = sync->Notice();
                Scan();
                ui_helper::ShowToast(this, "连接失败：" + error, true);
                return;
            }
            if (stage == NetStage::Room) {
                room->setVisible(true);
                const auto& lobby = sync->Lobby();
                const auto key = lobby.Encode();
                if (key == last) return;
                last = key;
                status->setString(host ? "你是房主  ·  双方准备后可开战" : "你是队友  ·  准备后等待房主开战");
                for (int i = 0; i < 2; ++i) {
                    auto seat = lobby.Seats()[i];
                    seats[i]->setString(std::string(i == 0 ? "P1 房主    " : "P2 队友    ") +
                        (seat.role_id == 1 ? "铁壁战士" : "雾港毒术师") +
                        (seat.ready ? "    已准备" : "    未准备"));
                }
                ready->setTitleText(lobby.Seats()[host ? 0 : 1].ready ? "取消准备" : "准备");
                start->setTitleText(host ? "开始战斗" : "等待房主");
                start->setEnabled(host && lobby.CanStart());
                if (difficulty_btn) {
                    difficulty_btn->setVisible(host);
                    difficulty_btn->setTitleText(
                        std::string("难度：") +
                        difficulty_config::GetProfile(coop_difficulty).name);
                }
            }
            else if ((stage == NetStage::Fight || stage == NetStage::Finished) && sync->Revision()) {
                auto* fight = BattleScene::CreateOnline(sync);
                if (!fight) {
                    Scan();
                    ui_helper::ShowToast(this, "无法加载战斗", true);
                    return;
                }
                // Keep the shared connection alive on the result page. The host may
                // still have the terminal snapshot queued for its peer.
                auto connection = sync;
                fight->SetSoloCallbacks(
                    [connection](const BattleSnapshot& snapshot) {
                        if (!snapshot.IsFinished()) return;
                        ResultSceneCallbacks callbacks;
                        callbacks.on_restart = [] { Go(HarborLobby::create()); };
                        callbacks.on_return_menu = [] { Go(ModePage()); };
                        auto* result = ResultScene::CreateWithData(
                            ResultScene::BuildDataFromCoopSnapshot(snapshot),
                            std::move(callbacks));
                        if (!result) return;
                        result->schedule([connection](float) { connection->Tick(); },
                                         "coop-result-network-pump");
                        Go(result);
                    },
                    [] { Back(); });
                leaving = true;
                Go(fight);
            }
        }
    };

    // 由选角场景持有会话，避免场景切换后使用栈上对象。
    class SelectionOwner final : public cocos2d::Ref
    {
    public:
        SelectionOwner(bool fixed_seed, Difficulty level)
            : session(
                [fixed_seed, level](int role)
                {
                    unsigned seed = kSeed;
                    if (!fixed_seed)
                    {
                        static std::mt19937 rng(std::random_device{}());
                        seed = rng();
                    }
                    auto run = std::make_shared<AdventureManager>(
                        role, seed,
                        fixed_seed ? MapMode::Classic : MapMode::Procedural,
                        level);
                    Go(NextPage(run));
                },
                []() { Go(ModePage()); })
        {
        }

        GameSession session;
    };

    Scene* OpenSelection(bool fixed_seed, Difficulty level)
    {
        auto* owner = new SelectionOwner(fixed_seed, level);
        auto* page = CharacterSelectScene::CreateScene(&owner->session);
        if (page)
        {
            page->setUserObject(owner);
            owner->release();
            return page;
        }
        owner->release();
        CCLOG("CharacterSelectScene unavailable; using original selection page.");
        return CharacterPage(fixed_seed, 1, level);
    }

    Scene* DifficultyPage(bool fixed_seed)
    {
        auto* scene = Scene::create();
        CreateMenuBackground(scene);
        auto* shade = LayerColor::create(Color4B(5, 13, 22, 155), 1280, 720);
        scene->addChild(shade, 1);

        auto* heading = ui_helper::CreateLabel(
            fixed_seed ? "固定种子挑战  ·  选择难度" : "单人冒险  ·  选择难度",
            36, Color4B(241, 207, 149, 255));
        heading->setPosition(Vec2(640, 615));
        scene->addChild(heading, 2);

        float y = 495.0f;
        for (const auto& profile : difficulty_config::kProfiles)
        {
            auto* button = ui_helper::CreateButton(
                profile.name, Size(290, 62),
                [fixed_seed, level = profile.level]()
                {
                    Go(OpenSelection(fixed_seed, level));
                });
            button->setPosition(Vec2(640, y));
            scene->addChild(button, 2);
            auto* hint = ui_helper::CreateLabel(
                profile.summary, 18, Color4B(219, 229, 233, 255));
            hint->setPosition(Vec2(640, y - 53));
            scene->addChild(hint, 2);
            y -= 135.0f;
        }
        auto* back = ui_helper::CreateButton(
            "返回", Size(160, 52), []() { Go(ModePage()); });
        back->setPosition(Vec2(130, 62));
        scene->addChild(back, 2);
        return scene;
    }

    Scene* ModePage()
    {
        auto* scene = Scene::create();

        CreateMenuBackground(scene);

        // 背景遮罩
        auto* mask = LayerColor::create(
            Color4B(5, 12, 24, 145),
            1280,
            720);

        scene->addChild(mask);

        auto* title = ui_helper::CreateLabel(
            "选择游戏模式",
            48,
            Color4B(248, 220, 163, 255));

        title->setPosition(640, 620);

        scene->addChild(title, 2);

        // 创建模式选择面板
        auto create_mode =
            [scene](
                float x,
                const std::string& name,
                const std::string& description,
                const Color4B& color,
                const std::string& button_text,
                std::function<void()> callback)
            {
                auto* panel = LayerColor::create(
                    Color4B(14, 28, 43, 225),
                    310,
                    360);

                panel->setPosition(
                    Vec2(x - 155, 185));

                scene->addChild(panel, 1);

                auto* border = DrawNode::create();

                border->drawRect(
                    Vec2(0, 0),
                    Vec2(310, 360),
                    Color4F(
                        color.r / 255.0f,
                        color.g / 255.0f,
                        color.b / 255.0f,
                        0.85f));

                panel->addChild(border);

                auto* name_label =
                    ui_helper::CreateLabel(
                        name,
                        31,
                        color);

                name_label->setPosition(
                    Vec2(155, 285));

                panel->addChild(name_label);

                auto* line = DrawNode::create();

                line->drawSegment(
                    Vec2(40, 245),
                    Vec2(270, 245),
                    1.0f,
                    Color4F(
                        0.6f,
                        0.65f,
                        0.73f,
                        0.6f));

                panel->addChild(line);

                auto* description_label =
                    ui_helper::CreateLabel(
                        description,
                        19,
                        Color4B(210, 222, 232, 255));

                description_label->setWidth(265);

                description_label->setLineHeight(32);

                description_label->setPosition(
                    Vec2(155, 177));

                panel->addChild(description_label);

                auto* button =
                    ui_helper::CreateButton(
                        button_text,
                        Size(220, 55),
                        std::move(callback));

                button->setPosition(
                    Vec2(155, 65));

                panel->addChild(button, 2);
            };

        // 单人模式
        create_mode(
            285,
            "单人冒险",
            "独自踏入迷雾笼罩的港口\n"
            "收集卡牌与遗物\n"
            "击败断钟守卫",
            Color4B(244, 204, 123, 255),
            "进入冒险",
            []()
            {
                Go(DifficultyPage(false));
            });

        // 双人模式
        create_mode(
            640,
            "双人合作",
            "与另一名冒险者并肩作战\n"
            "使用援护卡牌\n"
            "共同迎战强敌",
            Color4B(107, 222, 216, 255),
            "进入大厅",
            []() { Go(HarborLobby::create()); });

        // 固定种子模式
        create_mode(
            995,
            "固定种子挑战",
            "使用固定随机种子\n"
            "重复挑战相同的发牌序列\n"
            "比较不同的战斗策略",
            Color4B(202, 151, 255, 255),
            "开始挑战",
            []()
            {
                Go(DifficultyPage(true));
            });

        // 返回按钮
        auto* back_button =
            ui_helper::CreateButton(
                "返回",
                Size(160, 50),
                []()
                {
                    Back();
                });

        back_button->setPosition(
            Vec2(125, 65));

        scene->addChild(back_button, 3);

        return scene;
    }

    Scene* CharacterPage(
        bool fixed_seed,
        int selected_role,
        Difficulty selected_difficulty)
    {
        auto* scene = Scene::create();

        CreateMenuBackground(scene);

        auto role =
            Character::Create(selected_role);

        const bool warrior =
            selected_role == 1;

        // 不同角色使用不同的主题颜色
        const Color4B theme_color =
            warrior
            ? Color4B(250, 194, 109, 255)
            : Color4B(107, 235, 183, 255);

        // 全屏暗色遮罩
        auto* mask = LayerColor::create(
            Color4B(4, 10, 20, 90),
            1280,
            720);

        scene->addChild(mask, -5);

        // 左侧信息区域
        auto* panel = LayerColor::create(
            Color4B(8, 19, 32, 200),
            690,
            720);

        scene->addChild(panel, -3);

        // 角色立绘
        CreateCharacterPortrait(
            scene,
            selected_role);

        // 页面标题
        auto* title = ui_helper::CreateLabel(
            "选择角色",
            30,
            Color4B(215, 224, 235, 255));

        title->setAnchorPoint(
            Vec2(0, 0.5f));

        title->setPosition(70, 665);

        scene->addChild(title, 3);

        // 当前模式
        auto* mode_label =
            ui_helper::CreateLabel(
                fixed_seed
                ? "固定种子挑战"
                : "单人冒险",
                18,
                Color4B(155, 191, 207, 255));

        mode_label->setAnchorPoint(
            Vec2(1, 0.5f));

        mode_label->setPosition(640, 665);

        scene->addChild(mode_label, 3);

        // 角色切换按钮
        for (int id : {1, 2})
        {
            auto character =
                Character::Create(id);

            const float x =
                id == 1 ? 200.0f : 500.0f;

            const bool selected =
                id == selected_role;

            auto* button =
                ui_helper::CreateButton(
                    character->Name(),
                    Size(250, 58),

                    [fixed_seed, selected_role, selected_difficulty, id]()
                    {
                        if (id == selected_role)
                        {
                            return;
                        }

                        Go(CharacterPage(
                            fixed_seed,
                            id,
                            selected_difficulty));
                    });

            button->setPosition(
                Vec2(x, 590));

            scene->addChild(button, 3);

            // 当前角色下方的高亮线
            if (selected)
            {
                auto* indicator =
                    DrawNode::create();

                const Color4F color(
                    theme_color.r / 255.0f,
                    theme_color.g / 255.0f,
                    theme_color.b / 255.0f,
                    1.0f);

                indicator->drawSegment(
                    Vec2(x - 110, 551),
                    Vec2(x + 110, 551),
                    2.0f,
                    color);

                scene->addChild(indicator, 4);

                // 高亮呼吸动画
                indicator->runAction(
                    RepeatForever::create(
                        Sequence::create(
                            FadeTo::create(
                                0.9f,
                                120),

                            FadeTo::create(
                                0.9f,
                                255),

                            nullptr)));
            }
        }

        // 角色名称
        auto* name_label =
            ui_helper::CreateLabel(
                role->Name(),
                48,
                theme_color);

        name_label->setAnchorPoint(
            Vec2(0, 0.5f));

        name_label->setPosition(70, 495);

        name_label->enableShadow(
            Color4B(0, 0, 0, 220),
            Size(2, -2),
            1);

        scene->addChild(name_label, 3);

        name_label->setOpacity(0);

        name_label->runAction(
            FadeIn::create(0.35f));

        // 初始生命值
        auto* hp_label =
            ui_helper::CreateLabel(
                "生命  " +
                std::to_string(role->MaxHp()) +
                " / " +
                std::to_string(role->MaxHp()),
                23,
                Color4B(255, 130, 130, 255));

        hp_label->setAnchorPoint(
            Vec2(0, 0.5f));

        hp_label->setPosition(70, 440);

        scene->addChild(hp_label, 3);

        // 角色玩法标签
        auto* style_label =
            ui_helper::CreateLabel(
                warrior
                ? "护盾  /  防御  /  持续作战"
                : "中毒  /  引爆  /  持续伤害",
                19,
                theme_color);

        style_label->setAnchorPoint(
            Vec2(0, 0.5f));

        style_label->setPosition(300, 440);

        scene->addChild(style_label, 3);

        // 被动技能说明
        auto* passive =
            ui_helper::CreateLabel(
                role->PassiveDescription(),
                21,
                Color4B(220, 230, 240, 255));

        passive->setWidth(570);

        passive->setLineHeight(31);

        passive->setLineBreakWithoutSpace(true);

        passive->setAlignment(
            TextHAlignment::LEFT,
            TextVAlignment::CENTER);

        passive->setAnchorPoint(
            Vec2(0, 0.5f));

        passive->setPosition(70, 380);

        scene->addChild(passive, 3);

        // 分隔线
        auto* line = DrawNode::create();

        line->drawSegment(
            Vec2(70, 337),
            Vec2(640, 337),
            1.0f,
            Color4F(
                0.65f,
                0.73f,
                0.80f,
                0.55f));

        scene->addChild(line, 3);

        // 初始牌组
        CreateStarterDeck(
            scene,
            selected_role);

        // 返回模式选择
        auto* back_button =
            ui_helper::CreateButton(
                "返回",
                Size(165, 52),

                []()
                {
                    Go(ModePage());
                });

        back_button->setPosition(
            Vec2(150, 55));

        scene->addChild(back_button, 5);

        // 难度选择（数据驱动，直接读取 difficulty_config::kProfiles）
        const auto& active_profile =
            difficulty_config::GetProfile(selected_difficulty);
        auto* diff_hint = ui_helper::CreateLabel(
            std::string("当前难度：") + active_profile.name + "  ·  " +
            active_profile.summary,
            16,
            Color4B(210, 224, 240, 255));
        diff_hint->setPosition(Vec2(600, 102));
        scene->addChild(diff_hint, 5);

        for (std::size_t i = 0; i < difficulty_config::kProfiles.size(); ++i)
        {
            const auto& prof = difficulty_config::kProfiles[i];
            const bool active = prof.level == selected_difficulty;
            const float bx = 440.0f + static_cast<float>(i) * 160.0f;
            auto* dbtn = ui_helper::CreateButton(
                active ? (std::string("★ ") + prof.name) : prof.name,
                Size(142, 46),
                [fixed_seed, selected_role, level = prof.level,
                selected_difficulty]()
                {
                    if (level == selected_difficulty)
                    {
                        return;
                    }
                    Go(CharacterPage(fixed_seed, selected_role, level));
                });
            dbtn->setPosition(Vec2(bx, 55));
            dbtn->setOpacity(active ? 255 : 175);
            scene->addChild(dbtn, 5);
        }

        // 确认角色并开始游戏
        auto* confirm_button =
            ui_helper::CreateButton(
                "开始冒险",
                Size(255, 65),

                [fixed_seed, selected_role, selected_difficulty]()
                {
                    unsigned seed = kSeed;

                    if (!fixed_seed)
                    {
                        static std::mt19937 rng(
                            std::random_device{}());

                        seed = rng();
                    }

                    auto run =
                        std::make_shared<AdventureManager>(
                            selected_role,
                            seed,
                            fixed_seed ? MapMode::Classic
                            : MapMode::Procedural,
                            selected_difficulty);

                    Go(NextPage(run));
                });

        confirm_button->setPosition(
            Vec2(1080, 55));

        scene->addChild(confirm_button, 5);

        return scene;
    }

    Scene* HelpPage()
    {
        auto* scene = Scene::create();

        CreateMenuBackground(scene);

        auto* panel = LayerColor::create(
            Color4B(12, 25, 40, 235),
            940,
            540);

        panel->setPosition(170, 100);

        scene->addChild(panel);

        auto* title = ui_helper::CreateLabel(
            "游戏说明",
            42,
            Color4B(247, 217, 153, 255));

        title->setPosition(470, 480);

        panel->addChild(title);

        const std::string rules =
            "冒险目标\n"
            "选择角色，在分支地图中前进，最终击败断钟守卫。\n\n"
            "战斗规则\n"
            "每回合获得3点基础能量，抽取最多5张基础回合手牌。\n"
            "拖动单体攻击牌至敌人，拖动防御牌至战场中央。\n"
            "点击结束回合后，敌人将按照预告的行动执行。\n\n"
            "状态效果\n"
            "护盾可以抵消普通伤害，中毒会造成持续生命伤害。\n\n"
            "冒险奖励\n"
            "战斗胜利后可以选择新卡牌，营地可恢复生命或获得遗物。";

        auto* content = ui_helper::CreateLabel(
            rules,
            20,
            Color4B(213, 225, 235, 255));

        content->setWidth(820);

        content->setLineHeight(27);

        content->setAlignment(
            TextHAlignment::LEFT,
            TextVAlignment::CENTER);

        content->setLineBreakWithoutSpace(true);

        content->setPosition(470, 240);

        panel->addChild(content);

        auto* back_button =
            ui_helper::CreateButton(
                "返回",
                Size(160, 50),
                []()
                {
                    Back();
                });

        back_button->setPosition(
            Vec2(125, 55));

        scene->addChild(back_button, 3);

        return scene;
    }

    Scene* Fight(
        Run run,
        const BattleSetup& setup)
    {
        auto* scene =
            BattleScene::CreateScene(setup);

        if (scene)
        {
            scene->SetSoloCallbacks(

                [run](const BattleSnapshot& snapshot)
                {
                    if (run->Step() !=
                        AdventureStep::Battle)
                    {
                        return;
                    }

                    if (!snapshot.IsFinished())
                        return;

                    run->FinishBattle(snapshot);

                    Go(NextPage(run));
                },

                Back);
        }

        return scene;
    }

    Scene* NextPage(Run run)
    {
        const auto restart = [run]()
            {
                auto next =
                    std::make_shared<AdventureManager>(
                        run->Hero().character_id,
                        run->Seed(),
                        run->Route().Mode(),
                        run->DifficultyLevel());

                Go(NextPage(next));
            };

        switch (run->Step())
        {
            case AdventureStep::Map:
            {
                MapSceneCallbacks cb;

                cb.on_enter_node = [run](NodeId node)
                    {
                        BattleSetup setup;

                        if (!run->EnterNode(node, setup))
                            return;

                        if (run->Step() ==
                            AdventureStep::Battle)
                        {
                            Go(Fight(run, setup));
                        }
                        else
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_restart = restart;

                cb.on_return_menu = Back;

                return MapScene::CreateWithData(
                    MapScene::BuildDataFromAdventure(*run),
                    std::move(cb));
            }

            case AdventureStep::Event:
            {
                EventSceneCallbacks cb;

                cb.on_choose_option = [run](std::size_t index)
                    {
                        std::string feedback;
                        if (run->ChooseEventOption(index, &feedback))
                        {
                            auto* next = NextPage(run);
                            Go(next);
                            if (next && !feedback.empty())
                            {
                                ui_helper::ShowToast(next, feedback, false);
                            }
                        }
                    };

                cb.on_return_menu = Back;

                return EventScene::CreateWithData(
                    EventScene::BuildDataFromAdventure(*run),
                    std::move(cb));
            }

            case AdventureStep::Camp:
            case AdventureStep::Reward:
            case AdventureStep::PotionReward:
            {
                RewardSceneCallbacks cb;

                cb.on_pick_card = [run](CardId id)
                    {
                        if (run->TakeRewardCard(id))
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_skip_card = [run]()
                    {
                        if (run->SkipReward())
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_camp_heal = [run]()
                    {
                        if (run->ChooseCampHeal())
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_camp_relic = [run](RelicId id)
                    {
                        if (run->ChooseCampRelic(id))
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_take_potion = [run](int slot)
                    {
                        if (run->TakePotion(slot))
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_skip_potion = [run]()
                    {
                        if (run->SkipPotion())
                        {
                            Go(NextPage(run));
                        }
                    };

                cb.on_return_menu = Back;

                return RewardScene::CreateWithData(
                    RewardScene::BuildDataFromAdventure(
                        *run),
                    std::move(cb));
            }

            case AdventureStep::Won:
            case AdventureStep::Lost:
            {
                ResultSceneCallbacks cb;

                cb.on_restart = restart;

                cb.on_return_menu = Back;

                return ResultScene::CreateWithData(
                    ResultScene::BuildDataFromAdventure(
                        *run),
                    std::move(cb));
            }

            case AdventureStep::Battle:
                break;
        }

        return nullptr;
    }
}

Scene* HelloWorld::createScene()
{
    auto* director = Director::getInstance();

    auto* view = director->getOpenGLView();

#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32

    view->setFrameSize(1600, 900);

#endif

    view->setDesignResolutionSize(
        1280,
        720,
        ResolutionPolicy::SHOW_ALL);

    director->setContentScaleFactor(1.0f);

    director->setDisplayStats(false);

    if (kDirectBattle)
    {
        auto run =
            std::make_shared<AdventureManager>(
                1,
                kSeed);

        BattleSetup setup;

        if (run->EnterNode(1, setup))
        {
            if (auto* battle = Fight(run, setup))
            {
                return battle;
            }
        }
    }

    return MenuPage();
}

bool HelloWorld::init()
{
    return Scene::init();
}

void HelloWorld::menuCloseCallback(cocos2d::Ref*)
{
    Director::getInstance()->end();
}
