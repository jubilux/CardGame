#include "Adventure/EventScene.h"

#include <algorithm>
#include <sstream>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "UI/UIHelper.h"

EventScene* EventScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 Classes/GameSession.h 后接入会话转发。
  return nullptr;
}

EventSceneData EventScene::BuildDataFromAdventure(
    const AdventureManager& adventure) {
  EventSceneData data;
  if (adventure.CurrentEvent().has_value()) {
    data.event = *adventure.CurrentEvent();
  }
  data.hp = adventure.Hero().hp;
  data.max_hp = adventure.MaxHp();
  data.deck_size = adventure.Hero().deck.size();
  data.relic_count = adventure.Hero().relics.size();
  return data;
}

EventScene* EventScene::CreateWithData(const EventSceneData& data,
                                       EventSceneCallbacks callbacks) {
  auto* scene = new (std::nothrow) EventScene();
  if (scene != nullptr && scene->InitWithData(data, std::move(callbacks))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool EventScene::InitWithData(const EventSceneData& data,
                              EventSceneCallbacks callbacks) {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  data_ = data;
  callbacks_ = std::move(callbacks);

  const auto visible_size = cocos2d::Director::getInstance()->getVisibleSize();
  const auto origin = cocos2d::Director::getInstance()->getVisibleOrigin();
  const float cx = origin.x + visible_size.width * 0.5f;
  const float cy = origin.y + visible_size.height * 0.5f;

  // 背景底图（复用营地雾港场景）+ 暗色遮罩保证文字清晰。
  if (cocos2d::FileUtils::getInstance()->isFileExist(
          "res/backgrounds/camp.png")) {
    if (auto* bg = cocos2d::Sprite::create("res/backgrounds/camp.png")) {
      const auto sz = bg->getContentSize();
      if (sz.width > 0.0f && sz.height > 0.0f) {
        bg->setScale(std::max(visible_size.width / sz.width,
                              visible_size.height / sz.height));
      }
      bg->setPosition(cocos2d::Vec2(cx, cy));
      addChild(bg, 0);
    }
  }
  auto* overlay = cocos2d::DrawNode::create();
  overlay->drawSolidRect(
      origin,
      cocos2d::Vec2(origin.x + visible_size.width,
                    origin.y + visible_size.height),
      cocos2d::Color4F(0.03f, 0.05f, 0.09f, 0.78f));

  // 中央事件卷轴面板
  constexpr float kPanelW = 840.0f;
  constexpr float kPanelH = 540.0f;
  const cocos2d::Vec2 p0(cx - kPanelW * 0.5f, cy - kPanelH * 0.5f - 8.0f);
  const cocos2d::Vec2 p1(p0.x + kPanelW, p0.y + kPanelH);
  overlay->drawSolidRect(p0, p1, cocos2d::Color4F(0.07f, 0.10f, 0.16f, 0.94f));
  overlay->drawRect(p0, p1, cocos2d::Color4F(0.68f, 0.54f, 0.90f, 0.92f));
  overlay->drawSegment(cocos2d::Vec2(p0.x + 36.0f, p1.y - 84.0f),
                       cocos2d::Vec2(p1.x - 36.0f, p1.y - 84.0f), 1.2f,
                       cocos2d::Color4F(0.68f, 0.54f, 0.90f, 0.55f));
  addChild(overlay, 1);

  auto* title = ui_helper::CreateLabel(
      "随机奇遇 · " + (data_.event.title.empty() ? "迷雾秘境" : data_.event.title),
      28.0f, cocos2d::Color4B(236, 212, 255, 255));
  title->setPosition(cocos2d::Vec2(cx, p1.y - 44.0f));
  addChild(title, 2);

  std::ostringstream stats;
  stats << "生命 " << data_.hp << "/" << data_.max_hp << "   |   牌组 "
        << data_.deck_size << " 张   |   遗物 " << data_.relic_count << " 件";
  auto* stats_label = ui_helper::CreateLabel(
      stats.str(), 15.5f, cocos2d::Color4B(186, 230, 253, 255));
  stats_label->setPosition(cocos2d::Vec2(cx, p1.y - 108.0f));
  addChild(stats_label, 2);

  auto* narrative = ui_helper::CreateLabel(
      data_.event.narrative, 18.0f, cocos2d::Color4B(226, 232, 240, 255));
  narrative->setDimensions(kPanelW - 96.0f, 76.0f);
  narrative->setPosition(cocos2d::Vec2(cx, p1.y - 166.0f));
  addChild(narrative, 2);

  // 渲染事件选项按钮（禁用选项置灰，点击弹出具体不可选原因；无选项时提供安全离开入口）。
  const float first_y = p1.y - 258.0f;
  constexpr float kStepY = 98.0f;
  if (data_.event.options.empty()) {
    auto* leave_btn = ui_helper::CreateButton(
        "继续冒险", cocos2d::Size(260.0f, 56.0f), [this]() {
          if (callbacks_.on_choose_option) {
            callbacks_.on_choose_option(0);
          } else if (callbacks_.on_return_menu) {
            callbacks_.on_return_menu();
          }
        });
    leave_btn->setPosition(cocos2d::Vec2(cx, first_y - kStepY));
    addChild(leave_btn, 2);
  }
  for (std::size_t i = 0; i < data_.event.options.size(); ++i) {
    const auto& opt = data_.event.options[i];
    const float row_y = first_y - static_cast<float>(i) * kStepY;
    const std::string btn_text =
        opt.enabled ? (opt.title + "  —  " + opt.detail)
                    : (opt.title + "（不可选：" + opt.disabled_reason + "）");
    auto* btn = ui_helper::CreateButton(
        btn_text, cocos2d::Size(740.0f, 74.0f),
        [this, i, enabled = opt.enabled, reason = opt.disabled_reason]() {
          if (!enabled) {
            ui_helper::ShowToast(
                this, reason.empty() ? "当前不满足该选项条件" : reason, true);
            return;
          }
          if (callbacks_.on_choose_option) {
            callbacks_.on_choose_option(i);
          }
        });
    if (auto* lbl = btn->getTitleRenderer()) {
      const float lw = lbl->getContentSize().width;
      if (lw > 700.0f) {
        lbl->setScale(700.0f / lw);
      }
    }
    if (!opt.enabled) {
      btn->setOpacity(150);
    }
    btn->setPosition(cocos2d::Vec2(cx, row_y));
    addChild(btn, 2);
  }

  auto* menu_btn = ui_helper::CreateButton(
      "返回菜单", cocos2d::Size(136.0f, 42.0f), [this]() {
        ui_helper::ShowConfirmDialog(
            this, "返回主菜单", "确定要离开当前冒险并返回主菜单吗？", [this]() {
              if (callbacks_.on_return_menu) {
                callbacks_.on_return_menu();
              }
            });
      });
  menu_btn->setPosition(cocos2d::Vec2(origin.x + visible_size.width - 92.0f,
                                      origin.y + visible_size.height - 42.0f));
  addChild(menu_btn, 3);
  return true;
}
