#include "Adventure/RewardScene.h"

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "Cards/CardFactory.h"
#include "Cards/Relic.h"
#include "UI/UIHelper.h"
#include "ui/CocosGUI.h"

namespace {

constexpr const char* kCardPickSfxPath = "ui/button/click.ogg";

cocos2d::Color4F CardAccentColor(CardType type) {
  switch (type) {
    case CardType::Attack:
      return cocos2d::Color4F(0.78f, 0.22f, 0.26f, 1.0f);
    case CardType::Skill:
      return cocos2d::Color4F(0.18f, 0.48f, 0.82f, 1.0f);
    case CardType::Power:
      return cocos2d::Color4F(0.62f, 0.30f, 0.80f, 1.0f);
  }
  return cocos2d::Color4F(0.35f, 0.42f, 0.52f, 1.0f);
}

}  // namespace

RewardScene* RewardScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 Classes/GameSession.h 后，在此处调用
  // BuildDataFromAdventure(*session->Adventure()) 并转发至 CreateWithData。
  return nullptr;
}

RewardSceneData RewardScene::BuildDataFromAdventure(
    const AdventureManager& adventure) {
  RewardSceneData data;
  data.mode = (adventure.Step() == AdventureStep::Camp)
                  ? RewardSceneMode::CampRest
                  : RewardSceneMode::CardReward;
  data.hp = adventure.Hero().hp;
  data.max_hp = adventure.MaxHp();
  data.camp_heal_amount = 12;

  for (CardId card_id : adventure.CurrentRewardOffers()) {
    if (!card_factory::Exists(card_id)) {
      continue;
    }
    const auto card = card_factory::Create(card_id);
    if (!card) {
      continue;
    }
    const auto& info = card->Info();
    data.card_offers.push_back(
        {info.id, info.name, info.cost, info.type, info.description});
  }

  for (RelicId relic_id : adventure.AvailableCampRelics()) {
    try {
      const auto relic = Relic::Create(relic_id);
      if (relic) {
        data.relic_offers.push_back(
            {relic->Id(), relic->Name(), relic->Description()});
      }
    } catch (const std::invalid_argument&) {
      // 忽略未注册的遗物编号，保证界面渲染安全降级。
    }
  }
  return data;
}

RewardScene* RewardScene::CreateWithData(const RewardSceneData& data,
                                         RewardSceneCallbacks callbacks) {
  auto* scene = new (std::nothrow) RewardScene();
  if (scene != nullptr && scene->InitWithData(data, std::move(callbacks))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool RewardScene::InitWithData(const RewardSceneData& data,
                               RewardSceneCallbacks callbacks) {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  data_ = data;
  callbacks_ = std::move(callbacks);

  const auto visible_size = cocos2d::Director::getInstance()->getVisibleSize();
  const auto origin = cocos2d::Director::getInstance()->getVisibleOrigin();

  auto* bg = cocos2d::DrawNode::create();
  bg->drawSolidRect(
      origin,
      cocos2d::Vec2(origin.x + visible_size.width,
                    origin.y + visible_size.height),
      cocos2d::Color4F(0.07f, 0.10f, 0.17f, 1.0f));
  addChild(bg, 0);

  if (data_.mode == RewardSceneMode::CampRest) {
    BuildCampRestView(visible_size, origin);
  } else {
    BuildCardRewardView(visible_size, origin);
  }

  auto* menu_btn = ui_helper::CreateButton(
      "返回菜单", cocos2d::Size(136.0f, 42.0f), [this]() {
        ui_helper::ShowConfirmDialog(
            this, "返回主菜单",
            "确定要离开当前结算并返回主菜单吗？", [this]() {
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

void RewardScene::BuildCardRewardView(const cocos2d::Size& visible_size,
                                      const cocos2d::Vec2& origin) {
  auto* title = ui_helper::CreateLabel(
      "战斗胜利！请选择 1 张卡牌加入永久牌组", 26.0f,
      cocos2d::Color4B(253, 224, 71, 255));
  title->setPosition(cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                                   origin.y + visible_size.height - 86.0f));
  addChild(title, 2);

  std::ostringstream hp_stream;
  hp_stream << "当前剩余生命：" << data_.hp << " / " << data_.max_hp;
  auto* hp_label = ui_helper::CreateLabel(
      hp_stream.str(), 16.0f, cocos2d::Color4B(186, 230, 253, 255));
  hp_label->setPosition(cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                                      origin.y + visible_size.height - 124.0f));
  addChild(hp_label, 2);

  constexpr float kCardWidth = 264.0f;
  constexpr float kCardHeight = 330.0f;
  constexpr float kGap = 44.0f;
  const std::size_t count = data_.card_offers.size();
  const float total_width =
      static_cast<float>(count) * kCardWidth +
      static_cast<float>(count > 0 ? count - 1 : 0) * kGap;
  const float start_x =
      origin.x + (visible_size.width - total_width) * 0.5f + kCardWidth * 0.5f;
  const float card_y = origin.y + visible_size.height * 0.48f;

  // 注：待成员二合入 Cards/CardView.h/.cpp 后，可按新版冻结契约直接替换为
  // CardView::Create(offer.id, false, [this](CardId id){ ... }) 以统一全队卡面。
  for (std::size_t i = 0; i < count; ++i) {
    const auto& offer = data_.card_offers[i];
    const float cx = start_x + static_cast<float>(i) * (kCardWidth + kGap);

    auto* card_node = cocos2d::Node::create();
    card_node->setContentSize(cocos2d::Size(kCardWidth, kCardHeight));
    card_node->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    card_node->setPosition(cocos2d::Vec2(cx, card_y));
    addChild(card_node, 2);

    const auto accent = CardAccentColor(offer.type);
    auto* draw = cocos2d::DrawNode::create();
    draw->drawSolidRect(cocos2d::Vec2::ZERO,
                        cocos2d::Vec2(kCardWidth, kCardHeight),
                        cocos2d::Color4F(0.12f, 0.16f, 0.25f, 0.96f));
    draw->drawSolidRect(cocos2d::Vec2(0.0f, kCardHeight - 54.0f),
                        cocos2d::Vec2(kCardWidth, kCardHeight), accent);
    draw->drawRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(kCardWidth, kCardHeight),
                   cocos2d::Color4F(0.82f, 0.88f, 0.96f, 0.85f));
    draw->drawSolidCircle(cocos2d::Vec2(28.0f, kCardHeight - 27.0f), 18.0f,
                          0.0f, 24,
                          cocos2d::Color4F(0.95f, 0.72f, 0.16f, 1.0f));
    card_node->addChild(draw, 0);

    auto* cost_label = ui_helper::CreateLabel(
        std::to_string(offer.cost), 18.0f, cocos2d::Color4B(15, 23, 42, 255));
    cost_label->setPosition(cocos2d::Vec2(28.0f, kCardHeight - 27.0f));
    card_node->addChild(cost_label, 1);

    auto* name_label =
        ui_helper::CreateLabel(offer.name, 19.0f, cocos2d::Color4B::WHITE);
    name_label->setPosition(
        cocos2d::Vec2(kCardWidth * 0.5f + 14.0f, kCardHeight - 27.0f));
    card_node->addChild(name_label, 1);

    const std::string art_path =
        "res/cards/" + std::to_string(offer.id) + ".png";
    if (cocos2d::FileUtils::getInstance()->isFileExist(art_path)) {
      if (auto* sprite = cocos2d::Sprite::create(art_path)) {
        const auto s = sprite->getContentSize();
        const float max_side = std::max(s.width, s.height);
        if (max_side > 0.0f) {
          sprite->setScale(92.0f / max_side);
        }
        sprite->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 206.0f));
        card_node->addChild(sprite, 1);
      }
    } else {
      auto* emblem = cocos2d::DrawNode::create();
      emblem->drawSolidCircle(cocos2d::Vec2(kCardWidth * 0.5f, 206.0f), 36.0f,
                              0.0f, 28, accent);
      card_node->addChild(emblem, 1);
    }

    auto* desc_label = ui_helper::CreateLabel(
        offer.description, 15.0f, cocos2d::Color4B(226, 232, 240, 255));
    desc_label->setDimensions(kCardWidth - 32.0f, 110.0f);
    desc_label->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 102.0f));
    card_node->addChild(desc_label, 1);

    auto* pick_hint = ui_helper::CreateLabel(
        "点击加入永久牌组", 13.0f, cocos2d::Color4B(74, 222, 128, 255));
    pick_hint->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 24.0f));
    card_node->addChild(pick_hint, 1);

    auto* btn = cocos2d::ui::Button::create();
    btn->ignoreContentAdaptWithSize(false);
    btn->setContentSize(cocos2d::Size(kCardWidth, kCardHeight));
    btn->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, kCardHeight * 0.5f));
    const CardId chosen_id = offer.id;
    btn->addClickEventListener([this, chosen_id](cocos2d::Ref* /*sender*/) {
      ui_helper::PlaySfx(kCardPickSfxPath);
      if (callbacks_.on_pick_card) {
        callbacks_.on_pick_card(chosen_id);
      }
    });
    card_node->addChild(btn, 2);
  }

  auto* skip_btn = ui_helper::CreateButton(
      "跳过本次选牌", cocos2d::Size(220.0f, 48.0f), [this]() {
        if (callbacks_.on_skip_card) {
          callbacks_.on_skip_card();
        }
      });
  skip_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width * 0.5f, origin.y + 72.0f));
  addChild(skip_btn, 2);
}

void RewardScene::BuildCampRestView(const cocos2d::Size& visible_size,
                                    const cocos2d::Vec2& origin) {
  auto* title = ui_helper::CreateLabel(
      "灯塔营地  |  请选择 1 项休整行动", 26.0f,
      cocos2d::Color4B(52, 211, 153, 255));
  title->setPosition(cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                                   origin.y + visible_size.height - 90.0f));
  addChild(title, 2);

  std::ostringstream hp_stream;
  hp_stream << "当前生命：" << data_.hp << " / " << data_.max_hp;
  auto* hp_label = ui_helper::CreateLabel(
      hp_stream.str(), 17.0f, cocos2d::Color4B(226, 232, 240, 255));
  hp_label->setPosition(cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                                      origin.y + visible_size.height - 130.0f));
  addChild(hp_label, 2);

  // 选项 1：营地回血
  std::ostringstream heal_title;
  heal_title << "休整回血（回复 +" << data_.camp_heal_amount << " HP）";
  auto* heal_btn = ui_helper::CreateButton(
      heal_title.str(), cocos2d::Size(380.0f, 76.0f), [this]() {
        if (callbacks_.on_camp_heal) {
          callbacks_.on_camp_heal();
        }
      });
  heal_btn->setPosition(cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                                      origin.y + visible_size.height * 0.62f));
  addChild(heal_btn, 2);

  // 选项 2：领取未拥有的营地遗物
  const float base_y = origin.y + visible_size.height * 0.42f;
  if (data_.relic_offers.empty()) {
    auto* empty_tip = ui_helper::CreateLabel(
        "已持有全部营地遗物，请选择上方休整回血", 16.0f,
        cocos2d::Color4B(148, 163, 184, 255));
    empty_tip->setPosition(
        cocos2d::Vec2(origin.x + visible_size.width * 0.5f, base_y));
    addChild(empty_tip, 2);
    return;
  }

  for (std::size_t i = 0; i < data_.relic_offers.size(); ++i) {
    const auto& relic = data_.relic_offers[i];
    const RelicId chosen_relic = relic.id;
    const std::string label =
        "领取遗物：" + relic.name + "  —  " + relic.description;
    auto* relic_btn = ui_helper::CreateButton(
        label, cocos2d::Size(720.0f, 72.0f), [this, chosen_relic]() {
          if (callbacks_.on_camp_relic) {
            callbacks_.on_camp_relic(chosen_relic);
          }
        });
    relic_btn->setPosition(
        cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                      base_y - static_cast<float>(i) * 96.0f));
    addChild(relic_btn, 2);
  }
}
