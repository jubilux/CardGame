#include "Adventure/MapScene.h"

#include <array>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "Cards/Character.h"
#include "UI/UIHelper.h"
#include "ui/CocosGUI.h"

namespace {

constexpr float kHeaderHeight = 76.0f;
constexpr float kNodeCardWidth = 152.0f;
constexpr float kNodeCardHeight = 76.0f;
constexpr int kOpenPulseTag = 401;
constexpr const char* kNodeClickSfxPath = "ui/button/click.ogg";

const char* NodeTypeTag(NodeType type) {
  switch (type) {
    case NodeType::Start:
      return "[起点]";
    case NodeType::Battle:
      return "[战斗]";
    case NodeType::Camp:
      return "[营地]";
    case NodeType::Boss:
      return "[首领]";
  }
  return "[节点]";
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

}  // namespace

MapScene* MapScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 Classes/GameSession.h 后，在此处调用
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
    data.hero_name = "冒险者";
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

  std::string current_title = "雾港码头";
  if (data_.route != nullptr) {
    current_title = data_.route->CurrentNode().title;
  }
  auto* title_label = ui_helper::CreateLabel(
      "第 1 章《雾港》  |  当前位置：" + current_title, 20.0f,
      cocos2d::Color4B::WHITE);
  title_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  title_label->setPosition(cocos2d::Vec2(origin.x + 24.0f, bar_top - 25.0f));
  addChild(title_label, 2);

  std::ostringstream stats;
  stats << (data_.hero_name.empty() ? "冒险者" : data_.hero_name)
        << "   |   生命 " << data_.hp << "/" << data_.max_hp
        << "   |   牌组 " << data_.deck_size << " 张"
        << "   |   遗物 " << data_.relic_count << " 件"
        << "   |   复盘种子 #" << data_.seed;
  auto* stats_label = ui_helper::CreateLabel(
      stats.str(), 14.5f, cocos2d::Color4B(186, 230, 253, 255));
  stats_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  stats_label->setPosition(cocos2d::Vec2(origin.x + 24.0f, bar_bottom + 20.0f));
  addChild(stats_label, 2);

  auto* restart_btn = ui_helper::CreateButton(
      "重新开始", cocos2d::Size(120.0f, 40.0f), [this]() {
        ui_helper::ShowConfirmDialog(
            this, "重新开始冒险",
            "确定要放弃当前路线进度并重新开始本局冒险吗？", [this]() {
              if (callbacks_.on_restart) {
                callbacks_.on_restart();
              }
            });
      });
  restart_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width - 216.0f,
                    bar_bottom + kHeaderHeight * 0.5f));
  addChild(restart_btn, 2);

  auto* menu_btn = ui_helper::CreateButton(
      "返回菜单", cocos2d::Size(124.0f, 40.0f), [this]() {
        ui_helper::ShowConfirmDialog(
            this, "返回主菜单",
            "确定要退出当前单机冒险并返回主菜单吗？", [this]() {
              if (callbacks_.on_return_menu) {
                callbacks_.on_return_menu();
              }
            });
      });
  menu_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width - 80.0f,
                    bar_bottom + kHeaderHeight * 0.5f));
  addChild(menu_btn, 2);
}

void MapScene::BuildMapBoard(const cocos2d::Size& visible_size,
                             const cocos2d::Vec2& origin) {
  if (data_.route == nullptr) {
    auto* empty_label = ui_helper::CreateLabel(
        "冒险路线尚未初始化", 20.0f, cocos2d::Color4B::WHITE);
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
      header_text += " ★";
    }
    auto* tag_label =
        ui_helper::CreateLabel(header_text, 12.0f, cocos2d::Color4B::WHITE);
    tag_label->setPosition(
        cocos2d::Vec2(kNodeCardWidth * 0.5f, kNodeCardHeight - 11.0f));
    holder->addChild(tag_label, 1);

    auto* name_label = ui_helper::CreateLabel(
        node.title, 15.0f,
        (is_open || is_current) ? cocos2d::Color4B::WHITE
                                : cocos2d::Color4B(148, 163, 184, 255));
    name_label->setPosition(cocos2d::Vec2(kNodeCardWidth * 0.5f, 34.0f));
    holder->addChild(name_label, 1);

    const std::string sub =
        is_current ? "当前位置" : (is_open ? "点击进入" : "");
    if (!sub.empty()) {
      auto* sub_label = ui_helper::CreateLabel(
          sub, 11.0f,
          is_current ? cocos2d::Color4B(253, 224, 71, 255)
                     : cocos2d::Color4B(74, 222, 128, 255));
      sub_label->setPosition(cocos2d::Vec2(kNodeCardWidth * 0.5f, 13.0f));
      holder->addChild(sub_label, 1);
    }

    auto* btn = cocos2d::ui::Button::create();
    btn->ignoreContentAdaptWithSize(false);
    btn->setContentSize(cocos2d::Size(kNodeCardWidth, kNodeCardHeight));
    btn->setPosition(
        cocos2d::Vec2(kNodeCardWidth * 0.5f, kNodeCardHeight * 0.5f));
    btn->setTouchEnabled(true);
    btn->setEnabled(true);
    holder->addChild(btn, 2);

    const NodeId target_id = node.id;
    if (is_open) {
      auto* breathe = cocos2d::RepeatForever::create(cocos2d::Sequence::create(
          cocos2d::ScaleTo::create(0.65f, 1.065f),
          cocos2d::ScaleTo::create(0.65f, 1.0f), nullptr));
      breathe->setTag(kOpenPulseTag);
      holder->runAction(breathe);

      btn->addClickEventListener([this, target_id](cocos2d::Ref* /*sender*/) {
        ui_helper::PlaySfx(kNodeClickSfxPath);
        if (callbacks_.on_enter_node) {
          callbacks_.on_enter_node(target_id);
        }
      });
    } else if (is_current) {
      btn->addClickEventListener([this](cocos2d::Ref* /*sender*/) {
        ui_helper::ShowToast(
            this, "当前已位于该节点，请选择前方绿色高亮路线前进", false);
      });
    } else {
      btn->addClickEventListener([this](cocos2d::Ref* /*sender*/) {
        ui_helper::ShowToast(
            this, "不可跳关：只能沿当前节点连线进入下一步", true);
      });
    }
  }
}

void MapScene::BuildLegendBar(const cocos2d::Size& visible_size,
                              const cocos2d::Vec2& origin) {
  auto* legend = ui_helper::CreateLabel(
      "金色边框：当前位置   |   绿色呼吸：下一可达节点   |   灰色：未解锁   "
      "|   灯塔营地：回复 12 点生命或领取遗物",
      14.0f, cocos2d::Color4B(148, 163, 184, 255));
  legend->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width * 0.5f, origin.y + 30.0f));
  addChild(legend, 2);
}
