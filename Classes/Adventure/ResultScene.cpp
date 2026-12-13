#include "Adventure/ResultScene.h"

#include <sstream>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "UI/UIHelper.h"

namespace {

constexpr const char* kVictorySfxPath = "ui/confirm/accept.ogg";

}  // namespace

ResultScene* ResultScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 Classes/GameSession.h 后，根据 session->IsCoop() 调用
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

  auto* banner = ui_helper::CreateLabel(
      data_.victory ? "冒险胜利" : "战斗失败", 34.0f, cocos2d::Color4B::WHITE);
  banner->setPosition(cocos2d::Vec2(center_x, panel_top_right.y - 37.0f));
  addChild(banner, 2);

  std::ostringstream summary;
  if (data_.is_coop) {
    summary << "模式：双人局域网合作战斗\n"
            << "结束回合：第 " << data_.final_round << " 回合\n";
  } else {
    summary << "模式：单机冒险（第 1 章《雾港》）\n"
            << "最终到达："
            << (data_.final_node_title.empty() ? "雾港码头"
                                               : data_.final_node_title)
            << "\n"
            << "剩余生命：" << data_.remaining_hp << " / " << data_.max_hp
            << "   |   最终牌组：" << data_.final_deck_size << " 张\n";
  }
  summary << "本局复盘种子：#" << data_.seed;

  auto* summary_label = ui_helper::CreateLabel(
      summary.str(), 19.0f, cocos2d::Color4B(226, 232, 240, 255));
  summary_label->setDimensions(kPanelWidth - 64.0f, 180.0f);
  summary_label->setPosition(cocos2d::Vec2(center_x, center_y + 18.0f));
  addChild(summary_label, 2);

  auto* restart_btn = ui_helper::CreateButton(
      "再来一局", cocos2d::Size(200.0f, 48.0f), [this]() {
        if (callbacks_.on_restart) {
          callbacks_.on_restart();
        }
      });
  restart_btn->setPosition(
      cocos2d::Vec2(center_x - 124.0f, panel_origin.y + 54.0f));
  addChild(restart_btn, 2);

  auto* menu_btn = ui_helper::CreateButton(
      "返回主菜单", cocos2d::Size(200.0f, 48.0f), [this]() {
        if (callbacks_.on_return_menu) {
          callbacks_.on_return_menu();
        }
      });
  menu_btn->setPosition(
      cocos2d::Vec2(center_x + 124.0f, panel_origin.y + 54.0f));
  addChild(menu_btn, 2);

  // 胜利时统一调用全队公共音效与胜利粒子特效
  if (data_.victory) {
    ui_helper::PlaySfx(kVictorySfxPath);
    ui_helper::SpawnVictoryParticles(
        this, cocos2d::Vec2(center_x, origin.y + visible_size.height * 0.68f));
  }
  return true;
}
