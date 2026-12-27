#include "Adventure/EnemyView.h"
#include "Battle/BattleHUDLayer.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <utility>
#include <cmath>

#include "Adventure/EnemyFactory.h"
#include "UI/UIHelper.h"

namespace {

    // 普通敌人的立绘区域
    constexpr float kCardWidth = 220.0f;
    constexpr float kCardHeight = 218.0f;
    // 敌人头顶意图区域
    constexpr float kIntentWidth = 186.0f;
    constexpr float kIntentHeight = 46.0f;
    constexpr int kEnragePulseTag = 302;
    constexpr const char* kClickSfxPath = "ui/button/click.ogg";

    cocos2d::Color4F EnemyAccentColor(int kind) {
        switch (kind) {
            case SlimeEnemy::kKind:
                return cocos2d::Color4F(0.22f, 0.72f, 0.45f, 1.0f);
            case CultistEnemy::kKind:
                return cocos2d::Color4F(0.58f, 0.35f, 0.82f, 1.0f);
            case WraithEnemy::kKind:
                return cocos2d::Color4F(0.20f, 0.56f, 0.86f, 1.0f);
            case BossEnemy::kKind:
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
        if (intent.skip_action) {
            return intent.description;
        }
        if (!intent.sacrifices.empty()) {
            return "引潮献祭 " + std::to_string(intent.value);
        }
        if (intent.reflect_damage > 0) {
            return intent.description + " " + std::to_string(intent.value);
        }
        if (intent.interrupt.threshold > 0) {
            return intent.interrupt.IsBroken() ? "打断成功" : "蓄力重击 " + std::to_string(intent.value);
        }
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

    // =========================================
    // 绘制护盾图标
    // =========================================

    void DrawShieldIcon(
        cocos2d::DrawNode* draw,
        cocos2d::Vec2 center,
        float scale)
    {
        using namespace cocos2d;

        Vec2 points[] =
        {
            center + Vec2(-10, 8) * scale,
            center + Vec2(0, 12) * scale,
            center + Vec2(10, 8) * scale,
            center + Vec2(9, -2) * scale,
            center + Vec2(5, -8) * scale,
            center + Vec2(0, -12) * scale,
            center + Vec2(-5, -8) * scale,
            center + Vec2(-9, -2) * scale
        };

        // 蓝色盾牌主体
        draw->drawSolidPoly(
            points,
            8,
            Color4F(0.12f, 0.46f, 0.85f, 1.0f));

        // 银色外边框
        draw->drawPoly(
            points,
            8,
            true,
            Color4F(0.75f, 0.92f, 1.0f, 1.0f));

        // 中央高光
        draw->drawSegment(
            center + Vec2(0, 8) * scale,
            center + Vec2(0, -7) * scale,
            1.2f * scale,
            Color4F(0.65f, 0.88f, 1.0f, 1.0f));

        draw->drawSegment(
            center + Vec2(-6, 3) * scale,
            center + Vec2(6, 3) * scale,
            1.2f * scale,
            Color4F(0.65f, 0.88f, 1.0f, 1.0f));
    }

    // =========================================
    // 绘制毒液水滴
    // =========================================

    void DrawPoisonIcon(
        cocos2d::DrawNode* draw,
        cocos2d::Vec2 center,
        float scale)
    {
        using namespace cocos2d;

        const Color4F green(
            0.32f, 0.85f, 0.20f, 1.0f);

        // 水滴上半部
        draw->drawTriangle(
            center + Vec2(0, 13) * scale,
            center + Vec2(-8, 0) * scale,
            center + Vec2(8, 0) * scale,
            green);

        // 水滴下半部
        draw->drawSolidCircle(
            center + Vec2(0, -3) * scale,
            8.5f * scale,
            0,
            32,
            green);

        // 内层颜色
        draw->drawSolidCircle(
            center + Vec2(1, -4) * scale,
            5.5f * scale,
            0,
            24,
            Color4F(0.13f, 0.55f, 0.12f, 1.0f));

        // 水滴高光
        draw->drawSolidCircle(
            center + Vec2(-3, 0) * scale,
            2.3f * scale,
            0,
            16,
            Color4F(0.80f, 1.0f, 0.65f, 1.0f));
    }

    // =========================================
    // 绘制攻击意图图标
    // =========================================

    void DrawAttackIcon(
        cocos2d::DrawNode* draw,
        cocos2d::Vec2 center,
        float scale,
        bool enraged)
    {
        using namespace cocos2d;

        const Color4F mainColor =
            enraged
            ? Color4F(1.0f, 0.38f, 0.08f, 1.0f)
            : Color4F(1.0f, 0.24f, 0.18f, 1.0f);

        // 菱形主体
        Vec2 diamond[] =
        {
            center + Vec2(0, 13) * scale,
            center + Vec2(11, 0) * scale,
            center + Vec2(0, -13) * scale,
            center + Vec2(-11, 0) * scale
        };

        draw->drawSolidPoly(
            diamond,
            4,
            mainColor);

        draw->drawPoly(
            diamond,
            4,
            true,
            Color4F(1.0f, 0.75f, 0.45f, 1.0f));

        // 中央警示标记
        draw->drawSegment(
            center + Vec2(0, 6) * scale,
            center + Vec2(0, -1) * scale,
            1.8f * scale,
            Color4F::WHITE);

        draw->drawSolidCircle(
            center + Vec2(0, -6) * scale,
            1.8f * scale,
            0,
            16,
            Color4F::WHITE);

        // 狂暴状态额外光效
        if (enraged)
        {
            draw->drawCircle(
                center,
                15.0f * scale,
                0,
                32,
                false,
                Color4F(1.0f, 0.72f, 0.18f, 1.0f));
        }
    }

    // =========================================
    // 绘制群体攻击图标
    // =========================================

    void DrawAoeIcon(
        cocos2d::DrawNode* draw,
        cocos2d::Vec2 center,
        float scale)
    {
        using namespace cocos2d;

        constexpr float pi = 3.14159265f;

        const Color4F orange(
            1.0f, 0.58f, 0.12f, 1.0f);

        // 中心发光区域
        draw->drawSolidCircle(
            center,
            6.0f * scale,
            0,
            24,
            orange);

        draw->drawSolidCircle(
            center,
            3.0f * scale,
            0,
            16,
            Color4F(1.0f, 0.91f, 0.50f, 1.0f));

        // 向四周放射
        for (int i = 0; i < 8; ++i)
        {
            const float angle =
                i * pi / 4.0f;

            const Vec2 direction(
                std::cos(angle),
                std::sin(angle));

            draw->drawSegment(
                center + direction * (8.0f * scale),
                center + direction * (13.0f * scale),
                1.4f * scale,
                orange);
        }
    }

    std::string FormatIntentTarget(const IntentSnapshot& intent) {
        if (!intent.warning.empty()) {
            return "P" + std::to_string(intent.target_player_id) + "  ·  " + intent.warning;
        }
        if (intent.skip_action) {
            return "本轮停止行动";
        }
        if (intent.reflect_damage > 0) {
            return "P" + std::to_string(intent.target_player_id) + "  盾反 " +
                std::to_string(intent.reflect_damage) + " · 破盾取消";
        }
        if (!intent.sacrifices.empty()) {
            return "P" + std::to_string(intent.target_player_id) + "  存活幼体 " +
                std::to_string(intent.sacrifices.size()) + " 只";
        }
        const auto& gauge = intent.interrupt;
        if (gauge.IsBroken()) {
            return "本轮停止行动";
        }
        if (gauge.threshold > 0) {
            return "P" + std::to_string(intent.target_player_id) + "  直伤打断 " +
                std::to_string(gauge.progress) + "/" + std::to_string(gauge.threshold);
        }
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

bool IntentView::init()
{
    using namespace cocos2d;

    if (!Node::init())
    {
        return false;
    }

    setContentSize(
        Size(kIntentWidth, kIntentHeight));

    setAnchorPoint(
        Vec2(0.5f, 0.5f));

    // 意图背景及图标
    badge_draw_ = DrawNode::create();

    addChild(badge_draw_, 0);

    // 主要意图文字
    intent_label_ = ui_helper::CreateLabel(
        "",
        17.0f,
        Color4B::WHITE);

    intent_label_->setPosition(
        Vec2(108, 32));

    intent_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    addChild(intent_label_, 2);

    // 目标提示文字
    target_label_ = ui_helper::CreateLabel(
        "",
        12.0f,
        Color4B(215, 220, 235, 255));

    target_label_->setPosition(
        Vec2(108, 13));

    target_label_->enableShadow(
        Color4B(0, 0, 0, 230),
        Size(1, -1),
        1);

    addChild(target_label_, 2);

    return true;
}

void IntentView::Refresh(
    const IntentSnapshot& intent,
    bool enraged)
{
    using namespace cocos2d;

    badge_draw_->clear();

    const auto& gauge = intent.interrupt;
    const Color4F accent = gauge.IsBroken() || intent.skip_action
        ? Color4F(0.28f, 0.97f, 0.75f, 1.0f)
        : IntentFillColor(intent.type);

    const Vec2 iconCenter(23, 23);

    // =====================================
    // 1. 半透明深色背景
    // =====================================

    const Color4F background(
        0.035f, 0.045f, 0.075f, 0.90f);

    // 两端斜切的悬浮标识
    Vec2 panel[] =
    {
        Vec2(8, 0),
        Vec2(178, 0),
        Vec2(186, 8),
        Vec2(186, 38),
        Vec2(178, 46),
        Vec2(8, 46),
        Vec2(0, 38),
        Vec2(0, 8)
    };

    badge_draw_->drawSolidPoly(
        panel,
        8,
        background);

    // 金属边缘
    badge_draw_->drawPoly(
        panel,
        8,
        true,
        enraged
        ? Color4F(1.0f, 0.68f, 0.20f, 1.0f)
        : Color4F(0.55f, 0.48f, 0.34f, 0.85f));

    // 底部状态颜色线
    if (gauge.threshold > 0)
    {
        const float ratio = static_cast<float>(gauge.progress) / gauge.threshold;
        badge_draw_->drawSegment(Vec2(14, 2), Vec2(172, 2), 1.5f,
            Color4F(0.36f, 0.24f, 0.18f, 1.0f));
        if (gauge.progress > 0)
        {
            badge_draw_->drawSegment(Vec2(14, 2), Vec2(14 + 158 * ratio, 2),
                1.8f, gauge.IsBroken() ? accent :
                Color4F(1.0f, 0.73f, 0.24f, 1.0f));
        }
    }
    else
    {
        badge_draw_->drawSegment(Vec2(14, 2), Vec2(172, 2), 1.3f, accent);
    }

    // =====================================
    // 2. 图标底座
    // =====================================

    badge_draw_->drawSolidCircle(
        iconCenter,
        18,
        0,
        40,
        Color4F(
            accent.r,
            accent.g,
            accent.b,
            0.22f));

    badge_draw_->drawCircle(
        iconCenter,
        17,
        0,
        40,
        false,
        Color4F(
            accent.r,
            accent.g,
            accent.b,
            0.90f));

    // =====================================
    // 3. 不同类型的意图图标
    // =====================================

    Color4B textColor =
        Color4B::WHITE;

    switch (intent.type)
    {
        case IntentType::Attack:

            if (intent.skip_action)
            {
                for (float x : {19.0f, 27.0f})
                {
                    badge_draw_->drawSegment(Vec2(x, 16), Vec2(x, 30), 2, accent);
                }
                textColor = Color4B(110, 255, 200, 255);
                break;
            }
            DrawAttackIcon(
                badge_draw_,
                iconCenter,
                1.0f,
                false);

            textColor =
                Color4B(255, 130, 115, 255);

            break;

        case IntentType::Defend:

            DrawShieldIcon(
                badge_draw_,
                iconCenter,
                1.05f);

            textColor =
                Color4B(135, 205, 255, 255);

            break;

        case IntentType::PoisonAttack:

            DrawPoisonIcon(
                badge_draw_,
                iconCenter,
                1.0f);

            textColor =
                Color4B(145, 240, 105, 255);

            break;

        case IntentType::AoeAttack:

            DrawAoeIcon(
                badge_draw_,
                iconCenter,
                1.0f);

            textColor =
                Color4B(255, 185, 90, 255);

            break;

        case IntentType::BuffAttack:
            if (intent.reflect_damage > 0)
            {
                DrawShieldIcon(badge_draw_, iconCenter, 1.05f);
                textColor = Color4B(220, 171, 255, 255);
                break;
            }
            if (gauge.IsBroken())
            {
                badge_draw_->drawSegment(Vec2(15, 23), Vec2(21, 17), 2, accent);
                badge_draw_->drawSegment(Vec2(21, 17), Vec2(32, 30), 2, accent);
                textColor = Color4B(110, 255, 200, 255);
                break;
            }

            DrawAttackIcon(
                badge_draw_,
                iconCenter,
                1.0f,
                true);

            textColor =
                Color4B(255, 100, 65, 255);

            break;
    }

    // =====================================
    // 4. 刷新意图文字
    // =====================================

    intent_label_->setString(
        FormatIntentPrimary(intent));

    intent_label_->setTextColor(
        textColor);

    target_label_->setString(
        FormatIntentTarget(intent));

    // 防止较长的意图文字超出背景
    auto fitLabel =
        [](Label* label, float maxWidth)
        {
            label->setScale(1.0f);

            const float width =
                label->getContentSize().width;

            if (width > maxWidth)
            {
                label->setScale(
                    maxWidth / width);
            }
        };

    fitLabel(intent_label_, 132.0f);
    fitLabel(target_label_, 132.0f);

    // =====================================
    // 5. Boss 狂暴呼吸动画
    // =====================================

    const bool pulseNeeded =
        enraged ||
        (intent.type == IntentType::BuffAttack && !gauge.IsBroken());

    if (pulseNeeded)
    {
        // 避免每次刷新快照都重启动画
        if (!getActionByTag(kEnragePulseTag))
        {
            auto pulse = RepeatForever::create(
                Sequence::create(

                    EaseSineInOut::create(
                        ScaleTo::create(
                            0.45f,
                            1.055f)),

                    EaseSineInOut::create(
                        ScaleTo::create(
                            0.45f,
                            1.0f)),

                    nullptr));

            pulse->setTag(
                kEnragePulseTag);

            runAction(pulse);
        }
    }
    else
    {
        stopActionByTag(
            kEnragePulseTag);

        setScale(1.0f);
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

    const bool boss = enemy.kind == BossEnemy::kKind;

    // 不同敌人使用不同的显示尺寸
    float width = kCardWidth;
    float height = kCardHeight;

    switch (enemy.kind)
    {
        case SlimeEnemy::kKind:
            width = 210.0f;
            height = 175.0f;
            break;

        case CultistEnemy::kKind:
            width = 210.0f;
            height = 218.0f;
            break;

        case WraithEnemy::kKind:
            width = 220.0f;
            height = 220.0f;
            break;

        case BossEnemy::kKind:
            width = 254.0f;
            height = 243.0f;
            break;

        case MirrorKnightEnemy::kKind:
        case TidePriestEnemy::kKind:
        case LurkerEnemy::kKind:
            width = 236.0f;
            height = 230.0f;
            break;

        case TideSpawnEnemy::kKind:
            width = 172.0f;
            height = 146.0f;
            break;

        default:
            break;
    }

    // 敌人整体尺寸缩放比例
    constexpr float kEnemyArtScale = 0.90f;

    width *= kEnemyArtScale;
    height *= kEnemyArtScale;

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
        if (size.width <= 0.0f || size.height <= 0.0f)
        {
            sprite = nullptr;
        }
    }

    if (sprite != nullptr)
    {
        const auto size = sprite->getContentSize();

        float displayWidth = width;
        float displayHeight = height;

        // 史莱姆的图片上下存在透明留白
        if (enemy.kind == SlimeEnemy::kKind)
        {
            displayWidth = 225.0f * kEnemyArtScale;
            displayHeight = 225.0f * kEnemyArtScale;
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

        if (enemy.kind == SlimeEnemy::kKind)
        {
            offsetY = -30.0f * kEnemyArtScale;
        }
        else if (enemy.kind == WraithEnemy::kKind)
        {
            offsetY = 6.0f;
        }

        sprite->setPosition(
            Vec2(0.0f, offsetY));

        art_container_->addChild(sprite);

        // =====================================
        // 4. 敌人待机动画
        // =====================================

        if (enemy.kind == SlimeEnemy::kKind)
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
        else if (enemy.kind == WraithEnemy::kKind)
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

    // 幼体脚下会与折叠的战斗日志按钮重叠，改将血量和状态排在立绘上方。
    // 保持脚底和命中区域不动，避免拖拽目标与受击动画错位。
    const bool compact = enemy.kind == TideSpawnEnemy::kKind;
    const float hpY = compact ? height + 17.0f : -21.0f;
    const float titleY = height + (compact ? 68.0f : 14.0f);
    std::string displayName = enemy_factory::DisplayName(enemy.kind);
    if (enemy_factory::IsElite(enemy.kind)) {
        displayName = "精英 · " + displayName;
    }
    name_label_ = ui_helper::CreateLabel(
        displayName,
        boss ? 22.0f : 19.0f,
        Color4B(239, 208, 137, 255));

    name_label_->setPosition(
        Vec2(centerX, titleY));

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
        Vec2(centerX, hpY));

    addChild(hp_draw_, 4);

    hp_label_ = ui_helper::CreateLabel(
        "",
        16.0f,
        Color4B::WHITE);

    hp_label_->setPosition(
        Vec2(centerX, hpY));

    hp_label_->enableShadow(
        Color4B(0, 0, 0, 220),
        Size(1, -1),
        1);

    addChild(hp_label_, 5);

    // =====================================
    // 8. 护盾与中毒状态
    // =====================================

    // 创建护盾与中毒图标
    CreateStatusIcons();
    block_root_ = BattleHUDLayer::CreateGuard(boss ? 224.f : 180.f, block_label_);
    block_root_->setPosition(hp_draw_->getPosition());
    addChild(block_root_, 6);
    block_root_->setVisible(false);
    if (compact) {
        status_root_->setPositionY(hpY + 26.0f);
    }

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
        Vec2(centerX, titleY + 38.0f));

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
    const bool boss = enemy.kind == BossEnemy::kKind;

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

            hp_draw_->setVisible(true);
            hp_label_->setVisible(true);
            name_label_->setVisible(true);
            setVisible(true);
        }

        art_container_->setOpacity(255);

        if (enemy.intent.interrupt.IsBroken() || enemy.intent.skip_action)
        {
            art_container_->setColor(Color3B(145, 206, 214));
        }
        else if (enemy.intent.reflect_damage > 0)
        {
            art_container_->setColor(Color3B(225, 188, 255));
        }
        else if (enemy.enraged || enemy.intent.interrupt.threshold > 0 ||
            !enemy.intent.sacrifices.empty())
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
            enemy.block > 0
            ? Color4F(0.12f, 0.52f, 0.92f, 1.0f)
            : Color4F(0.82f, 0.16f, 0.18f, 1.0f);

        // 红色生命值
        hp_draw_->drawSolidRect(
            Vec2(-halfWidth, -9),
            Vec2(right, 9),
            hpColor);

        // 上半部分高光
        hp_draw_->drawSolidRect(
            Vec2(-halfWidth, 2),
            Vec2(right, 8),
            Color4F(1.0f, 1.0f, 1.0f, 0.18f));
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

    UpdateStatusIcons(enemy);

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
    status_root_->setVisible(false);
    block_root_->setVisible(false);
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

// =========================================
// 创建敌人状态图标
// =========================================

void EnemyView::CreateStatusIcons()
{
    using namespace cocos2d;

    const float centerX = getContentSize().width * 0.5f;
    status_root_ = Node::create();
    status_root_->setPosition(Vec2(centerX, -46.0f));
    addChild(status_root_, 5);

    auto buildStatus = [this](Node*& out_root, Label*& out_label,
        const Color4F& base_color,
        const Color4B& text_color,
        void (*draw_icon)(DrawNode*, Vec2, float)) {
            out_root = Node::create();
            status_root_->addChild(out_root);

            auto* draw = DrawNode::create();
            draw->drawSolidCircle(Vec2(-10, 0), 12, 0, 32, base_color);
            draw_icon(draw, Vec2(-10, 0), 0.78f);
            out_root->addChild(draw);

            out_label = ui_helper::CreateLabel("0", 17.0f, text_color);
            out_label->setAnchorPoint(Vec2(0, 0.5f));
            out_label->setPosition(5, 0);
            out_label->enableShadow(Color4B(0, 0, 0, 255), Size(1, -1), 1);
            out_root->addChild(out_label);
            out_root->setVisible(false);
        };

    buildStatus(poison_root_, poison_label_, Color4F(0.04f, 0.12f, 0.03f, 0.85f),
        Color4B(145, 255, 105, 255), DrawPoisonIcon);
}

// =========================================
// 更新敌人状态图标
// =========================================

void EnemyView::UpdateStatusIcons(
    const EnemySnapshot& enemy)
{
    using namespace cocos2d;

    const bool alive =
        enemy.hp > 0;

    const bool hasBlock =
        alive && enemy.block > 0;

    const bool hasPoison =
        alive && enemy.poison > 0;

    status_root_->setVisible(
        hasPoison);

    // 状态变化时的弹跳动画
    auto updateIcon =
        [](Node* root,
            Label* label,
            int value,
            bool visible)
        {
            const std::string text =
                std::to_string(value);

            const bool changed =
                label->getString() != text;

            root->setVisible(visible);

            label->setString(text);

            if (visible && changed)
            {
                root->stopActionByTag(5101);

                root->setScale(1.0f);

                auto pulse = Sequence::create(

                    EaseSineOut::create(
                        ScaleTo::create(
                            0.10f,
                            1.22f)),

                    EaseBackOut::create(
                        ScaleTo::create(
                            0.18f,
                            1.0f)),

                    nullptr);

                pulse->setTag(5101);

                root->runAction(pulse);
            }
        };

    BattleHUDLayer::RefreshGuard(block_root_, block_label_, hasBlock ? enemy.block : 0);

    updateIcon(
        poison_root_,
        poison_label_,
        enemy.poison,
        hasPoison);

    poison_root_->setPosition(Vec2::ZERO);
}
