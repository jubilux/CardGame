#include "Cards/HandLayer.h"
#include "Cards/CardFactory.h"
#include "Cards/CardView.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace cocos2d;
namespace {
    // 根据距离计算卡牌边框上的位置
    Vec2 GetCardBorderPoint(float distance)
    {
        constexpr float w = 500.0f;
        constexpr float h = 700.0f;
        constexpr float perimeter = 2.0f * (w + h);

        distance = std::fmod(distance, perimeter);

        if (distance < 0)
            distance += perimeter;

        // 上边
        if (distance < w)
            return Vec2(distance, h);

        distance -= w;

        // 右边
        if (distance < h)
            return Vec2(w, h - distance);

        distance -= h;

        // 下边
        if (distance < w)
            return Vec2(w - distance, 0);

        distance -= w;

        // 左边
        return Vec2(0, distance);
    }

    // 创建可出牌流光特效
   // 可出牌时的淡蓝色均匀流光
    void CreatePlayableGlow(Node* parent)
    {
        if (!parent)
            return;

        if (parent->getChildByName("playable_glow"))
            return;

        auto* glow = DrawNode::create();

        glow->setName("playable_glow");

        parent->addChild(glow, -2);

        glow->schedule(
            [glow, time = 0.0f](float dt) mutable
            {
                if (!glow->isVisible())
                    return;

                time += dt;

                glow->clear();

                constexpr float w = 500.0f;
                constexpr float h = 700.0f;
                constexpr float perimeter = 2400.0f;

                // 整体轻微呼吸效果
                const float pulse =
                    0.93f + 0.07f * std::sin(time * 2.2f);

                // =====================================
                // 第一层：外围均匀淡蓝色柔光
                // =====================================

                for (int i = 0; i < 12; ++i)
                {
                    const float offset =
                        1.0f + i * 2.0f;

                    const float alpha =
                        (0.30f - i * 0.023f) * pulse;

                    glow->drawRect(
                        Vec2(-offset, -offset),
                        Vec2(w + offset, h + offset),
                        Color4F(
                            0.45f,
                            0.80f,
                            1.00f,
                            alpha));
                }

                // =====================================
                // 第二层：均匀流转的冰蓝色光芒
                // =====================================

                constexpr int segments = 120;

                constexpr float step =
                    perimeter / segments;

                for (int i = 0; i < segments; ++i)
                {
                    const float distance = i * step;

                    const Vec2 p1 =
                        GetCardBorderPoint(distance);

                    const Vec2 p2 =
                        GetCardBorderPoint(distance + step);

                    // 只改变亮度，不改变光芒宽度
                    const float brightness =
                        0.85f +
                        0.15f * std::sin(
                            distance / perimeter *
                            12.56637f -
                            time * 2.5f);

                    // 外层淡蓝色柔光
                    glow->drawSegment(
                        p1,
                        p2,
                        17.0f,
                        Color4F(
                            0.38f,
                            0.74f,
                            1.00f,
                            0.09f * brightness));

                    // 中层冰蓝色光晕
                    glow->drawSegment(
                        p1,
                        p2,
                        10.0f,
                        Color4F(
                            0.48f,
                            0.83f,
                            1.00f,
                            0.20f * brightness));

                    // 内层浅蓝色亮边
                    glow->drawSegment(
                        p1,
                        p2,
                        5.0f,
                        Color4F(
                            0.65f,
                            0.90f,
                            1.00f,
                            0.45f * brightness));

                    // 最内层冰白色高光
                    glow->drawSegment(
                        p1,
                        p2,
                        2.0f,
                        Color4F(
                            0.85f,
                            0.96f,
                            1.00f,
                            0.65f * brightness));
                }
            },
            "playable_glow_animation");
    }
constexpr float kPreviewBottom = 18;
constexpr float kMaxAngle = 12;
constexpr float kThreshold = 10;
constexpr float kMinimumHandHeight = 147;
constexpr float kMaximumHandHeight = 235;
constexpr int kDynamicHandRange = 15;
constexpr int kSlide = 721;
constexpr int kDraw = 722;
constexpr float kFlight = .22f, kStagger = .07f, kHold = .35f, kReturn = .24f;

// 判断卡牌是否属于指向性目标类型（拖拽时卡牌悬停原位，由场景绘制瞄准箭头）。
bool Aimed(TargetType target) {
    return target == TargetType::SingleEnemy || target == TargetType::AllyOrSelf;
}
// 沿节点树向上检查当前节点及其祖先是否全部可见。
bool Visible(const Node* n) {
    for (; n; n = n->getParent()) if (!n->isVisible()) return false;
    return true;
}
// 根据手牌张数线性插值计算静止状态下的单牌高度（张数越多越紧凑）。
float RestingHeight(int count) {
    if (count <= 1) return kMaximumHandHeight;
    return std::max(kMinimumHandHeight,
        kMaximumHandHeight - (count - 1) *
        (kMaximumHandHeight - kMinimumHandHeight) / kDynamicHandRange);
}
float RestingScale(int count) {
    return RestingHeight(count) / kMinimumHandHeight;
}
}

bool HandLayer::init() {
    if (!Layer::init()) return false;
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
        if (drawing_ || pressed_ || pending_) return;
        auto id = Pick({e->getCursorX(), e->getCursorY()});
        if (hover_ != id) { hover_ = id; Layout(); }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](Touch* t, Event*) {
        if (drawing_ || pressed_ || pending_) return false;
        const auto id = Pick(t->getLocation());
        if (!id) return false;
        touch_id_ = t->getID();
        hover_ = pressed_ = id;
        Layout();
        return true;
    };
    listener->onTouchMoved = [this](Touch* t, Event*) { Move(t); };
    listener->onTouchEnded = [this](Touch* t, Event*) { Release(t); };
    listener->onTouchCancelled = [this](Touch* t, Event*) {
        if (touch_id_ == t->getID()) CancelDrag();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(listener, this);
    return true;
}

HandLayer::Slot* HandLayer::Find(CardInstanceId id) {
    if (id) for (auto& s : slots_) if (s.card.instance_id == id) return &s;
    return nullptr;
}

void HandLayer::Refresh(const PlayerSnapshot& player, CardInstanceId,
                        bool turn, std::function<void(CardInstanceId)>) {
    if (drawing_) {
        stopActionByTag(kDraw);
        FinishDraw();
    }
    if (pressed_) CancelDrag();
    energy_ = player.energy;
    turn_ = turn;
    std::vector<Slot> next;
    for (const auto& c : player.hand) {
        auto* old = Find(c.instance_id);
        if (old && old->card.card_id == c.card_id) {
            next.push_back(*old);
            next.back().previous_position = old->view->getPosition();
            next.back().previous_rotation = old->view->getRotation();
            next.back().fresh = false;
            old->view = nullptr;
            continue;
        }
        const auto& specs = card_factory::AllSpecs();
        auto info = std::find_if(specs.begin(), specs.end(),
            [&](const CardInfo& i) { return i.id == c.card_id; });
        if (info == specs.end()) continue;
        auto* view = CardView::Create(c, turn && energy_ >= info->cost, false, nullptr);
        if (!view) continue;
        view->setScale(CardView::kHandHeight / 700);
        view->setName("hand." + std::to_string(c.instance_id));
        addChild(view);
        next.push_back({c, view, info->target, info->cost});
        next.back().fresh = true;
    }
    for (auto& old : slots_) if (old.view) old.view->removeFromParent();
    slots_ = std::move(next);
    if (!Find(hover_)) hover_ = 0;
    if (!Find(pending_)) pending_ = 0;
    // 新牌直接出现在槽位；复用牌因张数变化而移动、缩放时走过渡。
    Layout(false);
}

CardInstanceId HandLayer::Pick(const Vec2& world) {
    if (!Visible(this)) return 0;
    auto point = convertToNodeSpace(world);
    if (point.y < 0) return 0;
    // 放大牌置顶，优先命中实际可见区域。下缘空出的窄带仍属于原槽位。
    auto* s = Find(hover_);
    if (s && s->view->expanded_) {
        auto local = s->view->visual_root_->convertToNodeSpace(world);
        if (Rect(0, 0, 500, 700).containsPoint(local)) return s->card.instance_id;
    }
    // 动画期间和预览底部的空隙保留原槽位，防止刚抬起就失去悬停。
    if (s && s->home.containsPoint(point)) return hover_;
    for (auto it = slots_.rbegin(); it != slots_.rend(); ++it)
        if (it->view->Hit(world)) return it->card.instance_id;
    return 0;
}

void HandLayer::Layout(bool instant) {
    if (drawing_ || slots_.empty()) return;
    const auto size = getContentSize();
    const int count = static_cast<int>(slots_.size());
    const float height = RestingHeight(count);
    const float width = height * 5 / 7;
    const float rest_scale = RestingScale(count);
    const float base_scale = CardView::kHandHeight / 700;
    constexpr float previewHalf = CardView::kPreviewHeight * 5 / 14;
    constexpr float previewY = kPreviewBottom + CardView::kPreviewHeight / 2 - CardView::kPreviewLift;
    // 放大后的旋转外缘也留在 920 宽手牌区内，不侵入抽牌堆和弃牌堆。
    const float fan_angle = std::min(kMaxAngle, 3.f * (count - 1));
    const float radians = CC_DEGREES_TO_RADIANS(fan_angle);
    const float edge = (width * std::cos(radians) + height * std::sin(radians)) * .5f;
    const float span = std::max(0.f, size.width - 2 * edge);
    const float step = count == 1 ? 0.f : std::min(span / (count-1), height * .64f);
    const auto focus = pressed_ ? pressed_ : hover_;
    auto* active = Find(focus);
    const int index = active ? static_cast<int>(active - slots_.data()) : -1;
    const bool spread = active && (!dragging_ || Aimed(active->target));
    const float first = (size.width - step*(count-1)) / 2;
    // 左右各自均摊让位距离，避免把全部遮挡集中在紧邻预览的两张牌上。
    const float clearance = previewHalf + width / 2 + 8;
    const float available = std::max(0.f, span - 2*clearance);
    const float minGap = std::min(42.f, available / std::max(1, count-3));
    auto margin = [&](int sideCount) {
        const float room = sideCount > 0 ? edge + clearance + (sideCount-1)*minGap : previewHalf;
        return std::min(size.width / 2, room);
    };
    const int rightCount = count-1-index;
    const float center = std::clamp(first + index*step, margin(index), size.width-margin(rightCount));
    auto sideStep = [&](float room, int n) {
        return std::clamp((room-edge-clearance)/std::max(1,n-1), 0.f, step);
    };
    const float leftStep = sideStep(center, index);
    const float rightStep = sideStep(size.width-center, rightCount);
    for (int i = 0; i < count; ++i) {
        auto& s = slots_[i];
        const auto id = s.card.instance_id;
        auto* v = s.view;
        const bool drag = dragging_ && id == pressed_;
        const bool expand = id == focus;
        const bool down = id == pressed_ && !attempted_;
        const bool snap = instant || s.fresh;
        using F = CardView::Focus;
        F state = F::Idle;
        if (drag) state = valid_ ? F::Valid : F::Drag;
        else if (down) state = F::Press;
        else if (id == hover_) state = F::Hover;
        v->ApplyVisualState(state, expand, turn_ && energy_ >= s.cost, turn_ && energy_ < s.cost,
                            rest_scale, snap || drag);
        // 能量足够时显示流转光效
        const bool canPlay =
            turn_ &&
            energy_ >= s.cost &&
            !drag &&
            !drawing_ &&
            !pending_;

        // 首次创建流光节点
        if (canPlay)
        {
            CreatePlayableGlow(v->visual_root_);
        }

        // 根据当前能量控制流光
        auto* playableGlow =
            v->visual_root_->getChildByName(
                "playable_glow");

        if (playableGlow)
        {
            playableGlow->setVisible(canPlay);
        }
        v->setLocalZOrder(id == focus ? count+1 : i);
        float x = first + i*step;
        const float u = count == 1 ? 0.f : 2.f*i/(count-1) - 1;
        const float angle = u * std::min(kMaxAngle, 3.f*(count-1));
        const float top = height * (.55f - .115f*u*u);
        const float y = top - height * .5f * std::cos(CC_DEGREES_TO_RADIANS(angle));
        const float hitWidth = count == 1 ? width : std::min(width, step);
        s.home = Rect(x-hitWidth/2, 0, hitWidth, top);
        if (spread && size.width >= width) {
            if (i == index) x = center;
            else if (i > index) {
                x = std::min(center + clearance + (i-index-1)*rightStep, size.width-edge);
            } else {
                x = std::max(center - clearance - (index-i-1)*leftStep, edge);
            }
        }
        v->stopActionByTag(kSlide);
        if (drag && !Aimed(s.target)) {
            v->setRotation(0);
            v->setScale(base_scale);
            s.fresh = false;
            continue;
        }
        const Vec2 position(x, expand ? previewY : y);
        const float rotation = expand ? 0 : angle;
        // 指向牌起拖后场景立即读取一次箭头锚点。
        if (snap || drag || (v->getPosition().distance(position) < .5f &&
                                std::abs(v->getRotation()-rotation) < .1f)) {
            v->setPosition(position);
            v->setRotation(rotation);
            v->setScale(base_scale);
            if (s.previous_position == Vec2::ZERO) {
                s.previous_position = position;
                s.previous_rotation = rotation;
            }
        } else {
            auto* slide = EaseSineOut::create(Spawn::create(MoveTo::create(.14f, position),
                RotateTo::create(.14f, rotation), nullptr));
            slide->setTag(kSlide);
            v->runAction(slide);
        }
        s.fresh = false;
    }
}

void HandLayer::Move(Touch* t) {
    if (!pressed_ || touch_id_ != t->getID()) return;
    if (!Visible(this)) { CancelDrag(); return; }
    const auto id = pressed_;
    const Vec2 world = t->getLocation();
    // GLView 已折算设计分辨率，直接比较触点距离，避免投影转换造成阈值边界误差。
    if (!attempted_ && t->getLocationInView().distance(t->getStartLocationInView()) >= kThreshold) {
        attempted_ = true;
        auto begin = drag_.on_begin;
        bool allowed = begin && begin(id);
        if (pressed_ != id) return;
        dragging_ = allowed;
        Layout();
    }
    if (!dragging_) return;
    auto move = drag_.on_move;
    const bool valid = move && move(id, world);
    if (pressed_ != id) return;
    if (valid != valid_) { valid_ = valid; Layout(); }
    auto* s = Find(id);
    if (s && !Aimed(s->target)) s->view->setPosition(convertToNodeSpace(world));
}

void HandLayer::Release(Touch* t) {
    if (!pressed_ || touch_id_ != t->getID()) return;
    if (!Visible(this)) { CancelDrag(); return; }
    const auto id = pressed_;
    const auto point = t->getLocation();
    const bool drop = dragging_;
    pressed_ = 0;
    touch_id_ = -1;
    dragging_ = attempted_ = valid_ = false;
    hover_ = drop ? 0 : Pick(point);
    if (drop) {
        auto submit = drag_.on_drop;
        pending_ = id;
        if (submit && submit(id, point)) return;
        pending_ = 0;
    }
    Layout();
}

void HandLayer::CancelDrag() {
    const auto id = dragging_ ? pressed_ : 0;
    hover_ = pressed_ = 0;
    touch_id_ = -1;
    dragging_ = attempted_ = valid_ = false;
    Layout();
    auto cancel = drag_.on_cancel;
    if (id && cancel) cancel(id);
}

void HandLayer::onExit() {
    if (drawing_) {
        stopActionByTag(kDraw);
        FinishDraw();
    }
    CancelDrag();
    Layer::onExit();
}

void HandLayer::SetDragCallbacks(HandDragCallbacks callbacks) {
    drag_ = std::move(callbacks);
}

void HandLayer::SetPlayAnimationLayout(const Vec2& showcase, const Vec2& discard) {
    showcase_ = showcase;
    discard_ = discard;
    has_layout_ = true;
}

void HandLayer::SetDrawAnimationLayout(const Vec2& draw) {
    draw_ = draw;
    has_draw_layout_ = true;
}

void HandLayer::FinishDraw() {
    drawing_ = false;
    for (auto& s : slots_) {
        s.view->setVisible(true);
        s.view->setScale(CardView::kHandHeight / 700);
    }
    Layout(true);
}

float HandLayer::PlayDrawAnimation(const std::vector<CardInstanceId>& ids) {
    if (!has_draw_layout_ || drawing_ || pending_ || ids.empty()) return 0;
    std::vector<Slot*> batch;
    for (auto id : ids) {
        auto* slot = Find(id);
        if (slot && std::find(batch.begin(), batch.end(), slot) == batch.end())
            batch.push_back(slot);
    }
    if (batch.empty()) return 0;
    CancelDrag();
    Layout(true);
    const int count = static_cast<int>(batch.size());
    const float width = count <= 2 ? 225.f : count == 3 ? 210.f : count == 4 ? 190.f :
        std::min(175.f, 1170.f / count - 15.f);
    const float collect = kFlight + kStagger * (count - 1) + kHold;
    const float duration = collect + kReturn;
    const float rest_scale = RestingScale(static_cast<int>(slots_.size()));
    const float base_scale = CardView::kHandHeight / 700;
    const float rest_outer_scale = RestingHeight(static_cast<int>(slots_.size())) / 700;
    const Vec2 origin = convertToNodeSpace(draw_);
    const Vec2 center = has_layout_ ? convertToNodeSpace(showcase_) :
        convertToNodeSpace(Director::getInstance()->getVisibleOrigin() +
                           Director::getInstance()->getVisibleSize() * .5f);

    // 共用一条时间轴，直接移动无点击监听的战斗牌，最后恢复费用状态与扇形层级。
    struct Motion {
        CardView* view;
        Vec2 start, display, home;
        float rotation, angle;
        int index;
    };
    std::vector<Motion> motions;
    for (auto& slot : slots_) {
        auto* view = slot.view;
        const auto it = std::find(batch.begin(), batch.end(), &slot);
        int i = it == batch.end() ? -1 : static_cast<int>(it - batch.begin());
        Vec2 display = center + Vec2((i - (count - 1) * .5f) * (width + 15), 0);
        motions.push_back({view, slot.previous_position, display, view->getPosition(),
                           slot.previous_rotation, view->getRotation(), i});
        if (i >= 0) {
            view->setLocalZOrder(100 + i);
            view->ApplyVisualState(CardView::Focus::Idle, false, true, false, 1.f, true);
        }
    }
    drawing_ = true;
    // 抽牌动画期间隐藏流光
    for (auto& slot : slots_)
    {
        auto* glow =
            slot.view->visual_root_->getChildByName(
                "playable_glow");

        if (glow)
        {
            glow->setVisible(false);
        }
    }
    auto animate = [motions, origin, width, collect, rest_scale, base_scale, rest_outer_scale](float t) {
        float r = std::clamp((t - collect) / kReturn, 0.f, 1.f);
        r = r * r * (3 - 2 * r);
        for (const auto& m : motions) {
            auto* v = m.view;
            if (m.index < 0) {
                v->setPosition(m.start.lerp(m.home, r));
                v->setRotation(m.rotation + (m.angle - m.rotation) * r);
                continue;
            }
            float p = std::clamp((t - m.index * kStagger) / kFlight, 0.f, 1.f);
            v->setVisible(p > 0);
            float f = 1 - (1 - p) * (1 - p);
            float arc = std::sin(p * 3.14159265f);
            Vec2 pos = origin.lerp(m.display, f) + Vec2(0, 38 * arc * arc);
            v->setPosition(pos.lerp(m.home, r));
            v->setRotation(-13 * (1 - f) + m.angle * r);
            // 外层基准盒不变；内层从原有飞出尺寸过渡到当前张数的静止比例。
            const float flight = (49 + (width - 49) * f) / 500;
            v->visual_root_->setScale((flight + (rest_outer_scale - flight) * r) / base_scale);
        }
    };
    animate(0);
    auto* action = Sequence::create(ActionFloat::create(duration, 0, duration, animate),
        CallFunc::create([this] { FinishDraw(); }), nullptr);
    action->setTag(kDraw);
    runAction(action);
    return duration;
}

void HandLayer::NotifyPlayResult(CardInstanceId id, bool success) {
    if (pending_ && pending_ != id) return;
    pending_ = 0;
    auto* slot = Find(id);
    if (!slot || !success) { Layout(); return; }
    // 场景随即刷新快照，动画用独立的无输入副本。
    if (has_layout_) {
        auto* copy = CardView::Create(slot->card.card_id);
        if (copy) {
            addChild(copy, 1000);
            copy->setPosition(convertToNodeSpace(slot->view->visual_root_->convertToWorldSpace({250,350})));
            copy->setScale(slot->view->getScale() * slot->view->visual_root_->getScale());
            copy->runAction(Sequence::create(
                Spawn::create(MoveTo::create(.17f, convertToNodeSpace(showcase_)),
                              ScaleTo::create(.17f, .45f), nullptr),
                DelayTime::create(.16f),
                Spawn::create(MoveTo::create(.22f, convertToNodeSpace(discard_)),
                              ScaleTo::create(.22f, .03f), nullptr),
                RemoveSelf::create(), nullptr));
        }
    }
    slot->view->removeFromParent();
    slots_.erase(slots_.begin() + (slot - slots_.data()));
    hover_ = 0;
    Layout();
}
