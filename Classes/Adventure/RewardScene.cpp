#include "Adventure/RewardScene.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "Adventure/AdventureSceneCommon.h"
#include "Cards/CardFactory.h"
#include "Cards/CardView.h"
#include "Cards/PotionFactory.h"
#include "Cards/Relic.h"
#include "UI/UIHelper.h"
#include "ui/CocosGUI.h"

USING_NS_CC;

namespace {

constexpr const char* kCardPickSfxPath = "ui/button/click.ogg";
constexpr const char* kRelicAtlasPath = "ui/relics/atlas.png";
constexpr const char* kPotionAtlasPath = "ui/potions/atlas.png";
constexpr float kPotionIconWidth = 14.0f;
constexpr float kPotionIconHeight = 16.0f;
// CardView 原始设计尺寸为 500x700，按 0.50 缩放后为 250x350，
// 3 张候选牌加 58px 间距总宽 866px，在 1280x720 画布下居中舒展。
constexpr float kCardViewScale = 0.50f;
constexpr float kOfferCardWidth = 250.0f;
constexpr float kOfferCardHeight = 350.0f;
constexpr float kOfferCardGap = 58.0f;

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

// 缺贴图或测试环境导致 CardView::Create 返回空时的降级矢量卡面。
cocos2d::Node* CreateFallbackOfferCard(
    const RewardCardOption& offer,
    std::function<void(CardId)> on_pick) {
  auto* card_node = cocos2d::Node::create();
  card_node->setContentSize(cocos2d::Size(kOfferCardWidth, kOfferCardHeight));
  card_node->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  const auto accent = CardAccentColor(offer.type);
  auto* draw = cocos2d::DrawNode::create();
  draw->drawSolidRect(cocos2d::Vec2::ZERO,
                      cocos2d::Vec2(kOfferCardWidth, kOfferCardHeight),
                      cocos2d::Color4F(0.12f, 0.16f, 0.25f, 0.96f));
  draw->drawSolidRect(cocos2d::Vec2(0.0f, kOfferCardHeight - 54.0f),
                      cocos2d::Vec2(kOfferCardWidth, kOfferCardHeight), accent);
  draw->drawRect(cocos2d::Vec2::ZERO,
                 cocos2d::Vec2(kOfferCardWidth, kOfferCardHeight),
                 cocos2d::Color4F(0.82f, 0.88f, 0.96f, 0.85f));
  draw->drawSolidCircle(cocos2d::Vec2(28.0f, kOfferCardHeight - 27.0f), 18.0f,
                        0.0f, 24,
                        cocos2d::Color4F(0.95f, 0.72f, 0.16f, 1.0f));
  card_node->addChild(draw, 0);

  auto* cost_label = ui_helper::CreateLabel(
      std::to_string(offer.cost), 18.0f, cocos2d::Color4B(15, 23, 42, 255));
  cost_label->setPosition(cocos2d::Vec2(28.0f, kOfferCardHeight - 27.0f));
  card_node->addChild(cost_label, 1);

  auto* name_label =
      ui_helper::CreateLabel(offer.name, 19.0f, cocos2d::Color4B::WHITE);
  name_label->setPosition(
      cocos2d::Vec2(kOfferCardWidth * 0.5f + 14.0f, kOfferCardHeight - 27.0f));
  card_node->addChild(name_label, 1);

  auto* emblem = cocos2d::DrawNode::create();
  emblem->drawSolidCircle(cocos2d::Vec2(kOfferCardWidth * 0.5f, 214.0f), 36.0f,
                          0.0f, 28, accent);
  card_node->addChild(emblem, 1);

  auto* desc_label = ui_helper::CreateLabel(
      offer.description, 15.0f, cocos2d::Color4B(226, 232, 240, 255));
  desc_label->setDimensions(kOfferCardWidth - 32.0f, 110.0f);
  desc_label->setPosition(cocos2d::Vec2(kOfferCardWidth * 0.5f, 108.0f));
  card_node->addChild(desc_label, 1);

  auto* pick_hint = ui_helper::CreateLabel(
      "点击加入永久牌组", 13.0f, cocos2d::Color4B(74, 222, 128, 255));
  pick_hint->setPosition(cocos2d::Vec2(kOfferCardWidth * 0.5f, 24.0f));
  card_node->addChild(pick_hint, 1);

  auto* btn = cocos2d::ui::Button::create();
  btn->ignoreContentAdaptWithSize(false);
  btn->setContentSize(cocos2d::Size(kOfferCardWidth, kOfferCardHeight));
  btn->setPosition(
      cocos2d::Vec2(kOfferCardWidth * 0.5f, kOfferCardHeight * 0.5f));
  const CardId chosen_id = offer.id;
  btn->addClickEventListener(
      [cb = std::move(on_pick), chosen_id](cocos2d::Ref* /*sender*/) {
        if (cb) {
          cb(chosen_id);
        }
      });
  card_node->addChild(btn, 2);
  return card_node;
}

// 从公共遗物图集（2x2，每格 48x48）裁剪指定遗物图标，缺失时返回 nullptr。
cocos2d::Sprite* CreateRelicAtlasIcon(RelicId relic_id) {
  if (relic_id < 1 || relic_id > 4) {
    return nullptr;
  }
  if (!cocos2d::FileUtils::getInstance()->isFileExist(kRelicAtlasPath)) {
    return nullptr;
  }
  auto* texture =
      cocos2d::Director::getInstance()->getTextureCache()->addImage(
          kRelicAtlasPath);
  if (texture == nullptr) {
    return nullptr;
  }
  texture->setAliasTexParameters();
  const int cell = relic_id - 1;
  const float x = 48.0f * static_cast<float>(cell % 2);
  const float y = 48.0f * static_cast<float>(cell / 2);
  return cocos2d::Sprite::createWithTexture(
      texture, cocos2d::Rect(x, y, 48.0f, 48.0f));
}

// 从公共药水图集（行 0 可用 / 行 1 置灰，单格 14x16 像素）裁剪药水图标，缺失时返回 nullptr。
cocos2d::Sprite* CreatePotionAtlasIcon(PotionId potion_id, bool dimmed,
                                       float pixel_scale) {
  if (potion_id < 1 || !potion_factory::Exists(potion_id)) {
    return nullptr;
  }
  if (!cocos2d::FileUtils::getInstance()->isFileExist(kPotionAtlasPath)) {
    return nullptr;
  }
  auto* texture =
      cocos2d::Director::getInstance()->getTextureCache()->addImage(
          kPotionAtlasPath);
  if (texture == nullptr) {
    return nullptr;
  }
  const int required_width =
      potion_id * static_cast<int>(kPotionIconWidth);
  const int required_height =
      (dimmed ? 2 : 1) * static_cast<int>(kPotionIconHeight);
  if (texture->getPixelsWide() < required_width ||
      texture->getPixelsHigh() < required_height) {
    return nullptr;
  }
  texture->setAliasTexParameters();
  const float scale_factor =
      cocos2d::Director::getInstance()->getContentScaleFactor();
  const float inv_scale = scale_factor > 0.0f ? (1.0f / scale_factor) : 1.0f;
  const cocos2d::Rect rect(
      static_cast<float>(potion_id - 1) * kPotionIconWidth * inv_scale,
      (dimmed ? kPotionIconHeight : 0.0f) * inv_scale,
      kPotionIconWidth * inv_scale, kPotionIconHeight * inv_scale);
  auto* sprite = cocos2d::Sprite::createWithTexture(texture, rect);
  if (sprite != nullptr) {
    sprite->setScale(pixel_scale * scale_factor);
  }
  return sprite;
}

struct PotionDisplayMeta {
  std::string name;
  std::string description;
};

// 通过成员二 PotionFactory 目录查询药水名称与说明，无硬编码文案。
PotionDisplayMeta DescribePotion(PotionId id) {
  if (id == 0) {
    return {"空槽位", "尚未装备药水"};
  }
  for (const auto& info : potion_factory::AllSpecs()) {
    if (info.id == id) {
      return {info.name, info.description};
    }
  }
  return {"未知药水", "无法识别的药水条目"};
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
  if (adventure.Step() == AdventureStep::Camp) {
    data.mode = RewardSceneMode::CampRest;
  } else if (adventure.Step() == AdventureStep::PotionReward) {
    data.mode = RewardSceneMode::PotionReward;
  } else {
    data.mode = RewardSceneMode::CardReward;
  }
  data.hp = adventure.Hero().hp;
  data.max_hp = adventure.MaxHp();
  data.camp_heal_amount = adventure.CampHealAmount();
  data.elite = adventure.Route().CurrentNode().elite;
  data.potion_offer = adventure.CurrentPotionOffer();
  data.potions = adventure.Hero().potions;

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

bool RewardScene::InitWithData(
    const RewardSceneData& data,
    RewardSceneCallbacks callbacks)
{
    if (!Scene::init())
    {
        return false;
    }

    data_ = data;

    callbacks_ = std::move(callbacks);

    const auto visibleSize =
        Director::getInstance()->getVisibleSize();

    const auto origin =
        Director::getInstance()->getVisibleOrigin();

    const bool isCamp =
        data_.mode == RewardSceneMode::CampRest;
    const bool isPotion =
        data_.mode == RewardSceneMode::PotionReward;

    adventure_ui::AddCoverBackground(
        this,
        visibleSize,
        origin,
        isCamp ? "res/backgrounds/camp.png" : "res/backgrounds/harbor.png",
        Color4B(10, 18, 32, 255),
        Color4B(3, 8, 18, isCamp ? 30 : 150));

    if (isCamp)
    {
        BuildCampRestView(visibleSize, origin);
    }
    else if (isPotion)
    {
        BuildPotionRewardView(visibleSize, origin);
    }
    else
    {
        BuildCardRewardView(visibleSize, origin);
    }

    adventure_ui::CreateReturnMenuButton(
        this,
        visibleSize,
        origin,
        "确定要放弃当前冒险并返回主菜单吗？",
        callbacks_.on_return_menu,
        10);

    return true;
}

void RewardScene::BuildCardRewardView(
    const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin)
{
    const float centerX =
        origin.x + visible_size.width * 0.5f;

    const float top =
        origin.y + visible_size.height;

    // =====================================
    // 1. 胜利标题
    // =====================================

    auto title = ui_helper::CreateLabel(
        data_.elite ? "精英战胜利" : "战斗胜利",
        44,
        Color4B(255, 218, 135, 255));

    title->setPosition(
        Vec2(centerX, top - 62));

    title->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(3, -3),
        3);

    title->setScale(0.8f);

    addChild(title, 5);

    title->runAction(
        EaseBackOut::create(
            ScaleTo::create(
                0.40f,
                1.0f)));

    // =====================================
    // 2. 金色标题装饰
    // =====================================

    auto decoration = DrawNode::create();

    const Color4F gold(
        0.90f,
        0.72f,
        0.36f,
        0.95f);

    const float titleY = top - 62;

    decoration->drawSegment(
        Vec2(centerX - 350, titleY),
        Vec2(centerX - 135, titleY),
        1.0f,
        gold);

    decoration->drawSegment(
        Vec2(centerX + 135, titleY),
        Vec2(centerX + 350, titleY),
        1.0f,
        gold);

    auto diamond =
        [decoration, gold](float x, float y)
        {
            Vec2 points[] =
            {
                Vec2(x, y + 6),
                Vec2(x + 5, y),
                Vec2(x, y - 6),
                Vec2(x - 5, y)
            };

            decoration->drawSolidPoly(
                points,
                4,
                gold);
        };

    diamond(centerX - 135, titleY);
    diamond(centerX + 135, titleY);

    addChild(decoration, 3);

    // =====================================
    // 3. 奖励提示
    // =====================================

    auto hint = ui_helper::CreateLabel(
        data_.elite ? "选牌或跳过后，均可领取一份哨站补给" : "选择一张卡牌加入牌组",
        21,
        Color4B(220, 230, 240, 255));

    hint->setPosition(
        Vec2(centerX, top - 114));

    hint->enableShadow(
        Color4B(0, 0, 0, 220),
        Size(2, -2),
        1);

    addChild(hint, 4);

    // =====================================
    // 4. 左上角生命条
    // =====================================

    auto hpDraw = DrawNode::create();

    const float hpX = origin.x + 38;
    const float hpY = top - 45;
    const float hpWidth = 190;

    const float ratio =
        data_.max_hp > 0
        ? std::clamp(
            static_cast<float>(data_.hp) /
            static_cast<float>(data_.max_hp),
            0.0f,
            1.0f)
        : 0.0f;

    // 生命条背景
    hpDraw->drawSolidRect(
        Vec2(hpX, hpY - 12),
        Vec2(hpX + hpWidth, hpY + 12),
        Color4F(0.03f, 0.06f, 0.08f, 0.95f));

    // 边框
    hpDraw->drawRect(
        Vec2(hpX, hpY - 12),
        Vec2(hpX + hpWidth, hpY + 12),
        gold);

    if (ratio > 0.0f)
    {
        hpDraw->drawSolidRect(
            Vec2(hpX + 3, hpY - 9),
            Vec2(
                hpX + 3 + (hpWidth - 6) * ratio,
                hpY + 9),
            Color4F(0.15f, 0.72f, 0.42f, 1.0f));
    }

    addChild(hpDraw, 3);

    auto hpLabel = ui_helper::CreateLabel(
        "生命 " +
        std::to_string(data_.hp) +
        " / " +
        std::to_string(data_.max_hp),
        16,
        Color4B::WHITE);

    hpLabel->setPosition(
        Vec2(hpX + hpWidth * 0.5f, hpY));

    hpLabel->enableShadow(
        Color4B::BLACK,
        Size(1, -1),
        1);

    addChild(hpLabel, 4);

    // =====================================
    // 5. 计算奖励卡牌排列位置
    // =====================================

    const std::size_t count =
        data_.card_offers.size();

    const float totalWidth =
        static_cast<float>(count) *
        kOfferCardWidth +

        static_cast<float>(
            count > 0 ? count - 1 : 0) *
        kOfferCardGap;

    const float startX =
        centerX - totalWidth * 0.5f +
        kOfferCardWidth * 0.5f;

    const float cardY =
        origin.y + visible_size.height * 0.49f;

    // =====================================
    // 6. 保留原来的领牌逻辑
    // =====================================

    auto handlePick =
        [this](CardId chosenId)
        {
            ui_helper::PlaySfx(kCardPickSfxPath);

            if (callbacks_.on_pick_card)
            {
                callbacks_.on_pick_card(chosenId);
            }
        };

    // =====================================
    // 7. 创建奖励卡牌
    // =====================================

    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& offer =
            data_.card_offers[i];

        const float x =
            startX +
            static_cast<float>(i) *
            (kOfferCardWidth + kOfferCardGap);

        // 单独创建动画容器
        // 不干扰 CardView 自身的交互
        auto holder = Node::create();

        holder->setPosition(
            Vec2(x, cardY - 70));

        holder->setScale(0.82f);

        holder->setCascadeOpacityEnabled(true);

        holder->setOpacity(0);

        holder->setVisible(false);

        addChild(holder, 4);

        // 卡牌底部阴影
        auto shadow = DrawNode::create();

        shadow->drawSolidCircle(
            Vec2::ZERO,
            115,
            0,
            48,
            Color4F(0, 0, 0, 0.42f));

        shadow->setScaleY(0.12f);

        shadow->setPosition(
            Vec2(0, -181));

        holder->addChild(shadow, -1);

        // 使用现有 CardView
        Node* card = CardView::Create(
            offer.id,
            false,
            handlePick);

        if (card)
        {
            card->setScale(kCardViewScale);
        }
        else
        {
            // 素材缺失时保留降级卡面
            card = CreateFallbackOfferCard(
                offer,
                handlePick);
        }

        if (!card)
        {
            holder->removeFromParent();

            continue;
        }

        card->setPosition(Vec2::ZERO);

        holder->addChild(card, 1);

        // =====================================
        // 卡牌依次入场
        // =====================================

        const float delay =
            0.12f +
            static_cast<float>(i) * 0.13f;

        auto appear = Sequence::create(

            DelayTime::create(delay),

            Show::create(),

            Spawn::create(

                EaseBackOut::create(
                    MoveTo::create(
                        0.36f,
                        Vec2(x, cardY))),

                EaseBackOut::create(
                    ScaleTo::create(
                        0.36f,
                        1.0f)),

                FadeIn::create(0.25f),

                nullptr),

            nullptr);

        holder->runAction(appear);
    }

    // =====================================
    // 8. 空奖励提示
    // =====================================

    if (count == 0)
    {
        auto emptyLabel =
            ui_helper::CreateLabel(
                "本次没有可领取的卡牌",
                22,
                Color4B(215, 225, 235, 255));

        emptyLabel->setPosition(
            Vec2(centerX, cardY));

        addChild(emptyLabel, 4);
    }

    // =====================================
    // 9. 跳过奖励
    // =====================================

    auto skipButton = ui_helper::CreateButton(
        count == 0 ? "继续冒险" : "跳过奖励",
        Size(205, 55),

        [this]()
        {
            if (callbacks_.on_skip_card)
            {
                callbacks_.on_skip_card();
            }
        });

    skipButton->setPosition(
        Vec2(centerX, origin.y + 78));

    addChild(skipButton, 5);
}

void RewardScene::BuildCampRestView(
    const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin)
{
    // =====================================
    // 1. 右侧营地操作面板
    // =====================================

    const float panelX =
        origin.x + visible_size.width * 0.725f;

    const float panelY =
        origin.y + visible_size.height * 0.50f;

    const float panelWidth = 540.0f;
    const float panelHeight = 560.0f;

    auto panel = Node::create();

    panel->setPosition(
        Vec2(panelX + 45, panelY));

    addChild(panel, 3);

    // 面板入场动画
    panel->runAction(
        EaseSineOut::create(
            MoveTo::create(
                0.38f,
                Vec2(panelX, panelY))));

    auto frame = DrawNode::create();

    const float halfW = panelWidth * 0.5f;
    const float halfH = panelHeight * 0.5f;

    const Color4F gold(
        0.78f, 0.62f, 0.35f, 0.95f);

    // =====================================
    // 2. 切角面板
    // =====================================

    adventure_ui::DrawChamferedPanel(
        frame, halfW, halfH, 18.0f,
        Color4F(0.025f, 0.050f, 0.085f, 0.88f), gold, true);

    // 标题分隔线
    frame->drawSegment(
        Vec2(-220, 166),
        Vec2(220, 166),
        0.8f,
        gold);

    // 遗物区域分隔线
    frame->drawSegment(
        Vec2(-220, 20),
        Vec2(220, 20),
        0.8f,
        Color4F(
            0.60f,
            0.50f,
            0.30f,
            0.70f));

    panel->addChild(frame, 0);

    // =====================================
    // 3. 营地标题
    // =====================================

    auto title = ui_helper::CreateLabel(
        data_.elite ? "哨站补给" : "灯塔营地",
        36,
        Color4B(255, 221, 148, 255));

    title->setPosition(0, 235);

    title->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    panel->addChild(title, 2);

    auto subtitle = ui_helper::CreateLabel(
        data_.elite ? "精英战利品 · 回复生命或带走一件遗物" : "休整或领取一件遗物，只能选择一项",
        16,
        Color4B(200, 215, 230, 255));

    subtitle->setPosition(0, 193);

    panel->addChild(subtitle, 2);

    // =====================================
    // 4. 当前生命条
    // =====================================

    const float hpWidth = 380.0f;

    const float ratio =
        data_.max_hp > 0
        ? std::clamp(
            static_cast<float>(data_.hp) /
            static_cast<float>(data_.max_hp),
            0.0f,
            1.0f)
        : 0.0f;

    auto hpDraw = DrawNode::create();

    hpDraw->drawSolidRect(
        Vec2(-hpWidth * 0.5f, 111),
        Vec2(hpWidth * 0.5f, 137),
        Color4F(0.03f, 0.08f, 0.09f, 1.0f));

    hpDraw->drawRect(
        Vec2(-hpWidth * 0.5f, 111),
        Vec2(hpWidth * 0.5f, 137),
        gold);

    const float left =
        -hpWidth * 0.5f + 3.0f;

    const float usableWidth =
        hpWidth - 6.0f;

    if (ratio > 0.0f)
    {
        hpDraw->drawSolidRect(
            Vec2(left, 114),
            Vec2(
                left + usableWidth * ratio,
                134),
            Color4F(
                0.12f,
                0.70f,
                0.40f,
                1.0f));
    }

    // =====================================
    // 5. 预计恢复生命值
    // =====================================

    const int missingHp =
        std::max(
            0,
            data_.max_hp - data_.hp);

    const int actualHeal =
        std::max(
            0,
            std::min(
                missingHp,
                data_.camp_heal_amount));

    // 使用浅绿色显示休整后可恢复的部分
    if (actualHeal > 0 && data_.max_hp > 0)
    {
        const float afterRatio =
            std::clamp(
                static_cast<float>(
                    data_.hp + actualHeal) /
                static_cast<float>(data_.max_hp),
                0.0f,
                1.0f);

        hpDraw->drawSolidRect(
            Vec2(
                left + usableWidth * ratio,
                114),

            Vec2(
                left + usableWidth * afterRatio,
                134),

            Color4F(
                0.56f,
                1.0f,
                0.66f,
                0.55f));
    }

    panel->addChild(hpDraw, 1);

    auto hpText = ui_helper::CreateLabel(
        "生命 " +
        std::to_string(data_.hp) +
        " / " +
        std::to_string(data_.max_hp),
        17,
        Color4B::WHITE);

    hpText->setPosition(0, 124);

    hpText->enableShadow(
        Color4B::BLACK,
        Size(1, -1),
        1);

    panel->addChild(hpText, 2);

    // =====================================
    // 6. 休整按钮
    // =====================================

    std::string healText;

    if (actualHeal > 0)
    {
        healText =
            "休整    恢复 " +
            std::to_string(actualHeal) +
            " 点生命";
    }
    else if (data_.relic_offers.empty())
    {
        healText = "继续冒险";
    }
    else
    {
        healText = "生命已满";
    }

    auto healButton = ui_helper::CreateButton(
        healText,
        Size(330, 55),

        [this]()
        {
            if (callbacks_.on_camp_heal)
            {
                callbacks_.on_camp_heal();
            }
        });

    healButton->setPosition(Vec2(0, 69));

    // 满血且还有遗物可领取时禁用回血按钮
    // 避免同时满血且无遗物时无法离开营地
    const bool canRest =
        actualHeal > 0 ||
        data_.relic_offers.empty();

    healButton->setEnabled(canRest);

    healButton->setBright(canRest);

    healButton->setOpacity(
        canRest ? 255 : 140);

    panel->addChild(healButton, 3);

    // =====================================
    // 7. 遗物区域标题
    // =====================================

    auto relicTitle = ui_helper::CreateLabel(
        data_.elite ? "缴获的遗物" : "营地遗物",
        21,
        Color4B(255, 215, 135, 255));

    relicTitle->setPosition(0, -8);

    panel->addChild(relicTitle, 2);

    // =====================================
    // 8. 如果已经拥有全部营地遗物
    // =====================================

    if (data_.relic_offers.empty())
    {
        auto emptyText =
            ui_helper::CreateLabel(
                "已获得全部营地遗物",
                20,
                Color4B(170, 190, 205, 255));

        emptyText->setPosition(0, -130);

        panel->addChild(emptyText, 2);

        return;
    }

    // =====================================
    // 9. 创建遗物选项
    // =====================================

    for (std::size_t i = 0;
        i < data_.relic_offers.size();
        ++i)
    {
        const auto& relic =
            data_.relic_offers[i];

        const RelicId chosenId =
            relic.id;

        const float rowY =
            -85.0f -
            static_cast<float>(i) * 108.0f;

        auto row = Node::create();

        row->setPosition(0, rowY);

        panel->addChild(row, 3);

        // 遗物背景
        auto rowBackground = DrawNode::create();

        rowBackground->drawSolidRect(
            Vec2(-235, -45),
            Vec2(235, 45),
            Color4F(
                0.065f,
                0.115f,
                0.155f,
                0.95f));

        rowBackground->drawRect(
            Vec2(-235, -45),
            Vec2(235, 45),
            Color4F(
                0.42f,
                0.49f,
                0.50f,
                0.85f));

        row->addChild(rowBackground, 0);

        // =====================================
        // 遗物图标底座
        // =====================================

        auto iconBase = DrawNode::create();

        iconBase->drawSolidCircle(
            Vec2::ZERO,
            31,
            0,
            48,
            Color4F(
                0.025f,
                0.045f,
                0.075f,
                1.0f));

        iconBase->drawCircle(
            Vec2::ZERO,
            31,
            0,
            48,
            false,
            gold);

        iconBase->setPosition(-192, 0);

        row->addChild(iconBase, 1);

        // 使用已有遗物图集
        auto icon =
            CreateRelicAtlasIcon(relic.id);

        if (icon)
        {
            icon->setPosition(-192, 0);

            icon->setScale(1.05f);

            row->addChild(icon, 2);

            // 遗物轻微漂浮
            auto floating = Sequence::create(

                EaseSineInOut::create(
                    MoveBy::create(
                        1.2f,
                        Vec2(0, 3))),

                EaseSineInOut::create(
                    MoveBy::create(
                        1.2f,
                        Vec2(0, -3))),

                nullptr);

            icon->runAction(
                RepeatForever::create(floating));
        }
        else
        {
            auto fallbackIcon =
                ui_helper::CreateLabel(
                    "?",
                    28,
                    Color4B(255, 220, 150, 255));

            fallbackIcon->setPosition(-192, 0);

            row->addChild(fallbackIcon, 2);
        }

        // =====================================
        // 遗物名称
        // =====================================

        auto name = ui_helper::CreateLabel(
            relic.name,
            19,
            Color4B(255, 218, 140, 255));

        name->setAnchorPoint(
            Vec2(0.0f, 0.5f));

        name->setPosition(-145, 20);

        row->addChild(name, 2);

        // =====================================
        // 遗物效果
        // =====================================

        auto description =
            ui_helper::CreateLabel(
                relic.description,
                14,
                Color4B(210, 225, 238, 255));

        description->setAnchorPoint(
            Vec2(0.0f, 0.5f));

        description->setDimensions(
            240,
            46);

        description->setAlignment(
            TextHAlignment::LEFT,
            TextVAlignment::CENTER);

        description->setPosition(-145, -13);

        row->addChild(description, 2);

        // =====================================
        // 领取按钮
        // =====================================

        auto pickButton =
            ui_helper::CreateButton(
                "领取",
                Size(108, 44),

                [this, chosenId]()
                {
                    if (callbacks_.on_camp_relic)
                    {
                        callbacks_.on_camp_relic(
                            chosenId);
                    }
                });

        pickButton->setPosition(Vec2(165, 0));

        row->addChild(pickButton, 3);
    }
}

void RewardScene::BuildPotionRewardView(
    const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin)
{
    const float centerX = origin.x + visible_size.width * 0.5f;
    const float centerY = origin.y + visible_size.height * 0.5f;
    const Color4F accent(0.32f, 0.85f, 0.72f, 0.95f);
    const Color4F gold(0.84f, 0.69f, 0.38f, 0.95f);

    auto panel = Node::create();
    panel->setPosition(Vec2(centerX, centerY));
    addChild(panel, 3);

    auto frame = DrawNode::create();
    adventure_ui::DrawChamferedPanel(
        frame, 420.0f, 282.0f, 18.0f,
        Color4F(0.03f, 0.07f, 0.11f, 0.92f), accent, true);
    frame->drawSegment(Vec2(-360, 158), Vec2(360, 158), 0.9f, accent);
    panel->addChild(frame, 0);

    const auto offered = DescribePotion(data_.potion_offer);
    const bool has_empty = std::any_of(
        data_.potions.begin(), data_.potions.end(),
        [](PotionId id) { return id == 0; });

    auto title = ui_helper::CreateLabel(
        "精英药水战利品", 34, Color4B(140, 245, 215, 255));
    title->setPosition(Vec2(0, 232));
    panel->addChild(title, 2);

    auto subtitle = ui_helper::CreateLabel(
        has_empty ? "选择任意空槽位收下药水，或放弃进入哨站补给"
                  : "药水槽已满：点击任一槽位确认替换，或放弃新药水",
        16, Color4B(205, 224, 236, 255));
    subtitle->setPosition(Vec2(0, 188));
    panel->addChild(subtitle, 2);

    // 候选药水横幅（含图集图标底座与说明）
    auto offerBanner = DrawNode::create();
    offerBanner->drawSolidRect(
        Vec2(-340, 82), Vec2(340, 144),
        Color4F(0.05f, 0.12f, 0.18f, 0.92f));
    offerBanner->drawRect(
        Vec2(-340, 82), Vec2(340, 144), gold);
    offerBanner->drawSolidCircle(
        Vec2(-296, 113), 24, 0, 36,
        Color4F(0.025f, 0.055f, 0.09f, 1.0f));
    offerBanner->drawCircle(
        Vec2(-296, 113), 24, 0, 36, false, gold);
    panel->addChild(offerBanner, 1);

    if (auto* offerIcon = CreatePotionAtlasIcon(data_.potion_offer, false, 2.2f))
    {
        offerIcon->setPosition(Vec2(-296, 113));
        panel->addChild(offerIcon, 2);
    }
    else
    {
        auto fallback = ui_helper::CreateLabel(
            "?", 24, Color4B(255, 224, 150, 255));
        fallback->setPosition(Vec2(-296, 113));
        panel->addChild(fallback, 2);
    }

    auto offerName = ui_helper::CreateLabel(
        "获得候选：" + offered.name,
        19, Color4B(255, 224, 150, 255));
    offerName->setAnchorPoint(Vec2(0.0f, 0.5f));
    offerName->setPosition(Vec2(-258, 125));
    panel->addChild(offerName, 2);

    auto offerDesc = ui_helper::CreateLabel(
        offered.description, 15, Color4B(212, 228, 238, 255));
    offerDesc->setAnchorPoint(Vec2(0.0f, 0.5f));
    offerDesc->setPosition(Vec2(-258, 99));
    panel->addChild(offerDesc, 2);

    for (int slot = 0; slot < config::kPotionSlotCount; ++slot)
    {
        const PotionId existing = data_.potions[static_cast<std::size_t>(slot)];
        const auto existing_meta = DescribePotion(existing);
        const float x = (static_cast<float>(slot) - 1.0f) * 250.0f;
        const bool can_pick = (existing == 0) || !has_empty;

        auto cardDraw = DrawNode::create();
        cardDraw->drawSolidRect(
            Vec2(x - 108, -158), Vec2(x + 108, 66),
            Color4F(0.06f, 0.11f, 0.17f, 0.95f));
        cardDraw->drawRect(
            Vec2(x - 108, -158), Vec2(x + 108, 66),
            can_pick ? accent : Color4F(0.40f, 0.45f, 0.52f, 0.70f));
        cardDraw->drawSolidCircle(
            Vec2(x, -2), 24, 0, 36,
            Color4F(0.03f, 0.06f, 0.10f, 1.0f));
        cardDraw->drawCircle(
            Vec2(x, -2), 24, 0, 36, false,
            existing == 0 ? Color4F(0.35f, 0.55f, 0.62f, 0.85f)
                          : (can_pick ? gold : Color4F(0.45f, 0.50f, 0.56f, 0.80f)));
        if (existing == 0)
        {
            const Vec2 diamond[] = {
                Vec2(x, 4), Vec2(x + 6, -2), Vec2(x, -8), Vec2(x - 6, -2)
            };
            cardDraw->drawPoly(
                diamond, 4, true, Color4F(0.55f, 0.80f, 0.78f, 0.90f));
        }
        panel->addChild(cardDraw, 1);

        if (existing != 0)
        {
            if (auto* slotIcon = CreatePotionAtlasIcon(existing, !can_pick, 2.2f))
            {
                slotIcon->setPosition(Vec2(x, -2));
                panel->addChild(slotIcon, 2);
            }
            else
            {
                auto fallback = ui_helper::CreateLabel(
                    "药", 20, Color4B(255, 214, 140, 255));
                fallback->setPosition(Vec2(x, -2));
                panel->addChild(fallback, 2);
            }
        }

        auto slotTitle = ui_helper::CreateLabel(
            "槽位 " + std::to_string(slot + 1) + " · " + existing_meta.name,
            16.5f, existing == 0 ? Color4B(145, 240, 200, 255)
                                 : Color4B(255, 214, 140, 255));
        slotTitle->setPosition(Vec2(x, 42));
        panel->addChild(slotTitle, 2);

        auto slotDesc = ui_helper::CreateLabel(
            existing_meta.description, 13.5f, Color4B(205, 220, 232, 255));
        slotDesc->setDimensions(194, 48);
        slotDesc->setPosition(Vec2(x, -60));
        panel->addChild(slotDesc, 2);

        const std::string btn_label =
            existing == 0 ? "放入空槽" : (has_empty ? "请优先选空槽" : "替换此槽");
        auto btn = ui_helper::CreateButton(
            btn_label, Size(176, 42),
            [this, slot, existing, has_empty, offered, existing_meta]() {
                if (has_empty && existing != 0)
                {
                    ui_helper::ShowToast(this, "仍有空槽位，请先放入空槽", true);
                    return;
                }
                if (!has_empty && existing != 0)
                {
                    ui_helper::ShowConfirmDialog(
                        this,
                        "确认替换药水",
                        "确定用「" + offered.name + "」替换槽位 " +
                            std::to_string(slot + 1) + " 中的「" +
                            existing_meta.name + "」吗？",
                        [this, slot]() {
                            ui_helper::PlaySfx(kCardPickSfxPath);
                            if (callbacks_.on_take_potion)
                            {
                                callbacks_.on_take_potion(slot);
                            }
                        });
                    return;
                }
                ui_helper::PlaySfx(kCardPickSfxPath);
                if (callbacks_.on_take_potion)
                {
                    callbacks_.on_take_potion(slot);
                }
            });
        if (!can_pick)
        {
            btn->setOpacity(145);
        }
        btn->setPosition(Vec2(x, -122));
        panel->addChild(btn, 3);
    }

    auto skipBtn = ui_helper::CreateButton(
        "放弃药水", Size(210, 50), [this]() {
            if (callbacks_.on_skip_potion)
            {
                callbacks_.on_skip_potion();
            }
        });
    skipBtn->setPosition(Vec2(0, -216));
    panel->addChild(skipBtn, 3);
}
