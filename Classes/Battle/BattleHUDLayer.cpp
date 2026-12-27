#include "BattleHUDLayer.h"
#include "UI/UIHelper.h"
#include "DeckPile.h"
#include "Cards/CardView.h"
#include "Cards/Character.h"
#include "ui/UILayout.h"
#include <algorithm>  // 最大值、最小值及数值范围限制
#include <string>     // 字符串处理与数值转换
#include <utility>    // 移动语义，转移回调函数
#include <cmath>      // 三角函数及动画相关数学计算

USING_NS_CC;

namespace {
    const Rect panel(106, 48, 1068, 624);
    const Rect viewport(134, 86, 1012, 478);
    const Rect closeHit(1062, 584, 94, 66);
    const Color4B pileGold(251, 218, 148, 255);
    const Color4B pale(192, 211, 231, 255);
    constexpr int columns = 5;
    constexpr float rowStep = 238;
    constexpr float cardHeight = 222;
}

/**
 * 牌堆查看面板类。
 *
 * 继承自 cocos2d::Layer，负责抽牌堆和弃牌堆的卡牌展示、
 * 网格布局、滚动浏览及卡牌放大预览。
 *
 * 作为 BattleHUDLayer 的私有嵌套类，封装牌堆浏览的具体实现。
 * 通过保存卡牌编号副本实现只读展示，避免影响实际战斗数据。
 * 使用回调函数通知外部面板关闭事件，降低组件间的耦合。
 */
class BattleHUDLayer::PilePanel final : public cocos2d::Layer
{
public:
    // Cocos2d-x 对象创建宏
    CREATE_FUNC(PilePanel);

    // 重写父类初始化函数
    bool init() override;

    // 面板的打开与关闭
    void Open(PileType type, const std::vector<CardId>& cards);
    void Close();

    // 查询面板是否处于打开状态
    bool IsOpen() const { return open_; }

    // 设置面板关闭时的回调函数
    void SetOnClose(std::function<void()> callback);

private:
    // 卡牌网格布局
    void RebuildGrid();

    // 卡牌放大预览的显示与隐藏
    void ShowPreview(CardId id);
    void HidePreview();

    // 卡牌列表滚动
    void ScrollBy(float distance);

    // 卡牌点击命中检测与坐标转换
    int Hit(const cocos2d::Vec2& point) const;
    cocos2d::Vec2 Local(const cocos2d::Vec2& world) const;

    // 面板关闭回调
    std::function<void()> on_close_;

    // 当前展示的卡牌编号列表
    std::vector<CardId> cards_;

    // 卡牌中心坐标，用于点击区域判定
    std::vector<cocos2d::Vec2> centers_;

    // 卡牌网格节点与放大预览节点
    cocos2d::Node* grid_ = nullptr;
    cocos2d::Node* preview_ = nullptr;

    // 面板标题、操作提示、卡牌数量及空牌堆提示
    cocos2d::Label* title_ = nullptr;
    cocos2d::Label* hint_ = nullptr;
    cocos2d::Label* count_ = nullptr;
    cocos2d::Label* empty_ = nullptr;

    // 滚动条绘制节点
    cocos2d::DrawNode* bar_ = nullptr;

    // 当前查看的牌堆类型
    PileType type_ = PileType::Draw;

    // 当前预览的卡牌编号，0 表示未预览
    CardId preview_id_ = 0;

    // 当前滚动偏移量与最大滚动距离
    float scroll_ = 0, max_scroll_ = 0;

    // 面板打开状态与触摸移动标记
    bool open_ = false, moved_ = false;

    // 当前触摸点编号，-1 表示无活动触摸点
    int finger_ = -1;
};

Vec2 BattleHUDLayer::PilePanel::Local(const Vec2& world) const
{
    return convertToNodeSpace(world);
}

bool BattleHUDLayer::PilePanel::init()
{
    if (!Layer::init()) return false;
    setVisible(false);
    addChild(LayerColor::create(Color4B(2, 6, 14, 195), 1280, 720));
    auto* frame = DrawNode::create();
    addChild(frame, 1);
    frame->drawSolidRect(Vec2(106, 48), Vec2(1174, 672), Color4F(.046f, .078f, .13f, .99f));
    const Color4F line(.81f, .65f, .37f, 1);
    frame->drawRect(Vec2(106, 48), Vec2(1174, 672), line);
    frame->drawRect(Vec2(111, 53), Vec2(1169, 667), Color4F(.44f, .35f, .22f, 1));
    frame->drawSegment(Vec2(135, 573), Vec2(1145, 573), .8f, line);
    frame->drawRect(Vec2(1071, 599), Vec2(1147, 635), line);
    auto label = [this](const char* text, float size, const Vec2& pos,
        const Color4B& color) {
            auto* l = ui_helper::CreateLabel(text, size, color);
            l->setPosition(pos);
            addChild(l, 3);
            return l;
        };
    title_ = label("", 28, Vec2(640, 637), pileGold);
    hint_ = label("", 16, Vec2(640, 598), pale);
    count_ = label("", 19, Vec2(209, 617), pileGold);
    label("关闭", 18, Vec2(1109, 617), pileGold);
    label("滚轮或拖动浏览    ·    悬停或轻点放大    ·    Esc 关闭", 15, Vec2(640, 69), pale);
    empty_ = label("", 24, Vec2(640, 327), pale);
    auto* clip = ui::Layout::create();
    clip->setAnchorPoint(Vec2::ZERO);
    clip->setPosition(viewport.origin);
    clip->setContentSize(viewport.size);
    clip->setClippingEnabled(true);
    clip->setClippingType(ui::Layout::ClippingType::SCISSOR);
    clip->setTouchEnabled(false);
    addChild(clip, 2);
    grid_ = Node::create();
    clip->addChild(grid_);
    bar_ = DrawNode::create();
    addChild(bar_, 4);
    preview_ = Node::create();
    addChild(preview_, 5);

    // 同一监听器负责遮罩和滚动，避免触摸穿透到手牌或结束回合按钮。
    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* t, Event*) {
        if (!open_) return false;
        if (finger_ < 0) { finger_ = t->getID(); moved_ = false; }
        return true;
        };
    touch->onTouchMoved = [this](Touch* t, Event*) {
        if (!open_ || t->getID() != finger_) return;
        const auto start = Local(t->getStartLocation());
        const auto now = Local(t->getLocation());
        if (start.distance(now) > 10) moved_ = true;
        if (moved_ && viewport.containsPoint(start))
            ScrollBy(now.y - Local(t->getPreviousLocation()).y);
        };
    touch->onTouchEnded = [this](Touch* t, Event*) {
        if (!open_ || t->getID() != finger_) return;
        finger_ = -1;
        const auto pt = Local(t->getLocation());
        if (moved_ || pt.distance(Local(t->getStartLocation())) > 10) return;
        if (closeHit.containsPoint(pt) || !panel.containsPoint(pt)) { Close(); return; }
        int i = Hit(pt);
        if (i < 0 || preview_id_ == cards_[i]) HidePreview();
        else ShowPreview(cards_[i]);
        };
    touch->onTouchCancelled = [this](Touch* t, Event*) {
        if (finger_ == t->getID()) finger_ = -1;
        };
    auto* dispatcher = getEventDispatcher();
    dispatcher->addEventListenerWithSceneGraphPriority(touch, this);
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
        if (!open_) return;
        e->stopPropagation();
        if (finger_ >= 0) return;
        int i = Hit(Local(Vec2(e->getCursorX(), e->getCursorY())));
        if (i < 0) HidePreview();
        else ShowPreview(cards_[i]);
        };
    mouse->onMouseScroll = [this](EventMouse* e) {
        if (!open_) return;
        e->stopPropagation();
        ScrollBy(e->getScrollY() * 64.0f);
        };
    dispatcher->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* keys = EventListenerKeyboard::create();
    keys->onKeyPressed = [this](EventKeyboard::KeyCode k, Event* e) {
        if (!open_) return;
        e->stopPropagation();
        if (k == EventKeyboard::KeyCode::KEY_ESCAPE) Close();
        };
    dispatcher->addEventListenerWithSceneGraphPriority(keys, this);
    return true;
}

void BattleHUDLayer::PilePanel::SetOnClose(std::function<void()> callback)
{
    on_close_ = std::move(callback);
}

void BattleHUDLayer::PilePanel::Open(PileType type, const std::vector<CardId>& cards)
{
    if (open_) return;
    cards_ = cards;
    type_ = type;
    const bool draw = type_ == PileType::Draw;
    title_->setString(draw ? "抽牌堆" : "弃牌堆");
    hint_->setString(draw ? "按卡牌编号排列，非抽取顺序" : "最近弃置的卡牌排在最前");
    count_->setString("共 " + std::to_string(cards_.size()) + " 张");
    empty_->setString(draw ? "抽牌堆为空" : "弃牌堆为空");
    empty_->setVisible(cards_.empty());
    RebuildGrid();
    open_ = true;
    setVisible(true);
}

void BattleHUDLayer::PilePanel::RebuildGrid()
{
    grid_->removeAllChildren();
    centers_.clear();
    const int n = static_cast<int>(cards_.size());
    const int rows = (n + columns - 1) / columns;
    max_scroll_ = std::max(0.f, rows * rowStep - viewport.size.height);
    scroll_ = 0;
    ScrollBy(0);
    for (int i = 0; i < n; ++i)
    {
        int row = i / columns;
        int inRow = std::min(columns, n - row * columns);
        Vec2 center(viewport.size.width * .5f + (i % columns - (inRow - 1) * .5f) * 196,
            viewport.size.height - rowStep * (row + .5f));
        centers_.push_back(center);
        auto* card = CardView::Create(cards_[i], false, nullptr);
        if (card)
        {
            card->setScale(cardHeight / card->getContentSize().height);
            card->setPosition(center);
            grid_->addChild(card);
        }
        else
        {
            auto* fallback = ui_helper::CreateLabel("卡牌 #" + std::to_string(cards_[i]), 18, pileGold);
            fallback->setPosition(center);
            grid_->addChild(fallback);
        }
    }
}

int BattleHUDLayer::PilePanel::Hit(const Vec2& point) const
{
    if (!viewport.containsPoint(point)) return -1;
    auto p = point - viewport.origin - grid_->getPosition();
    for (size_t i = 0; i < centers_.size(); ++i)
    {
        auto delta = p - centers_[i];
        if (std::abs(delta.x) <= 79 && std::abs(delta.y) <= cardHeight * .5f)
            return static_cast<int>(i);
    }
    return -1;
}

void BattleHUDLayer::PilePanel::ScrollBy(float distance)
{
    HidePreview();
    scroll_ = std::clamp(scroll_ + distance, 0.f, max_scroll_);
    grid_->setPositionY(scroll_);
    bar_->clear();
    if (max_scroll_ <= 0) return;
    float h = viewport.size.height;
    float thumb = std::max(26.f, h * h / (h + max_scroll_));
    float top = viewport.getMaxY() - (h - thumb) * scroll_ / max_scroll_;
    bar_->drawSolidRect(Vec2(1151, top - thumb), Vec2(1155, top), Color4F(.86f, .7f, .4f, 1));
}

void BattleHUDLayer::PilePanel::ShowPreview(CardId id)
{
    if (preview_id_ == id) return;
    HidePreview();
    auto* card = CardView::Create(id, false, nullptr);
    if (!card) return;
    preview_id_ = id;
    auto* shade = LayerColor::create(Color4B(0, 0, 0, 140), 1280, 720);
    preview_->addChild(shade);
    card->setScale(490.f / card->getContentSize().height);
    card->setPosition(Vec2(640, 350));
    preview_->addChild(card, 1);
}

void BattleHUDLayer::PilePanel::HidePreview()
{
    if (!preview_id_) return;
    preview_->removeAllChildren();
    preview_id_ = 0;
}

void BattleHUDLayer::PilePanel::Close()
{
    if (!open_) return;
    open_ = false;
    finger_ = -1;
    setVisible(false);
    HidePreview();
    grid_->removeAllChildren();
    cards_.clear();
    centers_.clear();
    if (on_close_) on_close_();
}



namespace
{
    // 粒子集中在一张画布绘制。用独立时间相位，不消耗战斗随机数。
    void AddPileMotes(Node* hud, Label* count, bool drawPile)
    {
        auto* fx = DrawNode::create();
        fx->setPosition(count->getPosition());
        hud->addChild(fx, 3);
        const Color4F tint = drawPile ? Color4F(0.21f, 0.78f, 1.f, 1.f)
            : Color4F(1.f, 0.53f, 0.16f, 1.f);
        const Color4F core = drawPile ? Color4F(.83f, .98f, 1.f, 1.f)
            : Color4F(1.f, .91f, .57f, 1.f);
        fx->schedule([fx, count, drawPile, tint, core,
            t = 0.f, burst = 0.f, last = std::string()](float dt) mutable {
                t += dt;
                const auto& now = count->getString();
                if (last != now)
                {
                    if (!last.empty()) burst = 1.f;
                    last = now;
                }
                burst = std::max(0.f, burst - dt * 2.4f);
                const bool empty = now == "0" || now.empty();
                fx->clear();
                // 边缘光点只在卡背两侧和上沿活动，避开中央数字及下方文字。
                const int n = empty ? 5 : 16;
                for (int i = 0; i < n; ++i)
                {
                    const float seed = i * 2.39996f;
                    const float rate = (drawPile ? .38f : .47f) + (i % 5) * .045f;
                    const float phase = std::fmod(t * rate + i * .618034f, 1.f);
                    const float fade = std::sin(phase * 3.14159265f);
                    const float side = i % 2 ? -1.f : 1.f;
                    const float wobble = std::sin(t * 2.5f + seed);
                    float x = side * (31.f + 5.f * wobble + (i % 4) * 2.f);
                    float y = -30.f + phase * 82.f;
                    if (i % 4 == 0)
                    {
                        x = 26.f * std::sin(seed + phase * 1.9f);
                        y = 30.f + 21.f * phase;
                    }
                    const Vec2 p(x, y);
                    const float alpha = fade * (empty ? .31f : .88f);
                    const float r = .72f + (i % 3) * .27f + .18f * wobble;
                    fx->drawSolidCircle(p, r * 2.8f, 0, 10,
                        Color4F(tint.r, tint.g, tint.b, .22f * alpha));
                    fx->drawSolidCircle(p, r, 0, 8,
                        Color4F(core.r, core.g, core.b, alpha));
                    if (!empty && i % 3 == 1)
                    {
                        const float length = 4.5f * fade;
                        const Color4F glint(core.r, core.g, core.b, .75f * alpha);
                        fx->drawSegment(p - Vec2(0, length), p + Vec2(0, length), .37f, glint);
                        fx->drawSegment(p - Vec2(length * .65f, 0), p + Vec2(length * .65f, 0), .34f, glint);
                    }
                }
                // 张数变化时从卡背边缘向外散出一小圈星屑。
                if (burst <= 0.f) return;
                for (int i = 0; i < 12; ++i)
                {
                    const float a = (i + .5f) * .52359878f;
                    const Vec2 dir(std::cos(a), std::sin(a));
                    const float d = 31.f + (1.f - burst) * 18.f;
                    const Vec2 p(dir.x * d, dir.y * d * .88f + 6.f);
                    fx->drawSegment(p, p + dir * (4.f * burst), .85f,
                        Color4F(tint.r, tint.g, tint.b, burst * .9f));
                }
            }, 1.f / 30.f, "pile.motes");
    }
} // namespace

bool BattleHUDLayer::init()
{
    if (!Layer::init())
    {
        return false;
    }

    setContentSize(Size(1280, 720));

    CreateBackground();

    pile_panel_ = PilePanel::create();
    if (pile_panel_)
    {
        addChild(pile_panel_, 500);
        pile_panel_->SetOnClose([this]() {
            setLocalZOrder(previous_z_);
            UpdateEndTurnButton();
            });
    }

    CreatePileIcons();

    CreateEnergyOrb();

    CreateLabels();

    AddPileMotes(this, draw_label_, true);
    AddPileMotes(this, discard_label_, false);

    CreateButtons();

    return true;
}

void BattleHUDLayer::CreateBackground()
{
    // =====================================
    // 顶部半透明背景
    // =====================================

    auto background = LayerColor::create(
        Color4B(8, 14, 24, 218),
        1280,
        66);

    background->setPosition(0, 654);

    addChild(background, -2);

    auto decoration = DrawNode::create();

    addChild(decoration, -1);

    const Color4F gold(
        0.78f, 0.63f, 0.34f, 0.95f);

    const Color4F darkGold(
        0.38f, 0.29f, 0.15f, 0.90f);

    // 底部阴影
    decoration->drawSolidRect(
        Vec2(0, 647),
        Vec2(1280, 654),
        Color4F(0, 0, 0, 0.20f));

    // 底部金色主线
    decoration->drawSegment(
        Vec2(0, 654),
        Vec2(1280, 654),
        1.3f,
        gold);

    // 内侧装饰线
    decoration->drawSegment(
        Vec2(0, 658),
        Vec2(1280, 658),
        0.6f,
        darkGold);

    // 角色名称分隔线
    decoration->drawSegment(
        Vec2(182, 664),
        Vec2(182, 710),
        0.8f,
        gold);

    // 操作按钮区域分隔线
    decoration->drawSegment(
        Vec2(955, 664),
        Vec2(955, 710),
        0.8f,
        gold);

    // 绘制菱形装饰
    auto diamond =
        [decoration, gold](float x, float y)
        {
            Vec2 points[] =
            {
                Vec2(x, y + 5),
                Vec2(x + 4, y),
                Vec2(x, y - 5),
                Vec2(x - 4, y)
            };

            decoration->drawSolidPoly(
                points,
                4,
                gold);
        };

    diamond(182, 687);
    diamond(955, 687);

    diamond(640, 654);
}

void BattleHUDLayer::CreateLabels()
{
    // =====================================
    // 左侧与状态行对齐。单人居中，双人按座位分行。
    for (auto& name : hero_names_) {
        name = ui_helper::CreateLabel("", 21, Color4B(255, 221, 150, 255));
        name->enableShadow(Color4B(0, 0, 0, 225), Size(1, -2), 1);
        addChild(name, 2);
    }

    // 玩家状态
    // =====================================

    for (int i = 0; i < 2; ++i)
    {
        player_labels_[i] =
            ui_helper::CreateLabel(
                "",
                16,
                Color4B::WHITE);

        player_labels_[i]->setAnchorPoint(
            Vec2(0.0f, 0.5f));

        player_labels_[i]->setPosition(
            210,
            700 - i * 26);

        player_labels_[i]->enableShadow(
            Color4B(0, 0, 0, 220),
            Size(1, -1),
            1);

        addChild(player_labels_[i], 2);
    }

    // =====================================
    // 抽牌堆数量
    // =====================================

    draw_label_ = ui_helper::CreateLabel(
        "0",
        23,
        Color4B(224, 242, 255, 255));

    draw_label_->setPosition(73, 66);

    draw_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    addChild(draw_label_, 4);

    auto drawTitle = ui_helper::CreateLabel(
        "抽牌堆",
        16,
        Color4B(170, 215, 255, 255));

    drawTitle->setPosition(73, 20);

    addChild(drawTitle, 4);

    // =====================================
    // 弃牌堆数量
    // =====================================

    discard_label_ = ui_helper::CreateLabel(
        "0",
        23,
        Color4B(255, 225, 200, 255));

    discard_label_->setPosition(1185, 165);

    discard_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    addChild(discard_label_, 4);

    auto discardTitle = ui_helper::CreateLabel(
        "弃牌堆",
        16,
        Color4B(220, 195, 180, 255));

    discardTitle->setPosition(1185, 119);

    addChild(discardTitle, 4);
}

void BattleHUDLayer::CreateButtons()
{
    menu_button_ = ui_helper::CreateButton(
        "返回菜单",
        Size(120, 38),
        [this]()
        {
            if (on_menu_)
            {
                on_menu_();
            }
        });

    menu_button_->setPosition(Vec2(1040, 687));
    menu_button_->setTitleFontSize(18);

    addChild(menu_button_);

    restart_button_ = ui_helper::CreateButton(
        "重新开始",
        Size(120, 38),
        [this]()
        {
            if (on_restart_)
            {
                on_restart_();
            }
        });

    restart_button_->setPosition(Vec2(1195, 687));
    restart_button_->setTitleFontSize(18);

    addChild(restart_button_);

    end_turn_button_ = ui_helper::CreateButton(
        "结束回合",
        Size(158, 58),
        [this]()
        {
            if (on_end_turn_)
            {
                on_end_turn_();
            }
        });

    end_turn_button_->setPosition(Vec2(1185, 60));

    addChild(end_turn_button_);
}

void BattleHUDLayer::SetCallbacks(
    std::function<void()> on_end_turn,
    std::function<void()> on_menu,
    std::function<void()> on_restart)
{
    on_end_turn_ = std::move(on_end_turn);

    on_menu_ = std::move(on_menu);

    on_restart_ = std::move(on_restart);
}

void BattleHUDLayer::Refresh(
    const BattleSnapshot& snapshot,
    PlayerId local_player_id)
{
    // =====================================
    my_turn_ = snapshot.phase == BattlePhase::PlayerTurn &&
        snapshot.active_player_id == local_player_id;
    const bool duo = snapshot.players.size() > 1;
    for (size_t i = 0; i < hero_names_.size(); ++i) {
        auto* name = hero_names_[i];
        name->setVisible(i < snapshot.players.size());
        if (i >= snapshot.players.size()) continue;
        const auto& p = snapshot.players[i];
        if (hero_ids_[i] != p.character_id) {
            hero_ids_[i] = p.character_id;
            auto role = Character::Create(p.character_id);
            name->setString(role->Name());
        }
        name->setPosition(Vec2(90, duo ? 700.f - i * 26.f : 687.f));
        name->setScale(duo ? .85f : 1.0f);
        name->setTextColor(p.hp <= 0 ? Color4B(150, 150, 150, 255) :
            (p.id == local_player_id ? Color4B(255, 221, 150, 255) : Color4B(174, 218, 237, 255)));
    }

    // 清空旧信息
    // =====================================

    for (auto* label : player_labels_)
    {
        label->setVisible(false);
    }

    draw_label_->setString("0");

    discard_label_->setString("0");

    int currentEnergy = 0;

    const bool singlePlayer =
        snapshot.players.size() == 1;

    // =====================================
    // 刷新玩家状态
    // =====================================

    for (std::size_t i = 0;
        i < snapshot.players.size() &&
        i < player_labels_.size();
        ++i)
    {
        const auto& player =
            snapshot.players[i];

        const bool local =
            player.id == local_player_id;

        std::string text;

        // 单人模式不显示 P1 和 [自己]
        if (!singlePlayer)
        {
            text = "P" +
                std::to_string(player.id);

            if (local)
            {
                text += " [自己]";
            }

            text += "      ";
        }

        text +=
            "生命  " +
            std::to_string(player.hp) +
            " / " +
            std::to_string(player.max_hp);

        // 双人模式保留每位玩家的能量信息
        if (!singlePlayer)
        {
            text +=
                "        能量  " +
                std::to_string(player.energy);
        }

        if (player.hp <= 0)
        {
            text += "    已阵亡";
        }

        auto* label = player_labels_[i];

        label->setVisible(true);

        label->setString(text);

        // 单人模式垂直居中
        if (singlePlayer)
        {
            label->setPosition(215, 687);
        }
        else
        {
            label->setPosition(
                205,
                700 - static_cast<float>(i) * 26);
        }

        // 玩家状态颜色
        if (player.hp <= 0)
        {
            label->setTextColor(
                Color4B(140, 140, 140, 255));
        }
        else if (player.max_hp > 0 &&
            player.hp * 4 <= player.max_hp)
        {
            // 低于或等于四分之一生命时显示红色
            label->setTextColor(
                Color4B(255, 125, 110, 255));
        }
        else if (local)
        {
            label->setTextColor(
                Color4B(255, 227, 168, 255));
        }
        else
        {
            label->setTextColor(
                Color4B(210, 220, 235, 255));
        }

        // =====================================
        // 本地玩家的能量与牌堆
        // =====================================

        if (local)
        {
            currentEnergy = player.energy;

            draw_label_->setString(
                std::to_string(player.draw_count));

            discard_label_->setString(
                std::to_string(player.discard_count));
        }
    }

    UpdateEnergy(currentEnergy);

    UpdateEndTurnButton();
}

// =========================================
// 创建能量球
// =========================================

void BattleHUDLayer::CreateEnergyOrb()
{
    energy_root_ = Node::create();

    energy_root_->setPosition(
        Vec2(73, 177));

    addChild(energy_root_, 5);

    // =====================================
    // 外层蓝色光晕
    // =====================================

    energy_halo_ = DrawNode::create();
    energy_halo_->drawSolidCircle(Vec2::ZERO, 53, 0, 64,
        Color4F(0.12f, 0.55f, 1.0f, 0.08f));
    energy_halo_->drawSolidCircle(Vec2::ZERO, 47, 0, 64,
        Color4F(0.15f, 0.65f, 1.0f, 0.15f));
    energy_root_->addChild(energy_halo_, 0);

    // =====================================
    // 金色金属外框
    // =====================================

    auto frame = DrawNode::create();

    frame->drawSolidCircle(
        Vec2::ZERO,
        42,
        0,
        64,
        Color4F(0.10f, 0.07f, 0.04f, 1.0f));

    frame->drawSolidCircle(
        Vec2::ZERO,
        40,
        0,
        64,
        Color4F(0.72f, 0.51f, 0.22f, 1.0f));

    frame->drawSolidCircle(
        Vec2::ZERO,
        37,
        0,
        64,
        Color4F(0.22f, 0.15f, 0.08f, 1.0f));

    frame->drawCircle(
        Vec2::ZERO,
        39,
        0,
        64,
        false,
        Color4F(1.0f, 0.85f, 0.48f, 1.0f));

    energy_root_->addChild(frame, 1);

    // =====================================
    // 外环装饰
    // =====================================

    constexpr float pi = 3.14159265f;

    for (int i = 0; i < 8; ++i)
    {
        const float angle =
            i * pi / 4.0f;

        const Vec2 direction(
            std::cos(angle),
            std::sin(angle));

        const Vec2 normal(
            -direction.y,
            direction.x);

        const Vec2 center =
            direction * 40.0f;

        Vec2 points[] =
        {
            center + direction * 6.0f,
            center + normal * 3.0f,
            center - direction * 3.0f,
            center - normal * 3.0f
        };

        frame->drawSolidPoly(
            points,
            4,
            Color4F(0.95f, 0.76f, 0.38f, 1.0f));
    }

    // =====================================
    // 能量球主体
    // =====================================

    energy_orb_ = DrawNode::create();

    energy_root_->addChild(energy_orb_, 2);
    CreateEnergyFlow();

    // =====================================
    // 能量数字
    // =====================================

    energy_label_ = ui_helper::CreateLabel(
        "0",
        38,
        Color4B::WHITE);

    energy_label_->setPosition(0, 1);

    energy_label_->enableShadow(
        Color4B(0, 0, 0, 255),
        Size(2, -2),
        2);

    energy_root_->addChild(energy_label_, 4);

    UpdateEnergy(0);
}

// 仅初始化一次弧带和星点。后续只旋转节点，不逐帧分配或重绘。
void BattleHUDLayer::CreateEnergyFlow()
{
    constexpr float tau = 6.28318530718f;
    energy_outer_ = DrawNode::create();
    energy_inner_ = DrawNode::create();
    energy_sparks_ = DrawNode::create();
    energy_wave_ = DrawNode::create();
    energy_root_->addChild(energy_outer_, 3);
    energy_root_->addChild(energy_inner_, 3);
    energy_root_->addChild(energy_sparks_, 3);
    energy_root_->addChild(energy_wave_, 3);

    // 每条光弧由窄亮芯与宽柔光叠成，尾部逐渐变细、变透明。
    auto arc = [](DrawNode* layer, float radius, float head,
        float sweep, float width, const Color4F& color)
        {
            constexpr int steps = 42;
            const auto point = [](float a, float r) {
                return Vec2(std::cos(a) * r, std::sin(a) * r);
                };
            for (int band = 0; band < 2; ++band)
            {
                const float w = width * (band == 0 ? 2.5f : 1.0f);
                const float alpha = color.a * (band == 0 ? 0.22f : 1.0f);
                for (int i = 0; i < steps; ++i)
                {
                    const float t = static_cast<float>(i) / steps;
                    const float u = static_cast<float>(i + 1) / steps;
                    const float a = head + sweep * (1.0f - t);
                    const float b = head + sweep * (1.0f - u);
                    const Vec2 p = point(a, radius - w * t);
                    const Vec2 q = point(a, radius + w * t);
                    const Vec2 r = point(b, radius + w * u);
                    const Vec2 v = point(b, radius - w * u);
                    const Color4F tint(color.r, color.g, color.b, alpha * u * u);
                    layer->drawTriangle(p, q, r, tint);
                    layer->drawTriangle(p, r, v, tint);
                }
            }
            const Vec2 tip = point(head, radius);
            layer->drawSolidCircle(tip, 2.8f * width, 0, 18,
                Color4F(0.36f, 0.9f, 1.0f, 0.28f * color.a));
            layer->drawSolidCircle(tip, 1.3f * width, 0, 14,
                Color4F(0.91f, 1.0f, 1.0f, color.a));
        };

    arc(energy_outer_, 32.0f, 0.45f, 2.55f, 1.18f,
        Color4F(0.36f, 0.99f, 1.0f, 0.98f));
    arc(energy_outer_, 32.0f, 3.59f, 1.78f, 0.95f,
        Color4F(0.34f, 0.85f, 1.0f, 0.85f));
    arc(energy_inner_, 24.5f, 2.15f, -2.2f, 0.78f,
        Color4F(0.87f, 0.99f, 1.0f, 0.86f));

    // 固定分布，不消耗战斗随机序列，避开中心的能量数字。
    for (int i = 0; i < 12; ++i)
    {
        const float a = tau * i / 12.0f + 0.13f * std::sin(i * 2.8f);
        const float r = 20.0f + static_cast<float>((i * 7) % 11);
        const Vec2 p(std::cos(a) * r, std::sin(a) * r);
        const float size = 0.55f + (i % 3) * 0.25f;
        energy_sparks_->drawSolidCircle(p, size * 2.2f, 0, 12,
            Color4F(0.37f, 0.85f, 1.0f, 0.18f));
        energy_sparks_->drawSolidCircle(p, size, 0, 10,
            Color4F(0.92f, 1.0f, 1.0f, 0.92f));
    }
    energy_wave_->setOpacity(0);
}

void BattleHUDLayer::UpdateEnergyFlow(int energy)
{
    const bool active = energy > 0;
    const int brightness = energy == 1 ? 158 : 255;
    for (auto* layer : { energy_halo_, energy_outer_, energy_inner_, energy_sparks_ })
    {
        layer->setVisible(active);
        layer->setOpacity(brightness);
        if (!active)
        {
            layer->stopAllActions();
            layer->setScale(1.0f);
        }
    }

    // 正能量之间切换时保持角度和相位，不重复叠加永久动作。
    if (active && last_energy_ <= 0)
    {
        auto rotate = [](Node* layer, float seconds, float angle) {
            layer->runAction(RepeatForever::create(
                RotateBy::create(seconds, angle)));
            };
        rotate(energy_outer_, 3.2f, 360.0f);
        rotate(energy_inner_, 5.0f, -360.0f);
        rotate(energy_sparks_, 8.0f, 360.0f);
        auto breathe = [](Node* layer, float seconds, float scale) {
            layer->runAction(RepeatForever::create(Sequence::create(
                EaseSineInOut::create(ScaleTo::create(seconds, scale)),
                EaseSineInOut::create(ScaleTo::create(seconds, 1.0f)),
                nullptr)));
            };
        breathe(energy_halo_, 1.3f, 1.11f);
        breathe(energy_sparks_, 1.65f, 0.91f);
    }

    // 能量增加时向外扩散，消耗时向内收束。快速连出牌时中止旧光圈。
    energy_wave_->stopAllActions();
    energy_wave_->clear();
    energy_wave_->setOpacity(0);
    if (last_energy_ < 0) return;

    const bool gain = energy > last_energy_;
    const float duration = gain ? 0.42f : 0.20f;
    energy_wave_->drawCircle(Vec2::ZERO, 36, 0, 72, false,
        Color4F(0.50f, 0.94f, 1.0f, 0.95f));
    energy_wave_->drawCircle(Vec2::ZERO, 37.4f, 0, 72, false,
        Color4F(0.23f, 0.76f, 1.0f, 0.45f));
    energy_wave_->setScale(gain ? 0.84f : 1.10f);
    energy_wave_->setOpacity(gain ? 240 : 180);
    energy_wave_->runAction(Spawn::create(
        EaseSineOut::create(ScaleTo::create(duration, gain ? 1.58f : 0.66f)),
        FadeOut::create(duration), nullptr));
}

// =========================================
// 更新能量球
// =========================================

void BattleHUDLayer::UpdateEnergy(int energy)
{
    if (!energy_orb_ || !energy_label_)
    {
        return;
    }

    if (energy == last_energy_)
    {
        return;
    }

    UpdateEnergyFlow(energy);
    const bool hasEnergy = energy > 0;

    energy_orb_->clear();

    // 深色底层
    energy_orb_->drawSolidCircle(
        Vec2::ZERO,
        35,
        0,
        64,
        hasEnergy
        ? Color4F(0.02f, 0.13f, 0.36f, 1.0f)
        : Color4F(0.10f, 0.12f, 0.16f, 1.0f));

    // 中间层
    energy_orb_->drawSolidCircle(
        Vec2(0, 1),
        31,
        0,
        64,
        hasEnergy
        ? Color4F(0.03f, 0.34f, 0.73f, 1.0f)
        : Color4F(0.19f, 0.21f, 0.25f, 1.0f));

    // 明亮内层
    energy_orb_->drawSolidCircle(
        Vec2(-3, 5),
        24,
        0,
        64,
        hasEnergy
        ? Color4F(0.08f, 0.56f, 0.95f, 0.90f)
        : Color4F(0.27f, 0.29f, 0.31f, 0.90f));

    // 左上角反光
    energy_orb_->drawSolidCircle(
        Vec2(-14, 18),
        7,
        0,
        32,
        Color4F(0.85f, 0.95f, 1.0f, 0.30f));

    // 内部边缘高光
    energy_orb_->drawCircle(
        Vec2::ZERO,
        34,
        0,
        64,
        false,
        hasEnergy
        ? Color4F(0.45f, 0.85f, 1.0f, 1.0f)
        : Color4F(0.45f, 0.45f, 0.48f, 1.0f));

    energy_label_->setString(
        std::to_string(energy));

    energy_label_->setTextColor(
        hasEnergy
        ? Color4B(255, 255, 255, 255)
        : Color4B(180, 185, 195, 255));

    // 能量变化时播放弹跳动画
    if (last_energy_ >= 0)
    {
        energy_root_->stopActionByTag(4101);

        energy_root_->setScale(1.0f);

        const float targetScale =
            energy > last_energy_
            ? 1.11f
            : 0.91f;

        auto pulse = Sequence::create(

            EaseSineOut::create(
                ScaleTo::create(
                    0.09f,
                    targetScale)),

            EaseBackOut::create(
                ScaleTo::create(
                    0.20f,
                    1.0f)),

            nullptr);

        pulse->setTag(4101);

        energy_root_->runAction(pulse);
    }

    last_energy_ = energy;
}

// =========================================
// 创建抽牌堆和弃牌堆图标
// =========================================

void BattleHUDLayer::SetPileCallback(std::function<void(PileType)> callback)
{
    on_open_pile_ = std::move(callback);
}

bool BattleHUDLayer::IsPileOpen() const
{
    return pile_panel_ && pile_panel_->IsOpen();
}

void BattleHUDLayer::OpenPile(PileType type, const std::vector<CardId>& cards)
{
    if (!pile_panel_ || IsPileOpen() || animation_busy_ || !my_turn_) return;
    previous_z_ = getLocalZOrder();
    setLocalZOrder(500);
    pile_panel_->Open(type, cards);
    UpdateEndTurnButton();
}

void BattleHUDLayer::ClosePile()
{
    if (pile_panel_) pile_panel_->Close();
}

void BattleHUDLayer::CreatePileIcons()
{
    // 包含图标下方的文字；仅在同一区域按下并松开时打开。
    auto bindPile = [this](const Vec2& center, PileType type) {
        const Rect box(center.x - 50, center.y - 57, 100, 102);
        auto* tap = EventListenerTouchOneByOne::create();
        tap->setSwallowTouches(true);
        tap->onTouchBegan = [this, box](Touch* t, Event*) {
            return my_turn_ && !IsPileOpen() && !animation_busy_ &&
                box.containsPoint(convertToNodeSpace(t->getLocation()));
            };
        tap->onTouchEnded = [this, box, type](Touch* t, Event*) {
            if (my_turn_ && !IsPileOpen() && !animation_busy_ && on_open_pile_ &&
                box.containsPoint(convertToNodeSpace(t->getLocation())) &&
                t->getLocation().distance(t->getStartLocation()) < 12.0f)
                on_open_pile_(type);
            };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(tap, this);
        };
    bindPile(Vec2(73, 66), PileType::Draw);
    bindPile(Vec2(1185, 165), PileType::Discard);

    auto createPile =
        [this](
            const Vec2& position,
            const Color4F& fill,
            const Color4F& border)
        {
            auto root = Node::create();

            root->setPosition(position);

            addChild(root, 1);

            // 叠放三张卡背
            for (int i = 0; i < 3; ++i)
            {
                auto card = DrawNode::create();

                const float offset =
                    static_cast<float>(i - 1);

                card->setPosition(
                    Vec2(offset * 4.0f,
                        offset * 2.0f));

                card->setRotation(offset * 5.0f);

                // 卡牌阴影
                card->drawSolidRect(
                    Vec2(-23, -33),
                    Vec2(27, 31),
                    Color4F(0, 0, 0, 0.50f));

                // 卡牌主体
                card->drawSolidRect(
                    Vec2(-25, -32),
                    Vec2(25, 32),
                    fill);

                // 外边框
                card->drawRect(
                    Vec2(-25, -32),
                    Vec2(25, 32),
                    border);

                // 内边框
                card->drawRect(
                    Vec2(-21, -28),
                    Vec2(21, 28),
                    Color4F(
                        border.r,
                        border.g,
                        border.b,
                        0.65f));

                // 中心菱形纹样
                Vec2 diamond[] =
                {
                    Vec2(0, 22),
                    Vec2(15, 0),
                    Vec2(0, -22),
                    Vec2(-15, 0)
                };

                card->drawPoly(
                    diamond,
                    4,
                    true,
                    Color4F(
                        border.r,
                        border.g,
                        border.b,
                        0.65f));

                // 中央数字底色
                card->drawSolidCircle(
                    Vec2::ZERO,
                    15,
                    0,
                    32,
                    Color4F(
                        0.02f,
                        0.04f,
                        0.08f,
                        0.88f));

                root->addChild(card, i);
            }
        };

    // 左侧抽牌堆
    createPile(
        Vec2(73, 66),
        Color4F(0.06f, 0.17f, 0.31f, 1.0f),
        Color4F(0.52f, 0.79f, 1.0f, 1.0f));

    // 右侧弃牌堆
    createPile(
        Vec2(1185, 165),
        Color4F(0.23f, 0.10f, 0.11f, 1.0f),
        Color4F(0.85f, 0.62f, 0.44f, 1.0f));
}

// =========================================
// 接收战斗动画状态
// =========================================

void BattleHUDLayer::SetAnimationBusy(bool busy)
{
    if (animation_busy_ == busy)
    {
        return;
    }

    animation_busy_ = busy;

    UpdateEndTurnButton();
}


// =========================================
// 更新结束回合按钮
// =========================================

void BattleHUDLayer::UpdateEndTurnButton()
{
    if (!end_turn_button_)
    {
        return;
    }

    const bool enabled = !IsPileOpen() &&
        my_turn_ && !animation_busy_;

    end_turn_button_->setEnabled(enabled);

    end_turn_button_->setBright(enabled);

    end_turn_button_->setOpacity(
        enabled ? 255 : 135);
}

// 以独立节点包住生命条，不随生命值填充比例缩放。
Node* BattleHUDLayer::CreateGuard(float width, Label*& number)
{
    auto* root = Node::create();
    auto* art = DrawNode::create();
    root->addChild(art);
    const float half = width * .5f;
    const Color4F ice(.65f, .94f, 1.f, 1.f);
    art->drawSolidRect(Vec2(-half, -9), Vec2(half, 9), Color4F(.1f, .58f, 1.f, .14f));
    for (int i = 0; i < 4; ++i) {
        const float x = half + 3.f + i, y = 12.f + i;
        art->drawRect(Vec2(-x, -y), Vec2(x, y), Color4F(.14f, .65f, 1.f, .65f / (i + 1)));
    }
    art->drawRect(Vec2(-half - 3, -12), Vec2(half + 3, 12), ice);
    art->drawSegment(Vec2(-half, 10), Vec2(half, 10), 1.f, Color4F(.22f, .68f, 1.f, 1.f));
    const Vec2 center(-half + 12.0f, 0.0f);

    // 护盾单独绘制在血条边框上层
    auto* shieldArt = DrawNode::create();
    root->addChild(shieldArt, 2);
    auto shield = [&](float scale, const Color4F& fill) {
        Vec2 pts[] = { { 0,19 },{ 18,13 },{ 16,-5 },{ 11,-13 },{ 0,-21 },
                       { -11,-13 },{ -16,-5 },{ -18,13 } };
        for (auto& v : pts) v = center + v * scale;
        shieldArt->drawSolidPoly(pts, 8, fill);
        };
    shield(1.09f, Color4F(.025f, .08f, .15f, 1.f));
    shield(1.f, ice);
    shield(.90f, Color4F(.06f, .32f, .63f, 1.f));
    shield(.78f, Color4F(.03f, .18f, .39f, 1.f));
    shieldArt->drawTriangle(
        center + Vec2(-13, 9),
        center + Vec2(0, 14),
        center + Vec2(13, 9),
        ice);
    number = ui_helper::CreateLabel("", 18, Color4B::WHITE);
    number->setPosition(center);
    number->enableShadow(Color4B(0, 0, 0, 255), Size(1, -1), 1);
    root->addChild(number, 3);
    root->setVisible(false);
    return root;
}

void BattleHUDLayer::RefreshGuard(Node* root, Label* number, int block)
{
    const bool visible = block > 0;
    const auto value = std::to_string(block);
    const bool changed = !root->isVisible() || number->getString() != value;
    root->setVisible(visible);
    if (!visible || !changed) return;
    number->setString(value);
    const float w = number->getContentSize().width;
    const float scale = w > 26.f ? 26.f / w : 1.f;
    number->stopActionByTag(5172);
    number->setScale(scale * .86f);
    auto* pulse = Sequence::create(ScaleTo::create(.09f, scale * 1.12f),
        ScaleTo::create(.11f, scale), nullptr);
    pulse->setTag(5172);
    number->runAction(pulse);
}
