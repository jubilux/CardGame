#include "Cards/CardView.h"
#include "Cards/CardFactory.h"
#include "base/ccUTF8.h"
#include "ui/UIScale9Sprite.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
using namespace cocos2d;
const Size kSize(500, 700);
const Vec2 kCenter(250, 350);
const Color3B kInk(248, 232, 200);
constexpr float kTextWidth = 410;

// 将卡牌机制标签映射为牌面铭牌显示的中文简称。
const char* TagName(CardTag tag) {
    switch (tag) {
    case CardTag::Basic: return "基础";
    case CardTag::Heavy: return "重击";
    case CardTag::Defense: return "防御";
    case CardTag::Poison: return "施毒";
    case CardTag::PoisonConsume: return "引爆";
    case CardTag::Draw: return "抽牌";
    case CardTag::Energy: return "能量";
    case CardTag::Coop: return "协作";
    case CardTag::Aoe: return "群体";
    }
    return "未知";
}

Label* Text(Node* parent, const std::string& text, const char* weight,
            float size, Vec2 position, Color3B color, float limit) {
    auto* label = Label::createWithTTF(text, std::string("fonts/SourceHanSerifSC-") +
                                      weight + ".otf", size);
    if (!label) return nullptr;
    parent->addChild(label);
    label->setColor(color);
    label->setPosition(position);
    const float width = label->getContentSize().width;
    if (width > limit) label->setScale(limit / width);
    return label;
}

bool Picture(Node* parent, const std::string& path, Vec2 center, Size size,
             float focus = -1) {
    auto* sprite = Sprite::create("ui/cards/" + path);
    if (!sprite) return false;
    sprite->setName(focus >= 0 ? "art" : path);
    auto source = sprite->getContentSize();
    if (focus >= 0) {
        // 等比铺满插画孔，保留少量压在金框和卷轴下面的边缘。
        const float scale = std::max(size.width / source.width, size.height / source.height);
        Size crop(size.width / scale, size.height / scale);
        sprite->setTextureRect({(source.width - crop.width) * focus,
                                (source.height - crop.height) / 2, crop.width, crop.height});
        source = crop;
    }
    sprite->setPosition(center);
    sprite->setScale(size.width / source.width, size.height / source.height);
    parent->addChild(sprite);
    return true;
}

// 原图的羊皮纸与卡框共用纹理。按 530×742 的设计坐标重排上下框，
// 再沿卷边轮廓取出横幅，避免把原来横幅下方的黑底盖到插画上。
bool AddFrame(Node* body) {
    auto* frame = Sprite::create("ui/cards/frame.png");
    if (!frame) return false;
    struct Edge { float x, top, bottom; };
    std::vector<V3F_C4B_T2F> vertices;
    std::vector<unsigned short> indices;
    auto strip = [&](std::initializer_list<Edge> edges, float y, float scale) {
        bool first = true;
        for (const auto& edge : edges) {
            for (float v : {edge.top, edge.bottom}) {
                vertices.push_back({{edge.x, 742 - y - v * scale, 0},
                                    Color4B::WHITE, {edge.x / 530, v / 742}});
            }
            if (!first) {
                const int base = static_cast<int>(vertices.size()) - 4;
                for (int i : {0, 1, 2, 2, 1, 3}) indices.push_back(base + i);
            }
            first = false;
        }
    };
    strip({{0, 0, 340}, {530, 0, 340}}, 0, 432.f / 340);
    strip({{0, 482, 742}, {530, 482, 742}}, 742 - 742 * (311.f / 260), 311.f / 260);
    strip({{19,403,407}, {43,388,465}, {56,377,458}, {91,363,446},
           {99,360,436}, {175,348,429}, {265,344,426}, {355,348,429},
           {431,360,436}, {439,363,446}, {474,377,458}, {487,388,465},
           {511,403,407}}, -323, 1);
    PolygonInfo mesh;
    mesh.setTriangles({vertices.data(), indices.data(), static_cast<unsigned>(vertices.size()),
                       static_cast<unsigned>(indices.size())});
    frame->setPolygonInfo(mesh); // Sprite 保存网格副本
    frame->setAnchorPoint(Vec2::ZERO);
    frame->setPosition(-15, -21);
    frame->setName("frame.png");
    body->addChild(frame);
    auto* divider = LayerColor::create({176,130,69,255}, 474, 5);
    divider->setPosition(13, 289);
    body->addChild(divider);
    return true;
}

// 构建卡牌中部类型与标签铭牌（按文案宽度九宫格自适应伸缩）。
bool AddPlate(Node* body, const CardInfo& info) {
    const bool attack = info.type == CardType::Attack;
    std::string title = attack ? "攻击" : info.type == CardType::Skill ? "技能" : "能力";
    for (auto tag : info.tags) {
        title += " · ";
        title += TagName(tag);
    }
    auto* label = Text(body, title, "SemiBold", 32, {250, 269}, kInk, 326);
    if (!label) return false;
    label->setName("card.type");
    label->setLocalZOrder(1);
    const float width = std::clamp(label->getContentSize().width + 74, 266.f, 400.f);
    // 两张铭牌的有效区域一致。去掉透明留白后固定两端，仅伸缩中段。
    auto* frame = SpriteFrame::create(attack ? "ui/cards/type_attack.png" :
        "ui/cards/type_skill.png", CC_RECT_PIXELS_TO_POINTS(Rect(16, 236, 2140, 252)));
    if (!frame) return false;
    const auto s = frame->getOriginalSize();
    auto* plate = ui::Scale9Sprite::createWithSpriteFrame(frame,
        Rect(0.07f * s.width, 0, 0.86f * s.width, s.height));
    if (!plate) return false;
    const float scale = 48 / s.height;
    plate->setPreferredSize({width / scale, s.height});
    plate->setScale(scale);
    plate->setPosition(250, 268);
    body->addChild(plate);
    return true;
}

bool Digit(char32_t c) { return c >= U'0' && c <= U'9'; }

std::string Utf8(const std::u32string& input) {
    std::string result;
    StringUtils::UTF32ToUTF8(input, result);
    return result;
}

// 按实际字宽选断点。优先在逗号处分行，其次平衡两行，数字和量词一起移动。
std::vector<std::u32string> Wrap(std::u32string text, Label* measure) {
    std::vector<std::u32string> lines;
    if (!text.empty() && text.back() != U'。') text += U'。';
    while (!text.empty()) {
        measure->setString(Utf8(text));
        const float full = measure->getContentSize().width;
        if (full <= kTextWidth) {
            lines.push_back(text);
            break;
        }
        float best = 1e9f;
        size_t cut = text.size();
        for (size_t i = 1; i < text.size(); ++i) {
            const auto a = text[i-1], b = text[i];
            if (b == U'，' || b == U'。' || b == U' ' || Digit(a) ||
                (a == U' ' && !Digit(b))) continue;
            measure->setString(Utf8(text.substr(0, i)));
            const float width = measure->getContentSize().width;
            if (width > kTextWidth) break;
            float score = std::abs(width - full / std::ceil(full / kTextWidth));
            if (a == U'，' || a == U'。') score -= kTextWidth;
            if (text.compare(i, 2, U"提供") == 0 || text.compare(i, 3, U"各造成") == 0 ||
                text.compare(i, 2, U"获得") == 0 || text.compare(i, 2, U"回复") == 0) {
                score -= kTextWidth / 2;
            }
            if (score < best) { best = score; cut = i; }
        }
        lines.push_back(text.substr(0, cut));
        text.erase(0, cut);
        while (!text.empty() && text.front() == U' ') text.erase(0, 1);
    }
    return lines;
}

// 构建牌面底部效果描述文本，并对描述中的数字字符使用金色高亮。
bool Description(Node* body, const std::string& text) {
    std::u32string chars;
    if (!StringUtils::UTF8ToUTF32(text, chars)) return false;
    auto* measure = Label::createWithTTF("", "fonts/SourceHanSerifSC-SemiBold.otf", 43);
    if (!measure) return false;
    auto lines = Wrap(chars, measure);
    auto* root = Node::create();
    root->setName("card.description");
    root->setCascadeOpacityEnabled(true);
    root->setPosition(250, 142);
    body->addChild(root);
    const float count = static_cast<float>(lines.size());
    if (count > 3) root->setScale(3 / count);
    float y = (count - 1) * 28;
    for (const auto& line : lines) {
        auto* label = Text(root, Utf8(line), "SemiBold", 43, {0, y}, kInk, kTextWidth);
        if (!label) return false;
        label->getLetter(0); // 无数字的行也走相同的字形初始化路径。
        for (int i = 0; i < static_cast<int>(line.size()); ++i) {
            if (Digit(line[i])) {
                if (auto* glyph = label->getLetter(i)) glyph->setColor({255, 187, 66});
            }
        }
        y -= 56;
    }
    return true;
}
// 一张可着色的轮廓纹理供整手牌复用。距离取圆角金框与左上宝石的并集。
Texture2D* RimTexture() {
    auto* cache = Director::getInstance()->getTextureCache();
    constexpr auto key = "CardView.rim";
    if (auto* texture = cache->getTextureForKey(key)) return texture;
    constexpr int w = 600, h = 800;
    std::vector<unsigned char> rgba(w * h * 4, 255);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float a = std::max(0.f, std::abs(x - 300.f) - 222);
            float b = std::max(0.f, std::abs(y - 400.f) - 322);
            float frame = std::sqrt(a*a + b*b) - 28;
            float dx = std::abs(x - 106.f), dy = std::abs(y - 106.f);
            float gem = std::max(dx + .25f * dy - 58, .73f * dx + dy - 65);
            float d = std::max(0.f, std::min(frame, gem));
            float alpha = .65f * std::exp(-d*d/34) + .35f * std::exp(-d*d/510);
            rgba[4*(y*w+x)+3] = static_cast<unsigned char>(255 * alpha);
        }
    }
    Image image;
    if (!image.initWithRawData(rgba.data(), rgba.size(), w, h, 8)) return nullptr;
    return cache->addImage(&image, key);
}

// 根据当前卡牌是否可打出，切换插画灰化遮罩与卡框/费用宝石的明暗着色。
void Shade(Node* body, bool playable) {
    auto* art = static_cast<Sprite*>(body->getChildByName("art"));
    auto* gray = art->getChildByName("gray");
    if (!playable && !gray) {
        auto* layer = ui::Scale9Sprite::createWithSpriteFrame(art->getSpriteFrame());
        layer->setRenderingType(ui::Scale9Sprite::RenderingType::SIMPLE);
        layer->setState(ui::Scale9Sprite::State::GRAY);
        layer->setAnchorPoint(Vec2::ZERO);
        layer->setPosition(Vec2::ZERO);
        layer->setColor({145, 157, 175});
        layer->setOpacity(135);
        art->addChild(layer, 1, "gray");
        gray = layer;
    }
    if (gray) gray->setVisible(!playable);
    art->setColor(playable ? Color3B::WHITE : Color3B(170, 177, 190));
    body->getChildByName("frame.png")->setColor(playable ? Color3B::WHITE : Color3B(190, 191, 198));
    body->getChildByName("cost_gem.png")->setColor(playable ? Color3B::WHITE : Color3B(152, 166, 182));
}
} // namespace

CardView* CardView::Create(const CardSnapshot& card, bool playable, bool,
                           std::function<void(CardInstanceId)>) {
    return Build(card.card_id, playable, false, nullptr, false);
}

CardView* CardView::Create(CardId id, bool selected, std::function<void(CardId)> on_click) {
    std::function<void()> click;
    if (on_click) click = [id, fn = std::move(on_click)] { fn(id); };
    return Build(id, true, selected, std::move(click), true);
}

CardView* CardView::Build(CardId id, bool playable, bool selected,
                          std::function<void()> click, bool standalone) {
    const auto& specs = card_factory::AllSpecs();
    auto it = std::find_if(specs.begin(), specs.end(), [id](const CardInfo& c){ return c.id == id; });
    if (it == specs.end()) return nullptr;
    auto* view = new CardView();
    view->autorelease();
    if (!view->init()) return nullptr;
    view->setContentSize(kSize);
    view->setAnchorPoint({.5f, .5f});
    auto container = [](Node* parent) {
        auto* node = Node::create();
        node->setContentSize(kSize);
        node->setAnchorPoint({.5f, .5f});
        node->setPosition(kCenter);
        parent->addChild(node);
        return node;
    };
    view->visual_root_ = container(view);
    auto* body = view->body_ = container(view->visual_root_);
    body->setName("card.body");
    const auto path = std::string("artwork/") + (id < 10 ? "0" : "") +
                      std::to_string(id) + (id == 1 ? ".jpg" : ".png");
    const float focus = (id == 1 || id == 10) ? 1.f : id == 5 ? .82f : .5f;
    if (!Picture(body, path, {250, 446}, {474, 335}, focus) ||
        !AddFrame(body) ||
        !Picture(body, "cost_gem.png", {56, 644}, {134, 138}) ||
        !AddPlate(body, *it) || !Description(body, it->description)) return nullptr;
    auto* cost = Text(body, std::to_string(it->cost), "Heavy", 76, {56, 648},
                      {242, 248, 255}, 84);
    if (!cost || !Text(body, it->name, "Heavy", 49, {275, 653},
                       {51, 24, 12}, 350)) return nullptr;
    cost->enableShadow(Color4B::BLACK, {1, -2});
    auto* texture = RimTexture();
    if (!texture) return nullptr;
    view->glow_ = Sprite::createWithTexture(texture);
    view->glow_->setPosition(kCenter);
    view->glow_->setScale(600 / view->glow_->getContentSize().width);
    view->glow_->setVisible(false);
    view->visual_root_->addChild(view->glow_, -1);
    view->cost_ = cost;
    view->selected_ = selected;
    view->click_ = std::move(click);
    view->ApplyVisualState(selected ? Focus::Selected : Focus::Idle,
                           false, playable, false);
    if (standalone && view->click_) view->BindInput();
    return view;
}

void CardView::ApplyVisualState(Focus focus, bool expanded, bool playable, bool insufficient,
                                float resting_scale, bool snap_rest) {
    const bool pressed = focus == Focus::Press || focus == Focus::SelectedPress;
    const bool selected = focus == Focus::Selected || focus == Focus::SelectedPress;
    if (resting_scale <= 0) resting_scale = 1.f;
    const bool rest_changed = std::abs(resting_scale - resting_scale_) > .00001f;
    resting_scale_ = resting_scale;
    Shade(body_, playable);
    cost_->setColor(insufficient ? Color3B(255, 85, 66) : Color3B(242, 248, 255));
    // 外层保持 105×147 的基准盒，供场景定位和箭头取点；交互只改内部节点。
    // 静止时用 resting_scale 相对基准盒表现当前张数的牌面，预览回到固定 300 高。
    if (expanded != expanded_ || (expanded && focus != focus_) || rest_changed) {
        const float scale = expanded ? kPreviewHeight / kHandHeight * (pressed ? .96f : 1.f)
                                     : resting_scale;
        const float lift = expanded ? (kPreviewLift - (pressed ? 6.f : 0.f)) * 700 / kHandHeight : 0.f;
        const float duration = pressed ? .06f : .14f;
        visual_root_->stopAllActions();
        if (!expanded && snap_rest) {
            visual_root_->setScale(scale);
            visual_root_->setPosition(kCenter);
        } else if (!expanded && !expanded_ && rest_changed) {
            // 张数变化时，位置由 HandLayer 缓动，牌面尺寸在这里同步过渡。
            visual_root_->runAction(EaseSineOut::create(ScaleTo::create(duration, scale)));
        } else {
            visual_root_->runAction(EaseSineOut::create(ScaleTo::create(duration, scale)));
            visual_root_->runAction(EaseSineOut::create(MoveTo::create(duration, kCenter + Vec2(0, lift))));
        }
    }
    if (focus_ != focus) {
        glow_->stopAllActions();
        const bool visible = glow_->isVisible();
        glow_->setVisible(focus != Focus::Idle);
        glow_->setScale((pressed ? 594.f : 600.f) / glow_->getContentSize().width);
        Color3B tint = selected ? Color3B(255, 188, 71) : Color3B(86, 255, 217);
        if (focus == Focus::Drag) tint = {202, 220, 228};
        if (focus == Focus::Valid) tint = {94, 255, 151};
        if (visible && focus != Focus::Idle && glow_->getColor() != tint)
            glow_->runAction(TintTo::create(.1f, tint.r, tint.g, tint.b));
        else glow_->setColor(tint);
        glow_->setOpacity(pressed ? 255 : 218);
        if (focus == Focus::Selected)
            glow_->runAction(RepeatForever::create(Sequence::create(
                EaseSineInOut::create(FadeTo::create(1, 255)),
                EaseSineInOut::create(FadeTo::create(1, 190)), nullptr)));
    }
    focus_ = focus;
    expanded_ = expanded;
}

void CardView::TriggerClick() const {
    auto fn = click_;
    if (fn) fn();
}

bool CardView::Hit(const Vec2& world) const {
    for (const Node* p = this; p; p = p->getParent()) if (!p->isVisible()) return false;
    // 静止牌面会大于基准盒，命中也按实际缩放后的牌面。
    return Rect(0, 0, kSize.width, kSize.height).containsPoint(visual_root_->convertToNodeSpace(world));
}

void CardView::BindInput() {
    auto update = [this](bool over) {
        Focus state = selected_ ? Focus::Selected : over ? Focus::Hover : Focus::Idle;
        if (over && pressed_) state = selected_ ? Focus::SelectedPress : Focus::Press;
        ApplyVisualState(state, false, true, false);
    };
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this, update](EventMouse* e) {
        update(Hit({e->getCursorX(), e->getCursorY()}));
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this, update](Touch* t, Event*) {
        if (pressed_ || !Hit(t->getLocation())) return false;
        moved_ = false;
        pressed_ = true;
        update(true);
        return true;
    };
    listener->onTouchMoved = [this, update](Touch* t, Event*) {
        moved_ |= t->getLocation().distance(t->getStartLocation()) >= 10;
        update(Hit(t->getLocation()));
    };
    listener->onTouchCancelled = [this, update](Touch*, Event*) {
        pressed_ = false;
        update(false);
    };
    listener->onTouchEnded = [this, update](Touch* t, Event*) {
        pressed_ = false;
        bool over = Hit(t->getLocation());
        update(over);
        if (!moved_ && over && t->getLocation().distance(t->getStartLocation()) < 10)
            TriggerClick();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, this);
}
