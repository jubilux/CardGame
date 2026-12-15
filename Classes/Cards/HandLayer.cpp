#include "Cards/HandLayer.h"
#include "Cards/CardFactory.h"
#include "Cards/CardView.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace cocos2d;
namespace {
constexpr float kHeight = 200;
constexpr float kWidth = kHeight * 5 / 7;
constexpr float kThreshold = 10;
constexpr int kSlide = 721;

bool Aimed(TargetType target) {
    return target == TargetType::SingleEnemy || target == TargetType::AllyOrSelf;
}
bool Visible(const Node* n) {
    for (; n; n = n->getParent()) if (!n->isVisible()) return false;
    return true;
}
}

bool HandLayer::init() {
    if (!Layer::init()) return false;
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* e) {
        if (pressed_ || pending_) return;
        auto id = Pick({e->getCursorX(), e->getCursorY()});
        if (hover_ != id) { hover_ = id; Layout(); }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    auto* listener = EventListenerTouchOneByOne::create();
    listener->setSwallowTouches(true);
    listener->onTouchBegan = [this](Touch* t, Event*) {
        if (pressed_ || pending_) return false;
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

void HandLayer::Refresh(const PlayerSnapshot& player, CardInstanceId selected,
                        bool turn, std::function<void(CardInstanceId)> click) {
    if (pressed_) CancelDrag();
    click_ = std::move(click);
    energy_ = player.energy;
    turn_ = turn;
    std::vector<Slot> next;
    for (const auto& c : player.hand) {
        auto* old = Find(c.instance_id);
        if (old && old->card.card_id == c.card_id) {
            next.push_back(*old);
            old->view = nullptr;
            continue;
        }
        const auto& specs = card_factory::AllSpecs();
        auto info = std::find_if(specs.begin(), specs.end(),
            [&](const CardInfo& i) { return i.id == c.card_id; });
        if (info == specs.end()) continue;
        auto* view = CardView::Create(c, turn && energy_ >= info->cost, false,
            [this](CardInstanceId id) { auto fn = click_; if (fn) fn(id); });
        if (!view) continue;
        view->setScale(kHeight / 700);
        view->setName("hand." + std::to_string(c.instance_id));
        addChild(view);
        next.push_back({c, view, info->target, info->cost});
    }
    for (auto& old : slots_) if (old.view) old.view->removeFromParent();
    slots_ = std::move(next);
    selected_ = Find(selected) ? selected : 0;
    if (!Find(hover_)) hover_ = 0;
    if (!Find(pending_)) pending_ = 0;
    Layout(true);
}

CardInstanceId HandLayer::Pick(const Vec2& world) {
    if (!Visible(this)) return 0;
    auto point = convertToNodeSpace(world);
    const auto size = getContentSize();
    // 放大牌置顶，优先命中实际可见区域。下缘空出的窄带仍属于原槽位。
    auto* s = Find(selected_ ? selected_ : hover_);
    if (s && s->view->expanded_) {
        auto local = s->view->visual_root_->convertToNodeSpace(world);
        if (Rect(0, 0, 500, 700).containsPoint(local)) return s->card.instance_id;
    }
    if (std::abs(point.y - size.height / 2) <= kHeight / 2) {
        for (auto it = slots_.rbegin(); it != slots_.rend(); ++it)
            if (it->view->Hit(world)) return it->card.instance_id;
    }
    return 0;
}

void HandLayer::Layout(bool instant) {
    if (slots_.empty()) return;
    const auto size = getContentSize();
    const int count = static_cast<int>(slots_.size());
    const float step = count == 1 ? 0.f : std::clamp((size.width-kWidth)/(count-1), 0.f, kWidth+14);
    const auto focus = dragging_ ? pressed_ : selected_ ? selected_ : hover_;
    auto* active = Find(focus);
    const int index = active ? static_cast<int>(active - slots_.data()) : -1;
    const bool spread = active && (!dragging_ || Aimed(active->target));
    const float first = (size.width - step*(count-1)) / 2;
    const float margin = std::min(size.width / 2, kWidth * .75f);
    const float center = std::clamp(first + index*step, margin, size.width-margin);
    // 右邻宝石位于左上角，须让出整块放大区域。逐级消化位移，避免挤掉末张。
    const float gap = std::min(42.f, step * .7f);
    for (int i = 0; i < count; ++i) {
        auto& s = slots_[i];
        const auto id = s.card.instance_id;
        auto* v = s.view;
        const bool drag = dragging_ && id == pressed_;
        const bool expand = id == focus && (!drag || Aimed(s.target));
        const bool down = id == pressed_ && !attempted_;
        using F = CardView::Focus;
        F state = F::Idle;
        if (drag) state = valid_ ? F::Valid : F::Drag;
        else if (id == selected_) state = down ? F::SelectedPress : F::Selected;
        else if (down) state = F::Press;
        else if (id == hover_) state = F::Hover;
        v->ApplyVisualState(state, expand, turn_ && energy_ >= s.cost, turn_ && energy_ < s.cost);
        v->setLocalZOrder(id == focus ? count+1 : i);
        float x = first + i*step;
        if (spread && size.width >= kWidth) {
            if (i == index) x = center;
            else if (i > index) {
                const float space = center + 1.25f*kWidth + 3 + (i-index-1)*gap;
                x = std::min(std::max(x, space), size.width - kWidth/2 - (count-1-i)*gap);
            } else {
                constexpr float offset[] = {0, 24, 10, 3};
                if (index-i <= 3) x = std::max(kWidth/2 + i*gap, x-offset[index-i]);
            }
        }
        v->stopActionByTag(kSlide);
        if (drag && !Aimed(s.target)) continue;
        Vec2 position(x, size.height / 2);
        if (instant || v->getPosition().distance(position) < .5f) v->setPosition(position);
        else {
            auto* slide = EaseSineOut::create(MoveTo::create(.14f, position));
            slide->setTag(kSlide);
            v->runAction(slide);
        }
    }
}

void HandLayer::Move(Touch* t) {
    if (!pressed_ || touch_id_ != t->getID()) return;
    if (!Visible(this)) { CancelDrag(); return; }
    const auto id = pressed_;
    const Vec2 world = t->getLocation();
    if (!attempted_ && world.distance(t->getStartLocation()) >= kThreshold) {
        attempted_ = true;
        auto begin = drag_.on_begin;
        bool allowed = begin && begin(id);
        if (pressed_ != id) return;
        dragging_ = allowed;
        if (allowed) selected_ = 0;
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
    const bool click = !attempted_ && point.distance(t->getStartLocation()) < kThreshold &&
                       Pick(point) == id;
    pressed_ = 0;
    touch_id_ = -1;
    dragging_ = attempted_ = valid_ = false;
    hover_ = click ? id : 0;
    if (drop) {
        auto submit = drag_.on_drop;
        pending_ = id;
        if (submit && submit(id, point)) return;
        pending_ = 0;
    }
    Layout();
    if (click) {
        if (auto* slot = Find(id)) slot->view->TriggerClick();
    }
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
    selected_ = hover_ = 0;
    Layout();
}
