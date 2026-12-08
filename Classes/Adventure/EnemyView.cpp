#include "Adventure/EnemyView.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>

#include "audio/include/AudioEngine.h"

namespace {

constexpr float kCardWidth = 224.0f;
constexpr float kCardHeight = 252.0f;
constexpr float kIntentWidth = 212.0f;
constexpr float kIntentHeight = 52.0f;
constexpr int kTargetPulseTag = 301;
constexpr int kEnragePulseTag = 302;

const char* EnemyDisplayName(int kind) {
  switch (kind) {
    case 1:
      return "Slime";
    case 2:
      return "Cultist";
    case 3:
      return "Harbor Wraith";
    case 4:
      return "Bell Warden";
    default:
      return "Unknown Enemy";
  }
}

cocos2d::Color4F EnemyAccentColor(int kind) {
  switch (kind) {
    case 1:
      return cocos2d::Color4F(0.22f, 0.72f, 0.45f, 1.0f);
    case 2:
      return cocos2d::Color4F(0.58f, 0.35f, 0.82f, 1.0f);
    case 3:
      return cocos2d::Color4F(0.20f, 0.56f, 0.86f, 1.0f);
    case 4:
      return cocos2d::Color4F(0.86f, 0.22f, 0.32f, 1.0f);
    default:
      return cocos2d::Color4F(0.50f, 0.54f, 0.62f, 1.0f);
  }
}

cocos2d::Color4F IntentFillColor(IntentType type) {
  switch (type) {
    case IntentType::Attack:
      return cocos2d::Color4F(0.75f, 0.20f, 0.22f, 0.92f);
    case IntentType::Defend:
      return cocos2d::Color4F(0.18f, 0.45f, 0.78f, 0.92f);
    case IntentType::PoisonAttack:
      return cocos2d::Color4F(0.22f, 0.62f, 0.38f, 0.92f);
    case IntentType::AoeAttack:
      return cocos2d::Color4F(0.84f, 0.45f, 0.14f, 0.92f);
    case IntentType::BuffAttack:
      return cocos2d::Color4F(0.88f, 0.12f, 0.28f, 0.96f);
  }
  return cocos2d::Color4F(0.35f, 0.38f, 0.45f, 0.92f);
}

std::string FormatIntentPrimary(const IntentSnapshot& intent) {
  std::ostringstream out;
  switch (intent.type) {
    case IntentType::Attack:
      out << "Attack " << intent.value;
      break;
    case IntentType::Defend:
      out << "Defend +" << intent.value;
      break;
    case IntentType::PoisonAttack:
      out << "Attack " << intent.value << " + Poison " << intent.secondary_value;
      break;
    case IntentType::AoeAttack:
      out << "AOE " << intent.value;
      if (intent.secondary_value > 0) {
        out << " + Block " << intent.secondary_value;
      }
      break;
    case IntentType::BuffAttack:
      out << "ENRAGED " << intent.value;
      break;
  }
  return out.str();
}

std::string FormatIntentTarget(const IntentSnapshot& intent) {
  if (intent.type == IntentType::Defend) {
    return "Target: Self";
  }
  if (intent.type == IntentType::AoeAttack) {
    return "Target: All Players";
  }
  if (intent.target_player_id > 0) {
    return "Target: P" + std::to_string(intent.target_player_id);
  }
  return intent.description.empty() ? "Locked Intent" : intent.description;
}

void PlayOptionalClickSfx() {
  static const char* kClickSfx = "res/audio/click.wav";
  if (cocos2d::FileUtils::getInstance()->isFileExist(kClickSfx)) {
    cocos2d::AudioEngine::play2d(kClickSfx, false, 0.55f);
  }
}

}  // namespace

IntentView* IntentView::Create() {
  auto* node = new (std::nothrow) IntentView();
  if (node != nullptr && node->init()) {
    node->autorelease();
    return node;
  }
  delete node;
  return nullptr;
}

bool IntentView::init() {
  if (!cocos2d::Node::init()) {
    return false;
  }
  setContentSize(cocos2d::Size(kIntentWidth, kIntentHeight));
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  badge_draw_ = cocos2d::DrawNode::create();
  addChild(badge_draw_, 0);

  intent_label_ = cocos2d::Label::createWithSystemFont("", "Microsoft YaHei", 16);
  intent_label_->setPosition(cocos2d::Vec2(kIntentWidth * 0.5f + 10.0f,
                                           kIntentHeight * 0.66f));
  intent_label_->setTextColor(cocos2d::Color4B::WHITE);
  addChild(intent_label_, 2);

  target_label_ = cocos2d::Label::createWithSystemFont("", "Microsoft YaHei", 12);
  target_label_->setPosition(cocos2d::Vec2(kIntentWidth * 0.5f + 10.0f,
                                           kIntentHeight * 0.28f));
  target_label_->setTextColor(cocos2d::Color4B(241, 245, 249, 235));
  addChild(target_label_, 2);
  return true;
}

void IntentView::Refresh(const IntentSnapshot& intent, bool enraged) {
  badge_draw_->clear();
  if (icon_sprite_ != nullptr) {
    icon_sprite_->removeFromParent();
    icon_sprite_ = nullptr;
  }

  const cocos2d::Color4F fill = IntentFillColor(intent.type);
  const cocos2d::Color4F border =
      enraged ? cocos2d::Color4F(1.0f, 0.84f, 0.25f, 1.0f)
              : cocos2d::Color4F(0.95f, 0.97f, 1.0f, 0.85f);
  badge_draw_->drawSolidRect(cocos2d::Vec2(0.0f, 0.0f),
                             cocos2d::Vec2(kIntentWidth, kIntentHeight), fill);
  badge_draw_->drawRect(cocos2d::Vec2(0.0f, 0.0f),
                        cocos2d::Vec2(kIntentWidth, kIntentHeight), border);

  const std::string icon_path =
      (intent.type == IntentType::Defend) ? "res/icons/block.png"
                                          : "res/icons/attack.png";
  if (cocos2d::FileUtils::getInstance()->isFileExist(icon_path)) {
    icon_sprite_ = cocos2d::Sprite::create(icon_path);
    if (icon_sprite_ != nullptr) {
      const auto size = icon_sprite_->getContentSize();
      const float max_side = std::max(size.width, size.height);
      if (max_side > 0.0f) {
        icon_sprite_->setScale(26.0f / max_side);
      }
      icon_sprite_->setPosition(cocos2d::Vec2(22.0f, kIntentHeight * 0.5f));
      addChild(icon_sprite_, 2);
    }
  } else {
    badge_draw_->drawSolidCircle(cocos2d::Vec2(22.0f, kIntentHeight * 0.5f),
                                 11.0f, 0.0f, 20, border);
  }

  intent_label_->setString(FormatIntentPrimary(intent));
  target_label_->setString(FormatIntentTarget(intent));

  stopActionByTag(kEnragePulseTag);
  setScale(1.0f);
  if (enraged || intent.type == IntentType::BuffAttack) {
    auto* pulse = cocos2d::RepeatForever::create(cocos2d::Sequence::create(
        cocos2d::ScaleTo::create(0.45f, 1.06f),
        cocos2d::ScaleTo::create(0.45f, 1.0f), nullptr));
    pulse->setTag(kEnragePulseTag);
    runAction(pulse);
  }
}

EnemyView* EnemyView::Create(const EnemySnapshot& enemy, bool targetable,
                             std::function<void(EnemyId)> on_target_click) {
  auto* view = new (std::nothrow) EnemyView();
  if (view != nullptr &&
      view->InitWithSnapshot(enemy, targetable, std::move(on_target_click))) {
    view->autorelease();
    return view;
  }
  delete view;
  return nullptr;
}

bool EnemyView::InitWithSnapshot(const EnemySnapshot& enemy, bool targetable,
                                 std::function<void(EnemyId)> on_target_click) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  enemy_id_ = enemy.id;
  on_target_click_ = std::move(on_target_click);

  setContentSize(cocos2d::Size(kCardWidth, kCardHeight));
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  card_draw_ = cocos2d::DrawNode::create();
  addChild(card_draw_, 0);

  art_container_ = cocos2d::Node::create();
  art_container_->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 145.0f));
  addChild(art_container_, 1);

  hp_draw_ = cocos2d::DrawNode::create();
  addChild(hp_draw_, 1);

  name_label_ = cocos2d::Label::createWithSystemFont("", "Microsoft YaHei", 18);
  name_label_->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, kCardHeight - 24.0f));
  name_label_->setTextColor(cocos2d::Color4B::WHITE);
  addChild(name_label_, 2);

  enrage_label_ =
      cocos2d::Label::createWithSystemFont("ENRAGED", "Microsoft YaHei", 13);
  enrage_label_->setPosition(
      cocos2d::Vec2(kCardWidth * 0.5f, kCardHeight - 46.0f));
  enrage_label_->setTextColor(cocos2d::Color4B(253, 224, 71, 255));
  enrage_label_->setVisible(false);
  addChild(enrage_label_, 2);

  hp_label_ = cocos2d::Label::createWithSystemFont("", "Microsoft YaHei", 14);
  hp_label_->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 70.0f));
  hp_label_->setTextColor(cocos2d::Color4B::WHITE);
  addChild(hp_label_, 2);

  status_label_ =
      cocos2d::Label::createWithSystemFont("", "Microsoft YaHei", 14);
  status_label_->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 40.0f));
  status_label_->setTextColor(cocos2d::Color4B(203, 213, 225, 255));
  addChild(status_label_, 2);

  target_hint_label_ = cocos2d::Label::createWithSystemFont(
      "Click to Target", "Microsoft YaHei", 13);
  target_hint_label_->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, 16.0f));
  target_hint_label_->setTextColor(cocos2d::Color4B(74, 222, 128, 255));
  target_hint_label_->setVisible(false);
  addChild(target_hint_label_, 2);

  intent_view_ = IntentView::Create();
  intent_view_->setPosition(
      cocos2d::Vec2(kCardWidth * 0.5f, kCardHeight + 36.0f));
  addChild(intent_view_, 3);

  hit_button_ = cocos2d::ui::Button::create();
  hit_button_->ignoreContentAdaptWithSize(false);
  hit_button_->setContentSize(cocos2d::Size(kCardWidth, kCardHeight));
  hit_button_->setPosition(cocos2d::Vec2(kCardWidth * 0.5f, kCardHeight * 0.5f));
  hit_button_->addClickEventListener([this](cocos2d::Ref* /*sender*/) {
    PlayOptionalClickSfx();
    if (on_target_click_) {
      on_target_click_(enemy_id_);
    }
  });
  addChild(hit_button_, 4);

  RebuildVisuals(enemy, targetable);
  return true;
}

void EnemyView::Refresh(const EnemySnapshot& enemy, bool targetable) {
  enemy_id_ = enemy.id;
  RebuildVisuals(enemy, targetable);
}

void EnemyView::RebuildVisuals(const EnemySnapshot& enemy, bool targetable) {
  const bool alive = enemy.hp > 0;
  const bool can_target = alive && targetable;

  card_draw_->clear();
  hp_draw_->clear();
  art_container_->removeAllChildren();

  const cocos2d::Color4F bg =
      alive ? cocos2d::Color4F(0.11f, 0.15f, 0.24f, 0.94f)
            : cocos2d::Color4F(0.12f, 0.13f, 0.16f, 0.65f);
  cocos2d::Color4F border = cocos2d::Color4F(0.38f, 0.46f, 0.58f, 1.0f);
  if (can_target) {
    border = cocos2d::Color4F(0.29f, 0.87f, 0.50f, 1.0f);
  } else if (alive && enemy.enraged) {
    border = cocos2d::Color4F(0.95f, 0.25f, 0.35f, 1.0f);
  }

  card_draw_->drawSolidRect(cocos2d::Vec2(0.0f, 0.0f),
                            cocos2d::Vec2(kCardWidth, kCardHeight), bg);
  card_draw_->drawRect(cocos2d::Vec2(0.0f, 0.0f),
                       cocos2d::Vec2(kCardWidth, kCardHeight), border);
  if (can_target) {
    card_draw_->drawRect(cocos2d::Vec2(3.0f, 3.0f),
                         cocos2d::Vec2(kCardWidth - 3.0f, kCardHeight - 3.0f),
                         border);
  }

  // 加载敌人贴图；缺少贴图时绘制程序化徽章作为降级显示。
  const std::string art_path =
      "res/enemies/" + std::to_string(enemy.kind) + ".png";
  if (cocos2d::FileUtils::getInstance()->isFileExist(art_path)) {
    if (auto* sprite = cocos2d::Sprite::create(art_path)) {
      const auto size = sprite->getContentSize();
      const float max_side = std::max(size.width, size.height);
      if (max_side > 0.0f) {
        sprite->setScale(82.0f / max_side);
      }
      sprite->setOpacity(alive ? 255 : 90);
      art_container_->addChild(sprite);
    }
  } else {
    auto* emblem = cocos2d::DrawNode::create();
    auto accent = EnemyAccentColor(enemy.kind);
    if (!alive) {
      accent.a = 0.35f;
    }
    emblem->drawSolidCircle(cocos2d::Vec2::ZERO, 34.0f, 0.0f, 28, accent);
    emblem->drawCircle(cocos2d::Vec2::ZERO, 38.0f, 0.0f, 28, false, border);
    art_container_->addChild(emblem);
  }

  name_label_->setString(std::string(EnemyDisplayName(enemy.kind)) + " #" +
                         std::to_string(enemy.id));
  enrage_label_->setVisible(alive && enemy.enraged);

  // 血条绘制
  constexpr float kBarLeft = 22.0f;
  constexpr float kBarRight = kCardWidth - 22.0f;
  constexpr float kBarBottom = 60.0f;
  constexpr float kBarTop = 80.0f;
  hp_draw_->drawSolidRect(cocos2d::Vec2(kBarLeft, kBarBottom),
                          cocos2d::Vec2(kBarRight, kBarTop),
                          cocos2d::Color4F(0.20f, 0.24f, 0.32f, 1.0f));
  const float ratio =
      (enemy.max_hp > 0)
          ? std::clamp(static_cast<float>(enemy.hp) /
                           static_cast<float>(enemy.max_hp),
                       0.0f, 1.0f)
          : 0.0f;
  if (ratio > 0.0f) {
    const cocos2d::Color4F hp_color =
        (ratio <= 0.5f) ? cocos2d::Color4F(0.92f, 0.30f, 0.28f, 1.0f)
                        : cocos2d::Color4F(0.18f, 0.78f, 0.45f, 1.0f);
    hp_draw_->drawSolidRect(
        cocos2d::Vec2(kBarLeft, kBarBottom),
        cocos2d::Vec2(kBarLeft + (kBarRight - kBarLeft) * ratio, kBarTop),
        hp_color);
  }

  std::ostringstream hp_text;
  hp_text << "HP " << enemy.hp << " / " << enemy.max_hp;
  hp_label_->setString(alive ? hp_text.str() : "DEFEATED");

  std::ostringstream status_text;
  status_text << "Block: " << enemy.block << "   |   Poison: " << enemy.poison;
  status_label_->setString(status_text.str());

  target_hint_label_->setVisible(can_target);
  hit_button_->setTouchEnabled(can_target);
  hit_button_->setEnabled(can_target);

  intent_view_->setVisible(alive);
  if (alive) {
    intent_view_->Refresh(enemy.intent, enemy.enraged);
  }

  stopActionByTag(kTargetPulseTag);
  setScale(1.0f);
  if (can_target) {
    auto* pulse = cocos2d::RepeatForever::create(cocos2d::Sequence::create(
        cocos2d::ScaleTo::create(0.55f, 1.035f),
        cocos2d::ScaleTo::create(0.55f, 1.0f), nullptr));
    pulse->setTag(kTargetPulseTag);
    runAction(pulse);
  }
}
