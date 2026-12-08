#include "Adventure/MapScene.h"

#include <array>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "Cards/Character.h"
#include "audio/include/AudioEngine.h"
#include "ui/CocosGUI.h"

namespace {

constexpr float kHeaderHeight = 76.0f;
constexpr float kNodeCardWidth = 152.0f;
constexpr float kNodeCardHeight = 76.0f;
constexpr int kOpenPulseTag = 401;

const char* NodeTypeTag(NodeType type) {
  switch (type) {
    case NodeType::Start:
      return "[START]";
    case NodeType::Battle:
      return "[BATTLE]";
    case NodeType::Camp:
      return "[CAMP]";
    case NodeType::Boss:
      return "[BOSS]";
  }
  return "[NODE]";
}

cocos2d::Color4F NodeAccentByType(NodeType type) {
  switch (type) {
    case NodeType::Start:
      return cocos2d::Color4F(0.38f, 0.48f, 0.62f, 1.0f);
    case NodeType::Battle:
      return cocos2d::Color4F(0.24f, 0.50f, 0.88f, 1.0f);
    case NodeType::Camp:
      return cocos2d::Color4F(0.08f, 0.72f, 0.48f, 1.0f);
    case NodeType::Boss:
      return cocos2d::Color4F(0.86f, 0.16f, 0.30f, 1.0f);
  }
  return cocos2d::Color4F(0.45f, 0.50f, 0.58f, 1.0f);
}

void PlayOptionalClickSfx() {
  static const char* kClickSfx = "res/audio/click.wav";
  if (cocos2d::FileUtils::getInstance()->isFileExist(kClickSfx)) {
    cocos2d::AudioEngine::play2d(kClickSfx, false, 0.55f);
  }
}

cocos2d::ui::Button* CreateHeaderButton(const std::string& title,
                                        const cocos2d::Size& size,
                                        const cocos2d::Color4F& fill,
                                        std::function<void()> on_click) {
  auto* button = cocos2d::ui::Button::create();
  button->ignoreContentAdaptWithSize(false);
  button->setContentSize(size);
  button->setTitleText(title);
  button->setTitleFontName("Microsoft YaHei");
  button->setTitleFontSize(16.0f);
  button->setTitleColor(cocos2d::Color3B::WHITE);

  auto* bg = cocos2d::DrawNode::create();
  bg->drawSolidRect(cocos2d::Vec2::ZERO,
                    cocos2d::Vec2(size.width, size.height), fill);
  bg->drawRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(size.width, size.height),
               cocos2d::Color4F(0.85f, 0.90f, 0.98f, 0.65f));
  button->addChild(bg, -1);

  button->addClickEventListener(
      [cb = std::move(on_click)](cocos2d::Ref* /*sender*/) {
        PlayOptionalClickSfx();
        if (cb) {
          cb();
        }
      });
  return button;
}

}  // namespace

MapScene* MapScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 GameSession 与成员二合入 UIHelper 后，在此处调用
  // BuildDataFromAdventure(*session->Adventure()) 并转发至 CreateWithData。
  return nullptr;
}

MapSceneData MapScene::BuildDataFromAdventure(
    const AdventureManager& adventure) {
  MapSceneData data;
  data.route = &adventure.Route();
  data.hp = adventure.Hero().hp;
  data.max_hp = adventure.MaxHp();
  data.deck_size = adventure.Hero().deck.size();
  data.relic_count = adventure.Hero().relics.size();
  data.seed = adventure.Seed();
  try {
    const auto role = Character::Create(adventure.Hero().character_id);
    if (role && role->Name() != nullptr) {
      data.hero_name = role->Name();
    }
  } catch (const std::invalid_argument&) {
    data.hero_name = "Adventurer";
  }
  return data;
}

MapScene* MapScene::CreateWithData(const MapSceneData& data,
                                   MapSceneCallbacks callbacks) {
  auto* scene = new (std::nothrow) MapScene();
  if (scene != nullptr && scene->InitWithData(data, std::move(callbacks))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool MapScene::InitWithData(const MapSceneData& data,
                            MapSceneCallbacks callbacks) {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  data_ = data;
  callbacks_ = std::move(callbacks);

  const auto visible_size = cocos2d::Director::getInstance()->getVisibleSize();
  const auto origin = cocos2d::Director::getInstance()->getVisibleOrigin();

  // 深雾港底色背景
  auto* backdrop = cocos2d::DrawNode::create();
  backdrop->drawSolidRect(
      origin,
      cocos2d::Vec2(origin.x + visible_size.width,
                    origin.y + visible_size.height),
      cocos2d::Color4F(0.06f, 0.09f, 0.16f, 1.0f));
  addChild(backdrop, 0);

  BuildHeaderBar(visible_size, origin);
  BuildMapBoard(visible_size, origin);
  BuildLegendBar(visible_size, origin);
  return true;
}

void MapScene::BuildHeaderBar(const cocos2d::Size& visible_size,
                              const cocos2d::Vec2& origin) {
  const float bar_bottom = origin.y + visible_size.height - kHeaderHeight;
  const float bar_top = origin.y + visible_size.height;

  auto* bar_draw = cocos2d::DrawNode::create();
  bar_draw->drawSolidRect(cocos2d::Vec2(origin.x, bar_bottom),
                          cocos2d::Vec2(origin.x + visible_size.width, bar_top),
                          cocos2d::Color4F(0.09f, 0.14f, 0.24f, 0.96f));
  bar_draw->drawLine(cocos2d::Vec2(origin.x, bar_bottom),
                     cocos2d::Vec2(origin.x + visible_size.width, bar_bottom),
                     cocos2d::Color4F(0.24f, 0.36f, 0.56f, 0.9f));
  addChild(bar_draw, 1);

  std::string current_title = "Fog Harbor";
  if (data_.route != nullptr) {
    current_title = data_.route->CurrentNode().title;
  }
  auto* title_label = cocos2d::Label::createWithSystemFont(
      "Chapter 1: Fog Harbor  |  Location: " + current_title,
      "Microsoft YaHei", 21);
  title_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  title_label->setPosition(cocos2d::Vec2(origin.x + 24.0f, bar_top - 26.0f));
  title_label->setTextColor(cocos2d::Color4B::WHITE);
  addChild(title_label, 2);

  std::ostringstream stats;
  stats << (data_.hero_name.empty() ? "Adventurer" : data_.hero_name)
        << "   |   HP " << data_.hp << "/" << data_.max_hp << "   |   Deck "
        << data_.deck_size << "   |   Relics " << data_.relic_count
        << "   |   Seed #" << data_.seed;
  auto* stats_label =
      cocos2d::Label::createWithSystemFont(stats.str(), "Microsoft YaHei", 15);
  stats_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  stats_label->setPosition(cocos2d::Vec2(origin.x + 24.0f, bar_bottom + 20.0f));
  stats_label->setTextColor(cocos2d::Color4B(186, 230, 253, 255));
  addChild(stats_label, 2);

  auto* restart_btn = CreateHeaderButton(
      "Restart", cocos2d::Size(112.0f, 38.0f),
      cocos2d::Color4F(0.18f, 0.36f, 0.62f, 0.95f), callbacks_.on_restart);
  restart_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width - 208.0f,
                    bar_bottom + kHeaderHeight * 0.5f));
  addChild(restart_btn, 2);

  auto* menu_btn = CreateHeaderButton(
      "Main Menu", cocos2d::Size(124.0f, 38.0f),
      cocos2d::Color4F(0.45f, 0.22f, 0.26f, 0.95f), callbacks_.on_return_menu);
  menu_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width - 78.0f,
                    bar_bottom + kHeaderHeight * 0.5f));
  addChild(menu_btn, 2);
}

void MapScene::BuildMapBoard(const cocos2d::Size& visible_size,
                             const cocos2d::Vec2& origin) {
  if (data_.route == nullptr) {
    auto* empty_label = cocos2d::Label::createWithSystemFont(
        "Adventure route not initialized.", "Microsoft YaHei", 20);
    empty_label->setPosition(
        cocos2d::Vec2(origin.x + visible_size.width * 0.5f,
                      origin.y + visible_size.height * 0.5f));
    addChild(empty_label, 2);
    return;
  }

  const float board_left = origin.x + 48.0f;
  const float board_width = visible_size.width - 96.0f;
  const float board_center_y = origin.y + visible_size.height * 0.48f;
  const float branch_offset_y = 148.0f;

  // 第 1 章 8 节点归一化横纵坐标（与设计文档第 1.5 节路线图一一对应）
  const std::array<cocos2d::Vec2, 8> positions = {
      cocos2d::Vec2(board_left + board_width * 0.08f, board_center_y),
      cocos2d::Vec2(board_left + board_width * 0.25f,
                    board_center_y + branch_offset_y),
      cocos2d::Vec2(board_left + board_width * 0.25f,
                    board_center_y - branch_offset_y),
      cocos2d::Vec2(board_left + board_width * 0.42f, board_center_y),
      cocos2d::Vec2(board_left + board_width * 0.58f, board_center_y),
      cocos2d::Vec2(board_left + board_width * 0.75f,
                    board_center_y + branch_offset_y),
      cocos2d::Vec2(board_left + board_width * 0.75f,
                    board_center_y - branch_offset_y),
      cocos2d::Vec2(board_left + board_width * 0.92f, board_center_y),
  };

  const auto& nodes = data_.route->AllNodes();
  const NodeId current_id = data_.route->CurrentNode().id;

  // 先绘路线边，再绘节点卡片确保层次清晰
  auto* edges_draw = cocos2d::DrawNode::create();
  addChild(edges_draw, 1);

  for (const auto& node : nodes) {
    const auto src_idx = static_cast<std::size_t>(node.id);
    if (src_idx >= positions.size()) {
      continue;
    }
    for (NodeId next_id : node.next_nodes) {
      const auto dst_idx = static_cast<std::size_t>(next_id);
      if (dst_idx >= positions.size()) {
        continue;
      }
      const bool active_edge =
          (node.id == current_id && data_.route->CanEnter(next_id));
      const cocos2d::Color4F edge_color =
          active_edge ? cocos2d::Color4F(0.25f, 0.88f, 0.52f, 0.95f)
                      : cocos2d::Color4F(0.32f, 0.40f, 0.52f, 0.65f);
      edges_draw->drawSegment(positions[src_idx], positions[dst_idx],
                              active_edge ? 3.5f : 2.0f, edge_color);
    }
  }

  for (const auto& node : nodes) {
    const auto idx = static_cast<std::size_t>(node.id);
    if (idx >= positions.size()) {
      continue;
    }
    const bool is_current = (node.id == current_id);
    const bool is_open = data_.route->CanEnter(node.id);

    auto* holder = cocos2d::Node::create();
    holder->setContentSize(cocos2d::Size(kNodeCardWidth, kNodeCardHeight));
    holder->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
    holder->setPosition(positions[idx]);
    addChild(holder, 2);

    auto* card_draw = cocos2d::DrawNode::create();
    cocos2d::Color4F fill(0.13f, 0.17f, 0.25f, 0.90f);
    cocos2d::Color4F border(0.36f, 0.42f, 0.52f, 0.85f);
    if (is_current) {
      fill = cocos2d::Color4F(0.26f, 0.22f, 0.08f, 0.96f);
      border = cocos2d::Color4F(0.98f, 0.80f, 0.20f, 1.0f);
    } else if (is_open) {
      fill = cocos2d::Color4F(0.08f, 0.24f, 0.18f, 0.96f);
      border = cocos2d::Color4F(0.24f, 0.88f, 0.52f, 1.0f);
    }

    card_draw->drawSolidRect(
        cocos2d::Vec2::ZERO,
        cocos2d::Vec2(kNodeCardWidth, kNodeCardHeight), fill);
    card_draw->drawSolidRect(
        cocos2d::Vec2(0.0f, kNodeCardHeight - 22.0f),
        cocos2d::Vec2(kNodeCardWidth, kNodeCardHeight),
        NodeAccentByType(node.type));
    card_draw->drawRect(cocos2d::Vec2::ZERO,
                        cocos2d::Vec2(kNodeCardWidth, kNodeCardHeight), border);
    if (is_current || is_open) {
      card_draw->drawRect(
          cocos2d::Vec2(2.5f, 2.5f),
          cocos2d::Vec2(kNodeCardWidth - 2.5f, kNodeCardHeight - 2.5f), border);
    }
    holder->addChild(card_draw, 0);

    std::string header_text =
        std::to_string(node.id) + " " + NodeTypeTag(node.type);
    if (is_current) {
      header_text += " *";
    }
    auto* tag_label = cocos2d::Label::createWithSystemFont(
        header_text, "Microsoft YaHei", 12);
    tag_label->setPosition(
        cocos2d::Vec2(kNodeCardWidth * 0.5f, kNodeCardHeight - 11.0f));
    tag_label->setTextColor(cocos2d::Color4B::WHITE);
    holder->addChild(tag_label, 1);

    auto* name_label = cocos2d::Label::createWithSystemFont(
        node.title, "Microsoft YaHei", 15);
    name_label->setPosition(cocos2d::Vec2(kNodeCardWidth * 0.5f, 34.0f));
    name_label->setTextColor(is_open || is_current
                                 ? cocos2d::Color4B::WHITE
                                 : cocos2d::Color4B(148, 163, 184, 255));
    holder->addChild(name_label, 1);

    const std::string sub =
        is_current ? "Current Location" : (is_open ? "Click to Enter" : "");
    if (!sub.empty()) {
      auto* sub_label =
          cocos2d::Label::createWithSystemFont(sub, "Microsoft YaHei", 11);
      sub_label->setPosition(cocos2d::Vec2(kNodeCardWidth * 0.5f, 13.0f));
      sub_label->setTextColor(is_current ? cocos2d::Color4B(253, 224, 71, 255)
                                         : cocos2d::Color4B(74, 222, 128, 255));
      holder->addChild(sub_label, 1);
    }

    auto* btn = cocos2d::ui::Button::create();
    btn->ignoreContentAdaptWithSize(false);
    btn->setContentSize(cocos2d::Size(kNodeCardWidth, kNodeCardHeight));
    btn->setPosition(
        cocos2d::Vec2(kNodeCardWidth * 0.5f, kNodeCardHeight * 0.5f));
    btn->setTouchEnabled(is_open);
    btn->setEnabled(is_open);
    holder->addChild(btn, 2);

    if (is_open) {
      auto* breathe = cocos2d::RepeatForever::create(cocos2d::Sequence::create(
          cocos2d::ScaleTo::create(0.65f, 1.065f),
          cocos2d::ScaleTo::create(0.65f, 1.0f), nullptr));
      breathe->setTag(kOpenPulseTag);
      holder->runAction(breathe);

      const NodeId target_id = node.id;
      btn->addClickEventListener([this, target_id](cocos2d::Ref* /*sender*/) {
        PlayOptionalClickSfx();
        if (callbacks_.on_enter_node) {
          callbacks_.on_enter_node(target_id);
        }
      });
    }
  }
}

void MapScene::BuildLegendBar(const cocos2d::Size& visible_size,
                              const cocos2d::Vec2& origin) {
  auto* legend = cocos2d::Label::createWithSystemFont(
      "Yellow Border: Current Position   |   Green Pulsing: Reachable Next "
      "Node   |   Gray: Locked   |   Camp: Heal +12 or Claim Relic",
      "Microsoft YaHei", 14);
  legend->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width * 0.5f, origin.y + 30.0f));
  legend->setTextColor(cocos2d::Color4B(148, 163, 184, 255));
  addChild(legend, 2);
}
