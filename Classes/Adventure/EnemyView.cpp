#include "Adventure/EnemyView.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>

#include "UI/UIHelper.h"

namespace {

// 垂直尺寸与 IntentView 偏移配合 BattleScene (enemy_y = 435, title_y = 599)：
// 卡片顶边位于 539，意图条中心位于 561（顶边 583），狂暴脉冲时亦不遮挡顶部标题。
// 普通敌人的立绘区域
constexpr float kCardWidth = 220.0f;
constexpr float kCardHeight = 218.0f;
constexpr float kIntentWidth = 212.0f;
constexpr float kIntentHeight = 44.0f;
constexpr int kTargetPulseTag = 301;
constexpr int kEnragePulseTag = 302;
constexpr const char* kClickSfxPath = "ui/button/click.ogg";

const char* EnemyDisplayName(int kind) {
  switch (kind) {
    case 1:
      return "凝胶史莱姆";
    case 2:
      return "灰袍祭司";
    case 3:
      return "雾港幽影";
    case 4:
      return "断钟守卫";
    default:
      return "未知敌人";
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
      out << "攻击 " << intent.value;
      break;
    case IntentType::Defend:
      out << "护盾 +" << intent.value;
      break;
    case IntentType::PoisonAttack:
      out << "攻击 " << intent.value << " + 施毒 " << intent.secondary_value;
      break;
    case IntentType::AoeAttack:
      out << "群体攻击 " << intent.value;
      if (intent.secondary_value > 0) {
        out << " + 盾 " << intent.secondary_value;
      }
      break;
    case IntentType::BuffAttack:
      out << "狂暴重击 " << intent.value;
      break;
  }
  return out.str();
}

std::string FormatIntentTarget(const IntentSnapshot& intent) {
  if (intent.type == IntentType::Defend) {
    return "目标：自身";
  }
  if (intent.type == IntentType::AoeAttack) {
    return "目标：全体玩家";
  }
  if (intent.target_player_id > 0) {
    return "瞄准：玩家 P" + std::to_string(intent.target_player_id);
  }
  return intent.description.empty() ? "意图已锁定" : intent.description;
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

  intent_label_ = ui_helper::CreateLabel("", 15.0f, cocos2d::Color4B::WHITE);
  intent_label_->setPosition(cocos2d::Vec2(kIntentWidth * 0.5f + 10.0f,
                                           kIntentHeight * 0.68f));
  addChild(intent_label_, 2);

  target_label_ = ui_helper::CreateLabel(
      "", 11.5f, cocos2d::Color4B(241, 245, 249, 235));
  target_label_->setPosition(cocos2d::Vec2(kIntentWidth * 0.5f + 10.0f,
                                           kIntentHeight * 0.27f));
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
        icon_sprite_->setScale(24.0f / max_side);
      }
      icon_sprite_->setPosition(cocos2d::Vec2(20.0f, kIntentHeight * 0.5f));
      addChild(icon_sprite_, 2);
    }
  } else {
    badge_draw_->drawSolidCircle(cocos2d::Vec2(20.0f, kIntentHeight * 0.5f),
                                 9.5f, 0.0f, 20, border);
  }

  intent_label_->setString(FormatIntentPrimary(intent));
  target_label_->setString(FormatIntentTarget(intent));

  stopActionByTag(kEnragePulseTag);
  setScale(1.0f);
  if (enraged || intent.type == IntentType::BuffAttack) {
    auto* pulse = cocos2d::RepeatForever::create(cocos2d::Sequence::create(
        cocos2d::ScaleTo::create(0.45f, 1.055f),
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

bool EnemyView::InitWithSnapshot(
    const EnemySnapshot& enemy,
    bool targetable,
    std::function<void(EnemyId)> on_target_click)
{
    using namespace cocos2d;

    if (!Node::init())
    {
        return false;
    }

    enemy_id_ = enemy.id;
    on_target_click_ = std::move(on_target_click);

    const bool boss = enemy.kind == 4;

    // 不同敌人使用不同的显示尺寸
    float width = kCardWidth;
    float height = kCardHeight;

    switch (enemy.kind)
    {
        case 1:
            width = 210.0f;
            height = 175.0f;
            break;

        case 2:
            width = 210.0f;
            height = 218.0f;
            break;

        case 3:
            width = 220.0f;
            height = 220.0f;
            break;

        case 4:
            width = 254.0f;
            height = 243.0f;
            break;

        default:
            break;
    }

    setContentSize(Size(width, height));

    // 以脚底中心为定位点
    setAnchorPoint(Vec2(0.5f, 0.0f));

    const float centerX = width * 0.5f;

    // =====================================
    // 1. 敌人脚下阴影
    // =====================================

    auto shadow = DrawNode::create();

    shadow->drawSolidCircle(
        Vec2::ZERO,
        boss ? 100.0f : 78.0f,
        0.0f,
        64,
        Color4F(0.0f, 0.0f, 0.0f, 0.46f));

    shadow->setScaleY(0.15f);
    shadow->setPosition(Vec2(centerX, 0.0f));

    addChild(shadow, 0);

    // =====================================
    // 2. 敌人目标高亮层
    // =====================================

    card_draw_ = DrawNode::create();

    card_draw_->setPosition(
        Vec2(centerX, 0.0f));

    card_draw_->setScaleY(0.18f);

    addChild(card_draw_, 1);

    // =====================================
    // 3. 敌人立绘容器
    // =====================================

    // 外层节点负责攻击、受击、死亡动画
    motion_node_ = Node::create();

    motion_node_->setPosition(
        Vec2(centerX, 0.0f));

    motion_node_->setCascadeOpacityEnabled(true);
    motion_node_->setCascadeColorEnabled(true);

    addChild(motion_node_, 2);

    // 内层节点负责呼吸和漂浮动画
    art_container_ = Node::create();

    art_container_->setPosition(Vec2::ZERO);

    art_container_->setCascadeOpacityEnabled(true);
    art_container_->setCascadeColorEnabled(true);

    motion_node_->addChild(art_container_);

    const std::string artPath =
        "res/enemies/" +
        std::to_string(enemy.kind) +
        ".png";

    Sprite* sprite = nullptr;

    if (FileUtils::getInstance()->isFileExist(artPath))
    {
        sprite = Sprite::create(artPath);
    }

    if (sprite != nullptr)
    {
        const auto size = sprite->getContentSize();

        float displayWidth = width;
        float displayHeight = height;

        // 史莱姆的图片上下存在透明留白
        if (enemy.kind == 1)
        {
            displayWidth = 225.0f;
            displayHeight = 225.0f;
        }

        const float scaleX =
            displayWidth / size.width;

        const float scaleY =
            displayHeight / size.height;

        const float scale = std::min(scaleX, scaleY);

        sprite->setScale(scale);

        sprite->setAnchorPoint(
            Vec2(0.5f, 0.0f));

        float offsetY = 0.0f;

        if (enemy.kind == 1)
        {
            offsetY = -30.0f;
        }
        else if (enemy.kind == 3)
        {
            offsetY = 6.0f;
        }

        sprite->setPosition(
            Vec2(0.0f, offsetY));

        art_container_->addChild(sprite);

        // =====================================
        // 4. 敌人待机动画
        // =====================================

        if (enemy.kind == 1)
        {
            // 史莱姆：弹性呼吸
            auto breathe = Sequence::create(
                EaseSineInOut::create(
                    ScaleTo::create(
                        0.85f, 1.045f, 0.94f)),

                EaseSineInOut::create(
                    ScaleTo::create(
                        0.85f, 1.0f, 1.0f)),

                nullptr);

            art_container_->runAction(
                RepeatForever::create(breathe));
        }
        else if (enemy.kind == 3)
        {
            // 幽影：上下漂浮
            auto floating = Sequence::create(
                EaseSineInOut::create(
                    MoveBy::create(
                        1.4f, Vec2(0, 8))),

                EaseSineInOut::create(
                    MoveBy::create(
                        1.4f, Vec2(0, -8))),

                nullptr);

            art_container_->runAction(
                RepeatForever::create(floating));
        }
        else
        {
            // 祭司与守卫：缓慢呼吸
            const float duration =
                boss ? 1.8f : 1.35f;

            auto breathe = Sequence::create(
                EaseSineInOut::create(
                    ScaleTo::create(
                        duration, 1.012f, 1.026f)),

                EaseSineInOut::create(
                    ScaleTo::create(
                        duration, 1.0f, 1.0f)),

                nullptr);

            art_container_->runAction(
                RepeatForever::create(breathe));
        }
    }
    else
    {
        // 图片缺失时保留降级显示
        CCLOG("Enemy image missing: %s",
            artPath.c_str());

        auto fallback = DrawNode::create();

        fallback->drawSolidCircle(
            Vec2(0, 70),
            50.0f,
            0.0f,
            48,
            EnemyAccentColor(enemy.kind));

        art_container_->addChild(fallback);
    }

    // =====================================
    // 5. 敌人名称
    // =====================================

    name_label_ = ui_helper::CreateLabel(
        EnemyDisplayName(enemy.kind),
        boss ? 22.0f : 19.0f,
        Color4B(239, 208, 137, 255));

    name_label_->setPosition(
        Vec2(centerX, height + 14.0f));

    name_label_->enableShadow(
        Color4B(0, 0, 0, 220),
        Size(2, -2),
        2);

    addChild(name_label_, 4);

    // =====================================
    // 6. 狂暴标记
    // =====================================

    enrage_label_ = ui_helper::CreateLabel(
        "狂暴",
        16.0f,
        Color4B(255, 81, 62, 255));

    enrage_label_->setPosition(
        Vec2(centerX + 78.0f, height + 14.0f));

    enrage_label_->setVisible(false);

    addChild(enrage_label_, 5);

    // =====================================
    // 7. 生命条
    // =====================================

    hp_draw_ = DrawNode::create();

    hp_draw_->setPosition(
        Vec2(centerX, -21.0f));

    addChild(hp_draw_, 4);

    hp_label_ = ui_helper::CreateLabel(
        "",
        16.0f,
        Color4B::WHITE);

    hp_label_->setPosition(
        Vec2(centerX, -21.0f));

    hp_label_->enableShadow(
        Color4B(0, 0, 0, 220),
        Size(1, -1),
        1);

    addChild(hp_label_, 5);

    // =====================================
    // 8. 护盾与中毒状态
    // =====================================

    status_label_ = ui_helper::CreateLabel(
        "",
        15.0f,
        Color4B(210, 231, 255, 255));

    status_label_->setPosition(
        Vec2(centerX, -45.0f));

    status_label_->enableShadow(
        Color4B(0, 0, 0, 220),
        Size(1, -1),
        1);

    addChild(status_label_, 5);

    // =====================================
    // 9. 攻击目标提示
    // =====================================

    target_hint_label_ = ui_helper::CreateLabel(
        "释放攻击",
        16.0f,
        Color4B(255, 110, 92, 255));

    target_hint_label_->setPosition(
        Vec2(centerX, 24.0f));

    target_hint_label_->setVisible(false);

    addChild(target_hint_label_, 6);

    // =====================================
    // 10. 敌人行动意图
    // =====================================

    intent_view_ = IntentView::Create();

    if (!intent_view_)
    {
        return false;
    }

    intent_view_->setPosition(
        Vec2(centerX, height + 52.0f));

    addChild(intent_view_, 6);

    // =====================================
    // 11. 保留原有目标选择接口
    // =====================================

    hit_button_ = ui::Button::create();

    hit_button_->ignoreContentAdaptWithSize(false);

    hit_button_->setContentSize(
        Size(width, height));

    hit_button_->setPosition(
        Vec2(centerX, height * 0.5f));

    hit_button_->addClickEventListener(
        [this](Ref*)
        {
            if (on_target_click_)
            {
                ui_helper::PlaySfx(kClickSfxPath);

                on_target_click_(enemy_id_);
            }
        });

    addChild(hit_button_, 7);

    RebuildVisuals(enemy, targetable);

    return true;
}


// =========================================
// 刷新敌人状态
// =========================================

void EnemyView::Refresh(
    const EnemySnapshot& enemy,
    bool targetable)
{
    enemy_id_ = enemy.id;

    RebuildVisuals(enemy, targetable);
}


// =========================================
// 更新血量、状态、意图和目标高亮
// =========================================

void EnemyView::RebuildVisuals(
    const EnemySnapshot& enemy,
    bool targetable)
{
    using namespace cocos2d;

    const bool alive = enemy.hp > 0;
    const bool canTarget = alive && targetable;
    const bool boss = enemy.kind == 4;

    // 不重新创建立绘，避免动画中断
    card_draw_->clear();
    hp_draw_->clear();

    // =====================================
    // 1. 敌人存活与狂暴状态
    // =====================================

    // 死亡时等待事件队列播放消散动画
// 不直接将立绘变透明

    if (alive)
    {
        if (dying_)
        {
            dying_ = false;

            motion_node_->stopAllActions();

            motion_node_->setPosition(
                Vec2(getContentSize().width * 0.5f, 0));

            motion_node_->setOpacity(255);
            motion_node_->setScale(1.0f);

            setVisible(true);
        }

        art_container_->setOpacity(255);

        if (enemy.enraged)
        {
            art_container_->setColor(
                Color3B(255, 155, 135));
        }
        else
        {
            art_container_->setColor(
                Color3B::WHITE);
        }
    }

    // =====================================
    // 2. 敌人名称
    // =====================================

    name_label_->setString(
        EnemyDisplayName(enemy.kind));

    name_label_->setTextColor(
        enemy.enraged
        ? Color4B(255, 100, 75, 255)
        : Color4B(239, 208, 137, 255));

    name_label_->setOpacity(
        alive ? 255 : 120);

    enrage_label_->setVisible(
        alive && enemy.enraged);

    // =====================================
    // 3. 绘制生命条
    // =====================================

    const float barWidth =
        boss ? 224.0f : 180.0f;

    const float halfWidth =
        barWidth * 0.5f;

    const float ratio =
        enemy.max_hp > 0
        ? std::clamp(
            static_cast<float>(enemy.hp) /
            static_cast<float>(enemy.max_hp),
            0.0f,
            1.0f)
        : 0.0f;

    // 外层暗色底框
    hp_draw_->drawSolidRect(
        Vec2(-halfWidth - 3, -12),
        Vec2(halfWidth + 3, 12),
        Color4F(0.04f, 0.04f, 0.06f, 0.95f));

    // 金色边框
    hp_draw_->drawRect(
        Vec2(-halfWidth - 3, -12),
        Vec2(halfWidth + 3, 12),
        Color4F(0.78f, 0.64f, 0.36f, 1.0f));

    // 血条背景
    hp_draw_->drawSolidRect(
        Vec2(-halfWidth, -9),
        Vec2(halfWidth, 9),
        Color4F(0.22f, 0.08f, 0.08f, 1.0f));

    if (ratio > 0.0f)
    {
        const float right =
            -halfWidth + barWidth * ratio;

        const Color4F hpColor =
            ratio > 0.3f
            ? Color4F(0.78f, 0.18f, 0.18f, 1.0f)
            : Color4F(0.98f, 0.10f, 0.08f, 1.0f);

        // 红色生命值
        hp_draw_->drawSolidRect(
            Vec2(-halfWidth, -9),
            Vec2(right, 9),
            hpColor);

        // 上半部分高光
        hp_draw_->drawSolidRect(
            Vec2(-halfWidth, 2),
            Vec2(right, 8),
            Color4F(1.0f, 0.55f, 0.45f, 0.25f));
    }

    if (alive)
    {
        hp_label_->setString(
            std::to_string(enemy.hp) +
            " / " +
            std::to_string(enemy.max_hp));
    }
    else
    {
        hp_label_->setString("已击败");
    }

    // =====================================
    // 4. 护盾、中毒状态
    // =====================================

    std::string status;

    if (enemy.block > 0)
    {
        status += "护盾 " +
            std::to_string(enemy.block);
    }

    if (enemy.poison > 0)
    {
        if (!status.empty())
        {
            status += "    ";
        }

        status += "中毒 " +
            std::to_string(enemy.poison);
    }

    status_label_->setString(status);

    status_label_->setVisible(
        alive && !status.empty());

    if (enemy.poison > 0 && enemy.block == 0)
    {
        status_label_->setTextColor(
            Color4B(133, 235, 105, 255));
    }
    else
    {
        status_label_->setTextColor(
            Color4B(175, 220, 255, 255));
    }

    // =====================================
    // 5. 目标高亮
    // =====================================

    if (canTarget)
    {
        card_draw_->drawCircle(
            Vec2::ZERO,
            boss ? 105.0f : 85.0f,
            0.0f,
            64,
            false,
            Color4F(1.0f, 0.25f, 0.15f, 1.0f));

        card_draw_->drawSolidCircle(
            Vec2::ZERO,
            boss ? 105.0f : 85.0f,
            0.0f,
            64,
            Color4F(1.0f, 0.12f, 0.05f, 0.20f));
    }

    target_hint_label_->setVisible(canTarget);

    // 保留拖拽模式，不拦截手牌操作
    const bool enableClick =
        canTarget &&
        static_cast<bool>(on_target_click_);

    hit_button_->setTouchEnabled(enableClick);
    hit_button_->setEnabled(enableClick);

    // =====================================
    // 6. 敌人行动意图
    // =====================================

    intent_view_->setVisible(alive);

    if (alive)
    {
        intent_view_->Refresh(
            enemy.intent,
            enemy.enraged);
    }
}

// =========================================
// 敌人死亡动画
// =========================================

void EnemyView::PlayDeathAnimation()
{
    using namespace cocos2d;

    if (dying_ || !motion_node_)
    {
        return;
    }

    dying_ = true;

    // 隐藏战斗信息
    intent_view_->setVisible(false);
    target_hint_label_->setVisible(false);
    enrage_label_->setVisible(false);

    hp_draw_->setVisible(false);
    hp_label_->setVisible(false);
    status_label_->setVisible(false);
    name_label_->setVisible(false);

    card_draw_->clear();

    hit_button_->setTouchEnabled(false);

    // 停止待机动画
    art_container_->stopAllActions();

    // 死亡时略微后退、下沉并消失
    auto death = Spawn::create(

        EaseSineOut::create(
            MoveBy::create(
                0.45f,
                Vec2(24.0f, -16.0f))),

        FadeOut::create(0.45f),

        EaseSineIn::create(
            ScaleTo::create(0.45f, 0.82f)),

        nullptr);

    motion_node_->runAction(
        Sequence::create(
            death,

            CallFunc::create(
                [this]()
                {
                    setVisible(false);
                }),

            nullptr));
}
