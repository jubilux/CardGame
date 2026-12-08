#include "Adventure/ResultScene.h"

#include <sstream>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "audio/include/AudioEngine.h"
#include "ui/CocosGUI.h"

namespace {

void PlayOptionalSfx(const char* path) {
  if (cocos2d::FileUtils::getInstance()->isFileExist(path)) {
    cocos2d::AudioEngine::play2d(path, false, 0.6f);
  }
}

cocos2d::ui::Button* CreateResultButton(const std::string& title,
                                        const cocos2d::Size& size,
                                        const cocos2d::Color4F& fill,
                                        std::function<void()> on_click) {
  auto* button = cocos2d::ui::Button::create();
  button->ignoreContentAdaptWithSize(false);
  button->setContentSize(size);
  button->setTitleText(title);
  button->setTitleFontName("Microsoft YaHei");
  button->setTitleFontSize(18.0f);
  button->setTitleColor(cocos2d::Color3B::WHITE);

  auto* bg = cocos2d::DrawNode::create();
  bg->drawSolidRect(cocos2d::Vec2::ZERO,
                    cocos2d::Vec2(size.width, size.height), fill);
  bg->drawRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(size.width, size.height),
               cocos2d::Color4F(0.90f, 0.94f, 1.0f, 0.75f));
  button->addChild(bg, -1);

  button->addClickEventListener(
      [cb = std::move(on_click)](cocos2d::Ref* /*sender*/) {
        PlayOptionalSfx("res/audio/click.wav");
        if (cb) {
          cb();
        }
      });
  return button;
}

}  // namespace

ResultScene* ResultScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 GameSession 后，根据 session->IsCoop() 调用
  // BuildDataFromCoopSnapshot 或 BuildDataFromAdventure 并转发至 CreateWithData。
  return nullptr;
}

ResultSceneData ResultScene::BuildDataFromAdventure(
    const AdventureManager& adventure) {
  ResultSceneData data;
  data.victory = (adventure.Step() == AdventureStep::Won);
  data.is_coop = false;
  data.remaining_hp = adventure.Hero().hp;
  data.max_hp = adventure.MaxHp();
  data.final_deck_size = adventure.Hero().deck.size();
  data.seed = adventure.Seed();
  data.final_node_title = adventure.Route().CurrentNode().title;
  return data;
}

ResultSceneData ResultScene::BuildDataFromCoopSnapshot(
    const BattleSnapshot& snapshot) {
  ResultSceneData data;
  data.victory = (snapshot.phase == BattlePhase::Victory);
  data.is_coop = true;
  data.final_round = snapshot.round;
  data.seed = snapshot.seed;
  return data;
}

ResultScene* ResultScene::CreateWithData(const ResultSceneData& data,
                                         ResultSceneCallbacks callbacks) {
  auto* scene = new (std::nothrow) ResultScene();
  if (scene != nullptr && scene->InitWithData(data, std::move(callbacks))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool ResultScene::InitWithData(const ResultSceneData& data,
                               ResultSceneCallbacks callbacks) {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  data_ = data;
  callbacks_ = std::move(callbacks);

  const auto visible_size = cocos2d::Director::getInstance()->getVisibleSize();
  const auto origin = cocos2d::Director::getInstance()->getVisibleOrigin();
  const float center_x = origin.x + visible_size.width * 0.5f;
  const float center_y = origin.y + visible_size.height * 0.5f;

  // 背景与中央结算卡片
  auto* draw = cocos2d::DrawNode::create();
  draw->drawSolidRect(
      origin,
      cocos2d::Vec2(origin.x + visible_size.width,
                    origin.y + visible_size.height),
      cocos2d::Color4F(0.06f, 0.09f, 0.15f, 1.0f));

  constexpr float kPanelWidth = 640.0f;
  constexpr float kPanelHeight = 380.0f;
  const cocos2d::Vec2 panel_origin(center_x - kPanelWidth * 0.5f,
                                   center_y - kPanelHeight * 0.5f + 16.0f);
  const cocos2d::Vec2 panel_top_right(panel_origin.x + kPanelWidth,
                                      panel_origin.y + kPanelHeight);

  const cocos2d::Color4F accent =
      data_.victory ? cocos2d::Color4F(0.08f, 0.64f, 0.42f, 1.0f)
                    : cocos2d::Color4F(0.76f, 0.18f, 0.24f, 1.0f);

  draw->drawSolidRect(panel_origin, panel_top_right,
                      cocos2d::Color4F(0.11f, 0.15f, 0.23f, 0.96f));
  draw->drawSolidRect(
      cocos2d::Vec2(panel_origin.x, panel_top_right.y - 74.0f), panel_top_right,
      accent);
  draw->drawRect(panel_origin, panel_top_right, accent);
  addChild(draw, 0);

  auto* banner = cocos2d::Label::createWithSystemFont(
      data_.victory ? "VICTORY" : "DEFEAT", "Microsoft YaHei", 34);
  banner->setPosition(cocos2d::Vec2(center_x, panel_top_right.y - 37.0f));
  banner->setTextColor(cocos2d::Color4B::WHITE);
  addChild(banner, 2);

  std::ostringstream summary;
  if (data_.is_coop) {
    summary << "Mode: LAN Cooperative Battle\n"
            << "Final Round: " << data_.final_round << "\n";
  } else {
    summary << "Mode: Solo Adventure (Chapter 1: Fog Harbor)\n"
            << "Final Node: "
            << (data_.final_node_title.empty() ? "Fog Harbor"
                                               : data_.final_node_title)
            << "\n"
            << "Remaining HP: " << data_.remaining_hp << " / " << data_.max_hp
            << "   |   Permanent Deck: " << data_.final_deck_size << " Cards\n";
  }
  summary << "Replay Seed: #" << data_.seed;

  auto* summary_label = cocos2d::Label::createWithSystemFont(
      summary.str(), "Microsoft YaHei", 19,
      cocos2d::Size(kPanelWidth - 64.0f, 180.0f),
      cocos2d::TextHAlignment::CENTER, cocos2d::TextVAlignment::CENTER);
  summary_label->setPosition(cocos2d::Vec2(center_x, center_y + 18.0f));
  summary_label->setTextColor(cocos2d::Color4B(226, 232, 240, 255));
  addChild(summary_label, 2);

  auto* restart_btn = CreateResultButton(
      "Play Again", cocos2d::Size(200.0f, 48.0f),
      cocos2d::Color4F(0.16f, 0.44f, 0.78f, 0.96f), callbacks_.on_restart);
  restart_btn->setPosition(
      cocos2d::Vec2(center_x - 124.0f, panel_origin.y + 54.0f));
  addChild(restart_btn, 2);

  auto* menu_btn = CreateResultButton(
      "Main Menu", cocos2d::Size(200.0f, 48.0f),
      cocos2d::Color4F(0.32f, 0.36f, 0.46f, 0.96f), callbacks_.on_return_menu);
  menu_btn->setPosition(
      cocos2d::Vec2(center_x + 124.0f, panel_origin.y + 54.0f));
  addChild(menu_btn, 2);

  // 胜利时播放音效与烟花粒子反馈
  if (data_.victory) {
    PlayOptionalSfx("res/audio/victory.wav");
    if (auto* sparks = cocos2d::ParticleFireworks::create()) {
      sparks->setPosition(
          cocos2d::Vec2(center_x, origin.y + visible_size.height * 0.68f));
      sparks->setDuration(0.45f);
      sparks->setAutoRemoveOnFinish(true);
      addChild(sparks, 4);
    }
  }
  return true;
}
