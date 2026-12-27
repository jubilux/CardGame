#include "Cards/RelicLayer.h"
#include "Cards/Relic.h"

using namespace cocos2d;

namespace {
constexpr float kStep = 56;
constexpr float kWidth = 324;
constexpr char kFont[] = "fonts/SourceHanSerifSC-Regular.otf";

// 为指定遗物构建悬浮说明面板，并对描述中的数字字符做高亮着色。
Node* MakeTip(RelicId id) {
    auto relic = Relic::Create(id);
    auto* title = Label::createWithTTF(relic->Name(), kFont, 18);
    const auto description = relic->Description();
    auto* body = Label::createWithTTF(description, kFont, 16);
    if (!title || !body) return nullptr;
    title->setColor({223,209,172});
    body->setColor({198,211,213});
    body->setWidth(kWidth - 28);
    body->setLineHeight(22);
    body->setLineBreakWithoutSpace(true);
    const float height = 44 + body->getContentSize().height;
    auto* tip = LayerColor::create({10,22,33,237}, kWidth, height);
    tip->setName("relic.tip");
    tip->setPositionY(-height);
    tip->setVisible(false);
    auto* edge = DrawNode::create();
    edge->drawRect({0,0}, {kWidth,height}, Color4F(0.20f,0.29f,0.33f,1));
    tip->addChild(edge);
    title->setAnchorPoint({0,1});
    title->setPosition(14,height-6);
    body->setAnchorPoint({0,1});
    body->setPosition(14,height-35);
    tip->addChild(title);
    tip->addChild(body);
    std::u32string chars;
    StringUtils::UTF8ToUTF32(description, chars);
    for (int i = 0; i < static_cast<int>(chars.size()); ++i) {
        if (chars[i] >= U'0' && chars[i] <= U'9') {
            if (auto* glyph = body->getLetter(i)) glyph->setColor({226,201,145});
        }
    }
    // 仅挡住落在说明框上的触摸，避免误选被遮住的牌。
    auto* guard = EventListenerTouchOneByOne::create();
    guard->setSwallowTouches(true);
    guard->onTouchBegan = [tip](Touch* touch, Event*) {
        for (Node* n = tip; n; n = n->getParent())
            if (!n->isVisible()) return false;
        return Rect(Vec2::ZERO, tip->getContentSize()).containsPoint(
            tip->convertToNodeSpace(touch->getLocation()));
    };
    tip->getEventDispatcher()->addEventListenerWithSceneGraphPriority(guard, tip);
    return tip;
}
}

void RelicLayer::Refresh(const std::vector<RelicId>& relic_ids) {
    // 遗物列表未变化时直接跳过，避免无意义的节点销毁与重建
    if (displayed_ == relic_ids) return;
    displayed_ = relic_ids;
    removeAllChildren();
    if (displayed_.empty()) return;

    auto* texture = Director::getInstance()->getTextureCache()->addImage("ui/relics/atlas.png");
    if (!texture) return;
    texture->setAliasTexParameters();
    int index = 0;
    for (auto id : displayed_) {
        if (id < 1 || id > Relic::MaxRelicId() || id > 4) continue;
        const int cell = id - 1;
        const Rect pixels(48.f * (cell % 2), 48.f * (cell / 2), 48, 48);
        auto* icon = Sprite::createWithTexture(texture, CC_RECT_PIXELS_TO_POINTS(pixels));
        auto* tip = MakeTip(id);
        if (!icon || !tip) continue;
        auto* slot = Node::create();
        slot->setContentSize({52,55});
        slot->setPositionX(index++ * kStep);
        addChild(slot);
        icon->setPosition(26,27.5f);
        icon->setScale(Director::getInstance()->getContentScaleFactor());
        slot->addChild(icon);
        slot->addChild(tip);
    }
    if (!index) return;

    // 监听器随本批槽位一起移除，刷新不会累积监听器。
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* event) {
        bool visible = true;
        for (auto* n = static_cast<Node*>(this); n; n = n->getParent())
            if (!n->isVisible()) visible = false;
        const Vec2 point = convertToNodeSpace({event->getCursorX(),event->getCursorY()});
        for (auto* slot : getChildren()) {
            auto* tip = slot->getChildByName("relic.tip");
            if (!tip) continue;
            const bool overIcon = visible && slot->getBoundingBox().containsPoint(point);
            const bool overTip = visible && tip->isVisible() && point.y < 0 &&
                tip->getBoundingBox().containsPoint(point - slot->getPosition());
            tip->setVisible(overIcon || overTip);
            // 说明框下沿与手牌重叠，读说明时不触发底层悬停。
            if (overTip) event->stopPropagation();
        }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, getChildren().front());
}
