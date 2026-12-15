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

#include "Adventure/AdventureManager.h"
#include "Adventure/MapScene.h"
#include "Adventure/RewardScene.h"
#include "Adventure/ResultScene.h"

#include "Battle/BattleScene.h"
#include "UI/UIHelper.h"

#include <memory>
#include <utility>

USING_NS_CC;

namespace
{
    using Run = std::shared_ptr<AdventureManager>;

    constexpr unsigned kSeed = 12345;

    constexpr bool kDirectBattle = true;

    Scene* MenuPage();

    Scene* NextPage(Run run);

    Scene* Fight(
        Run run,
        const BattleSetup& setup);

    void Go(Scene* page)
    {
        auto* director = Director::getInstance();

        if (page)
        {
            director->replaceScene(page);
        }
        else if (auto* current =
            director->getRunningScene())
        {
            ui_helper::ShowToast(
                current,
                "场景加载失败，请检查运行资源",
                true);
        }
    }

    void Back()
    {
        Go(MenuPage());
    }

    Scene* MenuPage()
    {
        auto* scene = Scene::create();

        auto* background = LayerGradient::create(
            Color4B(29, 49, 70, 255),
            Color4B(10, 17, 29, 255));

        scene->addChild(background);

        auto* title = ui_helper::CreateLabel(
            "雾港尖塔",
            54,
            Color4B(247, 217, 153, 255));

        title->setPosition(640, 495);
        scene->addChild(title);

        auto* subtitle = ui_helper::CreateLabel(
            "选择角色，开始新的冒险",
            22,
            Color4B::WHITE);

        subtitle->setPosition(640, 410);
        scene->addChild(subtitle);

        for (int role : {1, 2})
        {
            auto* button = ui_helper::CreateButton(
                role == 1
                ? "铁壁战士"
                : "雾港毒术师",

                Size(245, 66),

                [role]()
                {
                    auto run =
                        std::make_shared<AdventureManager>(
                            role,
                            kSeed);

                    Go(NextPage(run));
                });

            button->setPosition(
                Vec2(
                    role == 1 ? 490 : 790,
                    300));

            scene->addChild(button);
        }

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
                        run->Seed());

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

            case AdventureStep::Camp:
            case AdventureStep::Reward:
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

    view->setFrameSize(1280, 720);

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