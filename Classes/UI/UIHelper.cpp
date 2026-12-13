#include "UIHelper.h"

#include "audio/include/AudioEngine.h"
#include "base/CCRefPtr.h"
#include "base/ccUTF8.h"
#include "ui/UIScale9Sprite.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <new>
#include <random>
#include <utility>
#include <vector>

namespace ui_helper {
using namespace cocos2d;

namespace {
constexpr auto kDefaultFont = "fonts/SourceHanSerifSC-Regular.otf";
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
constexpr auto kFallbackFont = "Microsoft YaHei";
#else
constexpr auto kFallbackFont = "Arial";
#endif
constexpr int kOverlay = 10000;
constexpr auto kConfirmName = "ui.confirm";
constexpr auto kToastName = "ui.toast";
constexpr auto kButtonClick = "ui/button/click.ogg";
constexpr auto kButtonHover = "ui/button/hover.ogg";
constexpr auto kToastNormalSfx = "ui/toast/normal.ogg";
constexpr auto kToastErrorSfx = "ui/toast/error.ogg";
constexpr auto kConfirmOpen = "ui/confirm/open.ogg";
constexpr auto kConfirmHover = "ui/confirm/hover.ogg";
constexpr auto kConfirmAccept = "ui/confirm/accept.ogg";
constexpr auto kConfirmCancel = "ui/confirm/cancel.ogg";
constexpr float kSfxVolume = 1.0f;
constexpr auto kHoverSfxInterval = std::chrono::milliseconds(130);
constexpr auto kToastFont = "fonts/SourceHanSerifSC-Medium.otf";
constexpr float kToastFontSize = 24;
constexpr float kToastLineStep = 32;
constexpr float kToastHeight = 54;
constexpr float kToastMinWidth = 300;
constexpr float kToastMaxWidth = 560;
constexpr float kToastTextInset = 80;
constexpr float kToastRuneInset = 42;
constexpr float kToastAppear = 0.18f;
constexpr float kToastHold = 1.52f;
constexpr float kToastDisappear = 0.35f;
constexpr float kToastExtraLine = 0.40f;
constexpr float kToastShakeStep = 0.03f;
constexpr auto kToastMoteAtlas = "ui/toast/particles/motes.png";
constexpr auto kToastMoteHalo = "ui/toast/particles/halo.png";
constexpr auto kToastEntryMotes = "ui.toast.entry-motes";
constexpr auto kToastHoldMotes = "ui.toast.hold-motes";
constexpr auto kToastExitMotes = "ui.toast.exit-motes";
const Rect kToastSlice(80, 12, 256, 30);

struct ToastPalette {
    Color3B base;
    Color3B glow;
    Color4B text;
};

const ToastPalette kToastNormal{{33, 59, 69}, {115, 203, 187}, {224, 238, 229, 255}};
const ToastPalette kToastError{{61, 37, 46}, {219, 128, 108}, {244, 214, 199, 255}};

struct ToastMote {
    float inset;  // A negative inset is measured from the right edge.
    float height_fraction;
    float horizontal_drift;
    float rise;
    float scale;
    int tile;
    uint8_t opacity;
};

constexpr int kToastSparkTile = 2;
constexpr ToastMote kToastMotes[] = {
    {  8, 0.37f, 23,  9, 0.95f, 0, 186},
    { 18, 0.68f, 20,  6, 1.02f, 1, 207},
    { 28, 0.24f, 13,  5, 0.80f, 0, 149},
    { 34, 0.57f, 15,  9, 0.78f, 0, 171},
    { -6, 0.64f, 21, 10, 0.90f, 0, 179},
    {-16, 0.33f, 23,  7, 1.08f, 1, 202},
    {-28, 0.73f, 15,  6, 0.84f, 0, 164},
    {-33, 0.48f, 12,  5, 0.78f, 0, 149},
    { 14, 0.47f, 16,  5, 0.87f, kToastSparkTile, 227},
    {-20, 0.56f, 18,  7, 0.82f, kToastSparkTile, 215},
};
constexpr ToastMote kToastReadingMotes[] = {
    { 19, 0.44f, 2.0f, 5, 0.69f, 0, 130},
    {-12, 0.63f, 1.5f, 6, 0.71f, 1, 124},
    {-31, 0.29f, 2.5f, 4, 0.63f, 0, 112},
};

void PlayHoverSfx(const char* path) {
    using Clock = std::chrono::steady_clock;
    static auto last_play = Clock::now() - kHoverSfxInterval;
    const auto now = Clock::now();
    if (now - last_play < kHoverSfxInterval) return;
    last_play = now;
    PlaySfx(path);
}

void ApplyDefaultFont(Label& label, float size) {
    if (label.setTTFConfig(TTFConfig(kDefaultFont, size))) return;
    label.setSystemFontName(kFallbackFont);
    label.setSystemFontSize(size);
}

Node* ToastHost(Node* parent) {
    if (auto* scene = parent->getScene()) return scene;
    return parent;
}

bool HasVisibleDialog(const Node* host) {
    bool found = false;
    host->enumerateChildren("//ui[.]confirm", [&found](Node* dialog) {
        for (auto* node = dialog; node; node = node->getParent()) {
            if (!node->isVisible()) return false;
        }
        found = true;
        return true;
    });
    return found;
}

class Toast final : public Node {
    enum class MotePhase { Entry, Hold, Exit };

public:
    CREATE_FUNC(Toast);

    void SetMessage(const std::string& message, bool is_error) {
        is_error_ = is_error;
        const auto& palette = is_error ? kToastError : kToastNormal;
        setCascadeOpacityEnabled(true);
        setAnchorPoint(Vec2::ANCHOR_MIDDLE);

        panels_[0] = MakePanel("ui/toast/fill.png", palette.base, 0);
        panels_[1] = MakePanel("ui/toast/glow.png", palette.glow, 1);
        for (auto*& rune : runes_) {
            rune = Sprite::create("ui/toast/rune.png");
            if (!rune) continue;
            rune->setColor(palette.glow);
            rune->setScale(CC_CONTENT_SCALE_FACTOR());
            addChild(rune, 2);
        }
        if (!panels_[0]) {
            fallback_ = LayerColor::create(Color4B(palette.base, 223));
            addChild(fallback_);
        }

        label_ = Label::create();
        if (label_->setTTFConfig(TTFConfig(kToastFont, kToastFontSize))) {
            label_->setLineHeight(kToastLineStep);
        } else {
            ApplyDefaultFont(*label_, kToastFontSize);
        }
        label_->setString(message);
        label_->setTextColor(palette.text);
        label_->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
        label_->enableShadow(Color4B(8, 15, 22, 182), Size(0, -1));
        addChild(label_, 3, "ui.toast.message");
    }

    bool Matches(const std::string& message, bool is_error) const {
        return is_error_ == is_error && label_->getString() == message;
    }

    void Present(const Vec2& center, float scale, float max_width, bool new_message) {
        stopAllActions();
        const auto old_size = getContentSize();
        SetLayout(max_width);
        setScale(scale);
        if (auto* motes = getChildByName(kToastExitMotes)) removeChild(motes);
        if (!old_size.equals(getContentSize())) {
            if (auto* motes = getChildByName(kToastEntryMotes)) removeChild(motes);
            if (auto* motes = getChildByName(kToastHoldMotes)) removeChild(motes);
        }

        Vector<FiniteTimeAction*> actions;
        float hold = kToastHold + kToastExtraLine * (lines_ - 1);
        if (new_message) {
            setOpacity(0);
            setPosition(center - Vec2(0, 8 * scale));
            SpawnMotes(MotePhase::Entry);
            actions.pushBack(Spawn::createWithTwoActions(
                FadeIn::create(kToastAppear), EaseSineOut::create(MoveTo::create(kToastAppear, center))));
            if (is_error_) {
                for (const float offset : {3.0f, -2.0f, 1.0f, 0.0f}) {
                    actions.pushBack(MoveTo::create(kToastShakeStep, center + Vec2(offset * scale, 0)));
                }
                hold -= 4 * kToastShakeStep;
            }
        } else if (getOpacity() < 255 || !getPosition().equals(center)) {
            // A repeat while fading restores the existing node from its current pose.
            actions.pushBack(Spawn::createWithTwoActions(
                FadeTo::create(0.12f, 255), MoveTo::create(0.12f, center)));
        }
        actions.pushBack(CallFunc::create([this] { SpawnMotes(MotePhase::Hold); }));
        actions.pushBack(DelayTime::create(hold));
        actions.pushBack(CallFunc::create([this] {
            if (auto* motes = getChildByName(kToastHoldMotes)) removeChild(motes);
            SpawnMotes(MotePhase::Exit);
        }));
        actions.pushBack(Spawn::createWithTwoActions(
            FadeOut::create(kToastDisappear), MoveTo::create(kToastDisappear, center + Vec2(0, 10 * scale))));
        actions.pushBack(RemoveSelf::create());
        runAction(Sequence::create(actions));
    }

private:
    void SpawnMotes(MotePhase phase) {
        const bool appearing = phase == MotePhase::Entry;
        const bool holding = phase == MotePhase::Hold;
        const auto* group_name = holding ? kToastHoldMotes : (appearing ? kToastEntryMotes : kToastExitMotes);
        if (getChildByName(group_name)) return;
        auto* cache = Director::getInstance()->getTextureCache();
        auto* atlas = cache->addImage(kToastMoteAtlas);
        if (!atlas) return;
        atlas->setAliasTexParameters();
        auto* halo_texture = cache->addImage(kToastMoteHalo);
        if (halo_texture) halo_texture->setAntiAliasTexParameters();

        auto* layer = Node::create();
        if (!layer) return;
        layer->setCascadeOpacityEnabled(true);
        const auto size = getContentSize();
        const Color3B accent = is_error_ ? Color3B(218, 154, 136) : Color3B(140, 218, 191);
        const Color3B white = is_error_ ? Color3B(240, 222, 213) : Color3B(222, 245, 236);
        const float lifetime = appearing ? (is_error_ ? 0.39f : 0.46f) : kToastDisappear;
        const auto* placements = holding ? kToastReadingMotes : kToastMotes;
        const auto count = holding ? std::size(kToastReadingMotes) : std::size(kToastMotes);

        for (size_t index = 0; index < count; ++index) {
            const auto& mote = placements[index];
            if (!appearing && mote.tile == kToastSparkTile) continue;
            constexpr float tile_size = 8;
            auto* core = Sprite::createWithTexture(atlas, CC_RECT_PIXELS_TO_POINTS(
                Rect(mote.tile * tile_size, 0, tile_size, tile_size)));
            if (!core) continue;
            const float scale = mote.scale * CC_CONTENT_SCALE_FACTOR();
            core->setScale(scale);
            core->setColor(mote.tile == 0 ? accent : white);
            core->setOpacity(phase == MotePhase::Exit ? mote.opacity : 0);

            if (halo_texture) {
                if (auto* halo = Sprite::createWithTexture(halo_texture)) {
                    halo->setPosition(core->getContentSize() * 0.5f);
                    halo->setColor(mote.tile == 0 ? accent : white);
                    halo->setOpacity(holding ? 40 : (mote.tile == 0 ? 65 : 87));
                    core->setCascadeOpacityEnabled(true);
                    core->addChild(halo, -1);
                }
            }

            const bool left = mote.inset > 0;
            const float edge_x = left ? mote.inset : size.width + mote.inset;
            const float inward = (left ? 1 : -1) * mote.horizontal_drift * (is_error_ ? 0.82f : 1);
            core->setPosition(edge_x - (appearing ? inward : 0), size.height * mote.height_fraction);
            layer->addChild(core);

            if (holding) {
                // Only these fixed sprites drift in place. Refresh extends their existing motion.
                const float half_cycle = 0.76f + 0.16f * index;
                const Vec2 rise(inward, mote.rise);
                auto* upward = Spawn::createWithTwoActions(EaseSineInOut::create(MoveBy::create(half_cycle, rise)),
                    EaseSineInOut::create(FadeTo::create(half_cycle, mote.opacity)));
                auto* downward = Spawn::createWithTwoActions(EaseSineInOut::create(MoveBy::create(half_cycle, -rise)),
                    EaseSineInOut::create(FadeTo::create(half_cycle, mote.opacity - 47)));
                core->runAction(RepeatForever::create(Sequence::createWithTwoActions(upward, downward)));
                continue;
            }
            auto* drift = EaseSineInOut::create(MoveBy::create(lifetime,
                Vec2(appearing ? inward : -inward, mote.rise)));
            if (appearing) {
                constexpr float reveal = 0.10f;
                constexpr float linger = 0.10f;
                auto* shimmer = Sequence::create(FadeTo::create(reveal, mote.opacity), DelayTime::create(linger),
                                                FadeOut::create(lifetime - reveal - linger), nullptr);
                core->runAction(Spawn::createWithTwoActions(drift, shimmer));
            } else {
                core->runAction(Spawn::create(drift, EaseSineIn::create(FadeOut::create(lifetime)),
                                              ScaleTo::create(lifetime, scale * 0.60f), nullptr));
            }
        }
        if (layer->getChildrenCount() == 0) return;
        // Keep the particles in panel space and below the label. Removal also cancels their actions.
        layer->setCameraMask(getCameraMask());
        addChild(layer, 2, group_name);
        if (!holding) layer->runAction(Sequence::create(DelayTime::create(lifetime), RemoveSelf::create(), nullptr));
    }

    ui::Scale9Sprite* MakePanel(const char* path, const Color3B& color, int z) {
        auto* sprite = ui::Scale9Sprite::create(CC_RECT_PIXELS_TO_POINTS(kToastSlice), path);
        if (!sprite) return nullptr;
        sprite->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
        sprite->setColor(color);
        sprite->setScale(CC_CONTENT_SCALE_FACTOR());
        addChild(sprite, z);
        return sprite;
    }

    void SetLayout(float max_width) {
        if (max_width_ == max_width) return;
        max_width_ = max_width;
        label_->setDimensions(0, 0);
        const float natural_width = label_->getContentSize().width;
        const float fitted = std::ceil(natural_width) + 2 * kToastTextInset;
        const float width = std::min(max_width, std::max(kToastMinWidth, fitted));
        const float available = width - 2 * kToastTextInset;
        if (natural_width > available) label_->setDimensions(available, 0);
        lines_ = std::max(1, label_->getStringNumLines());
        const float height = kToastHeight + (lines_ - 1) * kToastLineStep;
        const Size size(width, height);
        setContentSize(size);
        const Vec2 center(width / 2, height / 2);
        label_->setPosition(center);
        for (auto* panel : panels_) {
            if (!panel) continue;
            panel->setPreferredSize(size / CC_CONTENT_SCALE_FACTOR());
            panel->setPosition(center);
        }
        if (fallback_) fallback_->setContentSize(size);
        if (runes_[0]) runes_[0]->setPosition(kToastRuneInset, center.y);
        if (runes_[1]) runes_[1]->setPosition(width - kToastRuneInset, center.y);
    }

    ui::Scale9Sprite* panels_[2] = {};
    Sprite* runes_[2] = {};
    LayerColor* fallback_ = nullptr;
    Label* label_ = nullptr;
    bool is_error_ = false;
    float max_width_ = 0;
    int lines_ = 1;
};

constexpr auto kNormalFrame = "ui/button/normal.png";
constexpr auto kHoverFrame = "ui/button/hover.png";
constexpr auto kPressedFrame = "ui/button/pressed.png";
constexpr auto kDisabledFrame = "ui/button/disabled.png";
constexpr auto kCrystalAtlas = "ui/button/crystals.png";

// These are pixels in the 2x source files. Cocos expects cap insets in points.
const Rect kFrameCenter(24, 16, 192, 32);
constexpr float kCrystalWidth = 42;
constexpr float kCrystalHeight = 34;
constexpr float kCrystalInset = 23;
constexpr float kTitleInset = 42;
constexpr float kMinWidthForCrystals = 112;
constexpr float kMinHeightForCrystals = 42;
constexpr float kPressOffset = 2;

constexpr auto kButtonClickEffect = "ui.button.click-effect";
constexpr auto kClickShards = "ui/button/click-effect/shards.png";
constexpr auto kClickGlow = "ui/button/click-effect/glow.png";
constexpr float kClickEffectLifetime = 0.40f;

struct ClickShard {
    int tile;
    float edge_inset;
    Vec2 travel;
    float scale;
    float lifetime;
    Color3B color;
};

const ClickShard kClickShardsLayout[] = {
    {2,  11, {-17,  20}, 1.04f, 0.37f, {148, 239, 203}},
    {1,  26, { -2,  16}, 0.85f, 0.32f, {223, 244, 234}},
    {0,  12, {-13, -14}, 0.82f, 0.31f, {123, 213, 184}},
    {1, -12, { 17,  22}, 1.10f, 0.39f, {205, 249, 230}},
    {2, -25, {  4,  19}, 0.78f, 0.35f, {134, 224, 199}},
    {0, -11, { 14, -13}, 0.90f, 0.34f, {200, 233, 222}},
    {3, -21, { -5,  10}, 0.74f, 0.28f, {184, 156, 104}},
    {4,  24, {  0, -11}, 1.03f, 0.30f, {182, 230, 221}},
};

Texture2D* LoadClickTexture(const char* path, bool pixel_art) {
    auto* cache = Director::getInstance()->getTextureCache();
    if (auto* texture = cache->getTextureForKey(path)) return texture;
    auto* texture = cache->addImage(path);
    if (!texture) return nullptr;
    if (pixel_art) {
        texture->setAliasTexParameters();
    } else {
        texture->setAntiAliasTexParameters();
    }
    return texture;
}

void SpawnButtonClickEffect(ui::Button* button) {
    const auto size = button->getContentSize();
    if (!button->isRunning() || size.width <= 0 || size.height <= 0) return;
    auto* atlas = LoadClickTexture(kClickShards, true);
    if (!atlas) return;
    auto* burst = Node::create();
    if (!burst) return;
    auto* glow_texture = LoadClickTexture(kClickGlow, false);

    // Keep the effect in the button's transform and scene order, including ancestor clipping.
    constexpr float tile_size = 10;
    const float width_scale = std::min(1.0f, size.width / 100);
    for (const auto& shard : kClickShardsLayout) {
        auto* sprite = Sprite::createWithTexture(atlas, CC_RECT_PIXELS_TO_POINTS(
            Rect(shard.tile * tile_size, 0, tile_size, tile_size)));
        if (!sprite) continue;
        const bool crystal = shard.tile < 3;
        if (crystal && glow_texture) {
            if (auto* glow = Sprite::createWithTexture(glow_texture)) {
                glow->setPosition(sprite->getContentSize() * 0.5f);
                glow->setColor(Color3B(99, 208, 172));
                glow->setOpacity(82);
                sprite->setCascadeOpacityEnabled(true);
                sprite->addChild(glow, -1);
            }
        }

        const float x = shard.edge_inset * width_scale;
        const float y_inset = std::min(2.0f, size.height * 0.1f);
        sprite->setPosition(x > 0 ? x : size.width + x,
                            shard.travel.y > 0 ? size.height - y_inset : y_inset);
        sprite->setColor(shard.color);
        sprite->setOpacity(RandomHelper::random_int(crystal ? 205 : 154, crystal ? 245 : 199));
        sprite->setScale(shard.scale * CC_CONTENT_SCALE_FACTOR() * RandomHelper::random_real(0.90f, 1.06f));
        sprite->setRotation(RandomHelper::random_real(-8.0f, 8.0f));
        burst->addChild(sprite);

        const Vec2 travel((shard.travel.x + RandomHelper::random_real(-3.0f, 3.0f)) * width_scale,
                          shard.travel.y + RandomHelper::random_real(-2.0f, 3.0f));
        constexpr float hold = 0.06f;
        sprite->runAction(Spawn::create(
            EaseSineOut::create(MoveBy::create(shard.lifetime, travel)),
            RotateBy::create(shard.lifetime, RandomHelper::random_real(-12.0f, 12.0f)),
            Sequence::create(DelayTime::create(hold), FadeOut::create(shard.lifetime - hold), nullptr),
            nullptr));
    }

    if (burst->getChildrenCount() == 0) return;
    // Repeated releases replace the previous burst independently of callback delivery.
    if (auto* previous = button->getChildByName(kButtonClickEffect)) button->removeChild(previous);
    burst->setCameraMask(button->getCameraMask());
    button->addChild(burst, 1, kButtonClickEffect);
    burst->runAction(Sequence::create(DelayTime::create(kClickEffectLifetime), RemoveSelf::create(), nullptr));
}

enum class ButtonFace { Normal, Hover, Pressed, Disabled };
const Color3B kTitleColors[] = {
    {240, 234, 216}, {255, 244, 223}, {227, 224, 206}, {165, 175, 173},
};

class RelicButton final : public ui::Button {
public:
    static RelicButton* Create(const std::string& title, const Size& size,
                               std::function<void()> on_click) {
        auto* button = new (std::nothrow) RelicButton;
        if (!button || !button->init()) {
            delete button;
            return nullptr;
        }

        button->autorelease();
        button->ignoreContentAdaptWithSize(false);
        button->setContentSize(size);
        button->createTitleRendererIfNull();
        auto* label = button->getTitleRenderer();
        const float font_size = std::max(1.0f, std::min(22.0f, size.height * 0.43f));
        ApplyDefaultFont(*label, font_size);
        label->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
        label->setOverflow(Label::Overflow::SHRINK);
        label->enableWrap(false);
        label->enableShadow(Color4B(8, 15, 21, 255), Size(0, -1));
        button->setTitleText(title);
        button->ApplyFace(ButtonFace::Normal);
        button->addClickEventListener([callback = std::move(on_click)](Ref* sender) {
            // A widget can change state after it has claimed a touch.
            auto* button = static_cast<RelicButton*>(sender);
            if (!button->CanInteract()) return;
            PlaySfx(kButtonClick);
            SpawnButtonClickEffect(button);
            if (callback) callback();
            if (button->IsBehindDialog()) button->SetHovered(false);
        });
        return button;
    }

    void setEnabled(bool enabled) override {
        ui::Button::setEnabled(enabled);
        if (!enabled) setHighlighted(false);
    }

    void setTouchEnabled(bool enabled) override {
        ui::Button::setTouchEnabled(enabled);
        if (!enabled) {
            SetHovered(false);
            setHighlighted(false);
        }
    }

protected:
    bool init() override {
        if (!ui::Button::init()) return false;
        // The textures and the two-point inset provide the depth change on press.
        setPressedActionEnabled(false);
        setZoomScale(0);

        auto* cache = Director::getInstance()->getTextureCache();
        for (const auto* path : {kNormalFrame, kHoverFrame, kPressedFrame, kDisabledFrame, kCrystalAtlas}) {
            auto* texture = cache->addImage(path);
            if (!texture) {
                CCLOGERROR("RelicButton: failed to load %s", path);
                return true;  // Retain a usable native text button if resources are missing.
            }
            texture->setAliasTexParameters();
        }

        const Rect center = CC_RECT_PIXELS_TO_POINTS(kFrameCenter);
        loadTextures(kNormalFrame, kPressedFrame, kDisabledFrame);
        setScale9Enabled(true);
        setCapInsets(center);
        hover_frame_ = ui::Scale9Sprite::create(center, kHoverFrame);
        hover_frame_->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
        addProtectedChild(hover_frame_, -2);
        hover_frame_->setVisible(false);

        auto* atlas = cache->getTextureForKey(kCrystalAtlas);
        for (auto*& crystal : crystals_) {
            crystal = Sprite::createWithTexture(atlas, CrystalRect(ButtonFace::Normal));
            addProtectedChild(crystal, -2);
        }

        auto* mouse = EventListenerMouse::create();
        const auto update_hover = [this](EventMouse* event, bool moved) {
            const Vec2 point(event->getCursorX(), event->getCursorY());
            SetHovered(CanInteract() && hitTest(point, Camera::getVisitingCamera(), nullptr) &&
                       isClippingParentContainsPoint(point), moved);
        };
        mouse->onMouseMove = [update_hover](EventMouse* event) { update_hover(event, true); };
        mouse->onMouseUp = [update_hover](EventMouse* event) { update_hover(event, false); };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
        return true;
    }

    void onSizeChanged() override {
        ui::Button::onSizeChanged();
        if (hover_frame_) LayoutArtwork();
    }

    void updateTitleLocation() override {
        ui::Button::updateTitleLocation();
        const auto size = getContentSize();
        const float inset = HasRoomForCrystals() ? kTitleInset / CC_CONTENT_SCALE_FACTOR() : 5.0f;
        auto* label = getTitleRenderer();
        label->setVisible(size.width > inset * 2 && size.height > 4);
        label->setDimensions(std::max(1.0f, size.width - inset * 2),
                             std::max(1.0f, size.height - 8));
        if (face_ == ButtonFace::Pressed) label->setPositionY(size.height / 2 - kPressOffset);
    }

    void onPressStateChangedToNormal() override {
        ui::Button::onPressStateChangedToNormal();
        ApplyFace(hovered_ && CanInteract() ? ButtonFace::Hover : ButtonFace::Normal);
    }

    void onPressStateChangedToPressed() override {
        ui::Button::onPressStateChangedToPressed();
        ApplyFace(ButtonFace::Pressed);
    }

    void onPressStateChangedToDisabled() override {
        ui::Button::onPressStateChangedToDisabled();
        hovered_ = false;
        ApplyFace(ButtonFace::Disabled);
    }

    void onExit() override {
        if (auto* burst = getChildByName(kButtonClickEffect)) removeChild(burst);
        SetHovered(false);
        setHighlighted(false);
        ui::Button::onExit();
    }

private:
    bool CanInteract() {
        return isEnabled() && isTouchEnabled() && isVisible() &&
               isAncestorsEnabled() && isAncestorsVisible(this) && !IsBehindDialog();
    }

    bool IsBehindDialog() const {
        for (auto* child = static_cast<const Node*>(this); child->getParent(); child = child->getParent()) {
            auto* dialog = child->getParent()->getChildByName(kConfirmName);
            if (dialog && dialog != child && dialog->isVisible()) return true;
        }
        return false;
    }

    void SetHovered(bool hovered, bool moved = false) {
        if (hovered_ == hovered) return;
        hovered_ = hovered;
        if (isEnabled() && isBright() && !isHighlighted()) {
            ApplyFace(hovered ? ButtonFace::Hover : ButtonFace::Normal);
            if (hovered && moved) PlayHoverSfx(kButtonHover);
        }
    }

    bool HasRoomForCrystals() const {
        const auto size = getContentSize();
        return hover_frame_ && size.width >= kMinWidthForCrystals / CC_CONTENT_SCALE_FACTOR() &&
               size.height >= kMinHeightForCrystals / CC_CONTENT_SCALE_FACTOR();
    }

    static Rect CrystalRect(ButtonFace face) {
        return CC_RECT_PIXELS_TO_POINTS(Rect(0, static_cast<int>(face) * kCrystalHeight,
                                             kCrystalWidth, kCrystalHeight));
    }

    void LayoutArtwork() {
        const auto size = getContentSize();
        hover_frame_->setPreferredSize(size);
        hover_frame_->setPosition(size.width / 2, size.height / 2);
        const float x = kCrystalInset / CC_CONTENT_SCALE_FACTOR();
        const float y = size.height / 2 - (face_ == ButtonFace::Pressed ? kPressOffset : 0);
        crystals_[0]->setPosition(x, y);
        crystals_[1]->setPosition(size.width - x, y);
        for (auto* crystal : crystals_) crystal->setVisible(HasRoomForCrystals());
    }

    void ApplyFace(ButtonFace face) {
        face_ = face;
        if (hover_frame_) {
            const bool hover = face == ButtonFace::Hover;
            hover_frame_->setVisible(hover);
            if (face == ButtonFace::Normal || hover) getRendererNormal()->setVisible(!hover);
            for (auto* crystal : crystals_) crystal->setTextureRect(CrystalRect(face));
            // The requested size can match the source size, skipping onSizeChanged().
            LayoutArtwork();
        }
        if (_titleRenderer) {
            setTitleColor(kTitleColors[static_cast<int>(face)]);
            updateTitleLocation();
        }
    }

    ui::Scale9Sprite* hover_frame_ = nullptr;
    Sprite* crystals_[2] = {};
    ButtonFace face_ = ButtonFace::Normal;
    bool hovered_ = false;
};

constexpr float kConfirmWidth = 560;
constexpr float kConfirmHeight = 280;
constexpr float kConfirmBodyWidth = 440;
constexpr float kConfirmLineStep = 34;
constexpr float kConfirmAppear = 0.22f;
constexpr float kConfirmDisappear = 0.16f;
constexpr uint8_t kConfirmShade = 153;
constexpr auto kConfirmTitleFont = "fonts/SourceHanSerifSC-Heavy.otf";
constexpr auto kConfirmButtonFont = "fonts/SourceHanSerifSC-SemiBold.otf";
const Size kConfirmButtonSize(196, 48);
const Color4B kConfirmTitleColor(240, 228, 202, 255);
const Color4B kConfirmBodyColor(213, 225, 218, 255);
const Color4B kConfirmTextShadow(8, 15, 21, 255);

constexpr auto kConfirmGatherMotes = "ui.confirm.gather-motes";
constexpr auto kConfirmRestMotes = "ui.confirm.rest-motes";
constexpr auto kConfirmHoverMotes = "ui.confirm.hover-motes";
constexpr auto kConfirmCloseMotes = "ui.confirm.close-motes";
constexpr float kConfirmGatherTime = 0.30f;
const Color3B kConfirmJade(148, 229, 194);
const Color3B kConfirmFrost(222, 242, 232);

enum class ConfirmMoteShape { Dust, Diamond, Rune, Crystal };

class ConfirmMoteTextures {
public:
    explicit ConfirmMoteTextures(bool use_crystals) {
        auto* cache = Director::getInstance()->getTextureCache();
        dust_ = cache->addImage(kToastMoteAtlas);
        crystal_ = use_crystals ? cache->addImage(kClickShards) : nullptr;
        halo_ = cache->addImage(kToastMoteHalo);
        if (dust_) dust_->setAliasTexParameters();
        if (crystal_) crystal_->setAliasTexParameters();
        if (halo_) halo_->setAntiAliasTexParameters();
    }

    Sprite* Make(ConfirmMoteShape shape, float scale, bool cool_white, uint8_t halo_opacity) const {
        const bool crystal = shape == ConfirmMoteShape::Crystal;
        auto* atlas = crystal ? crystal_ : dust_;
        if (!atlas) return nullptr;
        const float tile = crystal ? 10 : 8;
        const float x = shape == ConfirmMoteShape::Rune ? 16 : (crystal ? 10 :
                        shape == ConfirmMoteShape::Diamond ? 8 : 0);
        auto* sprite = Sprite::createWithTexture(atlas, CC_RECT_PIXELS_TO_POINTS(Rect(x, 0, tile, tile)));
        if (!sprite) return nullptr;
        sprite->setScale(scale * CC_CONTENT_SCALE_FACTOR());
        const auto& tint = cool_white ? kConfirmFrost : kConfirmJade;
        sprite->setColor(tint);
        if (halo_) {
            if (auto* halo = Sprite::createWithTexture(halo_)) {
                halo->setPosition(sprite->getContentSize() * 0.5f);
                halo->setColor(tint);
                halo->setOpacity(halo_opacity);
                sprite->setCascadeOpacityEnabled(true);
                sprite->addChild(halo, -1);
            }
        }
        return sprite;
    }

private:
    Texture2D* dust_ = nullptr;
    Texture2D* crystal_ = nullptr;
    Texture2D* halo_ = nullptr;
};

void AttachConfirmMotes(Node* parent, Node* group, const char* name, float lifetime) {
    if (group->getChildrenCount() == 0) return;
    group->setCascadeOpacityEnabled(true);
    group->setCameraMask(parent->getCameraMask());
    parent->addChild(group, 1, name);
    if (lifetime > 0) {
        group->runAction(Sequence::create(DelayTime::create(lifetime), RemoveSelf::create(), nullptr));
    }
}

void CenterConfirmText(Label* label, const Vec2& center) {
    const auto size = label->getContentSize();
    Rect ink;
    for (int i = 0; i < label->getStringLength(); ++i) {
        auto* glyph = label->getLetter(i);
        if (!glyph || glyph->getContentSize().equals(Size::ZERO)) continue;
        const auto bounds = glyph->getBoundingBox();
        if (ink.size.equals(Size::ZERO)) {
            ink = bounds;
        } else {
            ink.merge(bounds);
        }
    }
    label->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
    const Vec2 box_center(size.width / 2, size.height / 2);
    const auto scale = label->getScale();
    const Vec2 ink_center = ink.size.equals(Size::ZERO) ? box_center : Vec2(ink.getMidX(), ink.getMidY());
    const auto origin = center - ink_center * scale;
    label->setPosition(Vec2(std::round(origin.x), std::round(origin.y)) + box_center * scale);
}

bool IsSentenceEnd(char32_t ch) {
    static const std::u32string ends = U"。？！；!?;";
    return ends.find(ch) != std::u32string::npos;
}

bool CanWrapBetween(char32_t before, char32_t after) {
    static const std::u32string no_end = U"（【《「『([{";
    static const std::u32string no_start = U"，。！？；：、）】》」』,.!?;:)]}";
    if (no_end.find(before) != std::u32string::npos ||
        no_start.find(after) != std::u32string::npos) return false;
    return StringUtils::isCJKUnicode(before) || StringUtils::isCJKUnicode(after) ||
           StringUtils::isUnicodeSpace(before) || StringUtils::isUnicodeSpace(after) ||
           IsSentenceEnd(before);
}

std::string ConfirmUtf8(const std::u32string& text) {
    std::string encoded;
    StringUtils::UTF32ToUTF8(text, encoded);
    return encoded;
}

float MeasureConfirmText(Label& meter, const std::u32string& text) {
    meter.setString(ConfirmUtf8(text));
    return meter.getContentSize().width;
}

void TrimConfirmText(std::u32string& text) {
    const auto not_space = [](char32_t ch) { return !StringUtils::isUnicodeSpace(ch); };
    text.erase(std::find_if(text.rbegin(), text.rend(), not_space).base(), text.end());
    text.erase(text.begin(), std::find_if(text.begin(), text.end(), not_space));
}

size_t ConfirmLineEnd(Label& meter, const std::u32string& text, float full_width) {
    std::vector<float> widths{0};
    std::vector<size_t> candidates;
    for (size_t i = 1; i < text.size(); ++i) {
        const float width = MeasureConfirmText(meter, text.substr(0, i));
        if (width > kConfirmBodyWidth) break;
        widths.push_back(width);
        if (CanWrapBetween(text[i - 1], text[i])) candidates.push_back(i);
    }
    if (candidates.empty()) return std::max(size_t(1), widths.size() - 1);

    // Prefer a sentence break within two balanced lines. Otherwise pick the
    // most balanced permitted break, or a late sentence break in longer text.
    if (full_width <= 2 * kConfirmBodyWidth + 1) {
        float best_difference = kConfirmBodyWidth;
        float sentence_difference = kConfirmBodyWidth;
        size_t balanced = 0;
        size_t sentence = 0;
        for (const auto i : candidates) {
            const float tail = MeasureConfirmText(meter, text.substr(i));
            if (tail > kConfirmBodyWidth) continue;
            const float difference = std::abs(widths[i] - tail);
            if (difference < best_difference) {
                balanced = i;
                best_difference = difference;
            }
            if (IsSentenceEnd(text[i - 1]) && difference < sentence_difference &&
                std::min(widths[i], tail) >= 0.56f * std::max(widths[i], tail)) {
                sentence = i;
                sentence_difference = difference;
            }
        }
        if (sentence || balanced) return sentence ? sentence : balanced;
    }
    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
        if (widths[*it] >= kConfirmBodyWidth * 0.55f && IsSentenceEnd(text[*it - 1])) return *it;
    }
    return candidates.back();
}

std::vector<std::string> WrapConfirmBody(const std::string& body) {
    std::u32string text;
    if (!StringUtils::UTF8ToUTF32(body, text)) return {body};
    text.erase(std::remove(text.begin(), text.end(), U'\r'), text.end());
    auto* meter = CreateLabel("", 22, kConfirmBodyColor);
    std::vector<std::string> rows;
    for (size_t start = 0; start <= text.size();) {
        const auto newline = text.find(U'\n', start);
        auto paragraph = text.substr(start, newline == std::u32string::npos ? newline : newline - start);
        TrimConfirmText(paragraph);
        float width = MeasureConfirmText(*meter, paragraph);
        while (width > kConfirmBodyWidth && paragraph.size() > 1) {
            const auto end = ConfirmLineEnd(*meter, paragraph, width);
            auto row = paragraph.substr(0, end);
            TrimConfirmText(row);
            rows.push_back(ConfirmUtf8(row));
            paragraph.erase(0, end);
            TrimConfirmText(paragraph);
            width = MeasureConfirmText(*meter, paragraph);
        }
        rows.push_back(ConfirmUtf8(paragraph));
        if (newline == std::u32string::npos) break;
        start = newline + 1;
    }
    return rows;
}

class ConfirmButton final : public ui::Button {
public:
    CREATE_FUNC(ConfirmButton);

    void SetCaption(const char* caption) {
        setTitleText(caption);
        auto* title = getTitleRenderer();
        if (!title->setTTFConfig(TTFConfig(kConfirmButtonFont, 23))) ApplyDefaultFont(*title, 23);
        title->setAdditionalKerning(2);
        title->enableShadow(kConfirmTextShadow, Size(0, -1));
        SetFace(false);
    }

protected:
    bool init() override {
        if (!ui::Button::init()) return false;
        loadTextures("ui/confirm/button-normal.png", "ui/confirm/button-pressed.png");
        ignoreContentAdaptWithSize(false);
        setContentSize(kConfirmButtonSize);
        setPressedActionEnabled(false);
        setTouchEnabled(false);
        hover_ = Sprite::create("ui/confirm/button-hover.png");
        if (hover_) {
            hover_->setScale(CC_CONTENT_SCALE_FACTOR());
            hover_->setPosition(98, 24);
            hover_->setVisible(false);
            addProtectedChild(hover_, -2);
        }
        auto* mouse = EventListenerMouse::create();
        const auto hover = [this](EventMouse* event, bool moved) {
            const Vec2 point(event->getCursorX(), event->getCursorY());
            const bool inside = isTouchEnabled() && hitTest(point, Camera::getVisitingCamera(), nullptr);
            if (inside == hovered_) return;
            hovered_ = inside;
            if (!isHighlighted()) {
                SetFace(false);
                if (inside && moved) {
                    PlayHoverSfx(kConfirmHover);
                    WakeInscriptions();
                }
            }
        };
        mouse->onMouseMove = [hover](EventMouse* event) { hover(event, true); };
        mouse->onMouseUp = [hover](EventMouse* event) { hover(event, false); };
        getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
        return true;
    }

    void onPressStateChangedToNormal() override {
        ui::Button::onPressStateChangedToNormal();
        SetFace(false);
    }

    void onPressStateChangedToPressed() override {
        ui::Button::onPressStateChangedToPressed();
        SetFace(true);
    }

private:
    void WakeInscriptions() {
        if (getChildByName(kConfirmHoverMotes)) return;
        auto* group = Node::create();
        if (!group) return;
        const ConfirmMoteTextures art(false);
        constexpr float lifetime = 0.24f;
        for (const float side : {-1.0f, 1.0f}) {
            auto* mote = art.Make(ConfirmMoteShape::Dust, 0.82f, side > 0, 44);
            if (!mote) continue;
            mote->setPosition(98 + 70 * side, 26 + 4 * side);
            mote->setOpacity(0);
            group->addChild(mote);
            mote->runAction(Spawn::createWithTwoActions(
                EaseSineOut::create(MoveBy::create(lifetime, Vec2(2 * side, 5))),
                Sequence::createWithTwoActions(FadeTo::create(0.075f, 166), FadeOut::create(0.165f))));
        }
        AttachConfirmMotes(this, group, kConfirmHoverMotes, lifetime);
    }

    void SetFace(bool pressed) {
        const bool hover = !pressed && hovered_ && isTouchEnabled();
        if (hover_) {
            hover_->setVisible(hover);
            getRendererNormal()->setVisible(!pressed && !hover);
        }
        if (!_titleRenderer) return;
        setTitleColor(pressed ? Color3B(204, 210, 190) :
                      hover ? Color3B(236, 245, 218) : Color3B(226, 212, 183));
        CenterConfirmText(_titleRenderer, Vec2(98, pressed ? 23.0f : 24.0f));
    }

    Sprite* hover_ = nullptr;
    bool hovered_ = false;
};

Sprite* AddConfirmSprite(Node* parent, const char* path, const Vec2& position) {
    auto* sprite = Sprite::create(path);
    if (!sprite) return nullptr;
    sprite->setScale(CC_CONTENT_SCALE_FACTOR());
    sprite->setPosition(position);
    parent->addChild(sprite);
    return sprite;
}

bool AddConfirmFrame(Node* parent, const char* path, const Rect& center, const Size& size) {
    const auto factor = CC_CONTENT_SCALE_FACTOR();
    auto* frame = ui::Scale9Sprite::create(CC_RECT_PIXELS_TO_POINTS(center), path);
    if (!frame) return false;
    frame->setScale(factor);
    frame->setPreferredSize(size / factor);
    frame->setPosition(kConfirmWidth / 2, parent->getContentSize().height / 2);
    parent->addChild(frame);
    return true;
}

// A scene-owned dialog can outlive the child that requested it.
class ConfirmCallback final : public Node {
public:
    CREATE_FUNC(ConfirmCallback);
    std::function<void()> action;

    void onExit() override {
        action = {};
        Node::onExit();
    }

    void cleanup() override {
        action = {};
        Node::cleanup();
    }
};

class ConfirmDialog final : public LayerColor {
public:
    CREATE_FUNC(ConfirmDialog);

    bool init() override {
        return LayerColor::initWithColor(Color4B(7, 15, 26, 0), 0, 0);
    }

    void SetContents(const std::string& title, const std::string& body,
                     Node* caller, std::function<void()> on_confirm) {
        if (on_confirm) {
            confirmation_ = ConfirmCallback::create();
            if (confirmation_) {
                confirmation_->action = std::move(on_confirm);
                if (caller) caller->addChild(confirmation_.get());
            }
        }
        const auto rows = WrapConfirmBody(body);
        const float extra = (std::max(size_t(2), rows.size()) - 2) * kConfirmLineStep;
        const float height = kConfirmHeight + extra;
        const Vec2 center(kConfirmWidth / 2, height / 2);
        placement_ = Node::create();
        addChild(placement_, 0, "ui.confirm.position");
        panel_ = Node::create();
        panel_->setContentSize(Size(kConfirmWidth, height));
        panel_->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
        panel_->setCascadeOpacityEnabled(true);
        placement_->addChild(panel_, 0, "ui.confirm.panel");

        AddConfirmFrame(panel_, "ui/confirm/shadow.png", Rect(88, 148, 432, 32),
                        Size(kConfirmWidth + 48, height + 48));
        if (!AddConfirmFrame(panel_, "ui/confirm/panel.png", Rect(64, 124, 432, 32),
                             panel_->getContentSize())) {
            panel_->addChild(LayerColor::create(Color4B(30, 49, 52, 255), kConfirmWidth, height));
        }
        crest_center_.set(center.x, height - 5);
        crest_light_ = AddConfirmSprite(panel_, kClickGlow, crest_center_ + Vec2(0, 3));
        if (crest_light_) {
            crest_light_->getTexture()->setAntiAliasTexParameters();
            crest_light_->setScale(2.15f * CC_CONTENT_SCALE_FACTOR());
            crest_light_->setOpacity(0);
            crest_light_->setColor(kConfirmJade);
            crest_light_->setName("ui.confirm.crest-light");
        }
        crest_ = AddConfirmSprite(panel_, "ui/confirm/crest.png", crest_center_);
        if (crest_) {
            crest_->setLocalZOrder(2);
            crest_->setName("ui.confirm.crest");
        }
        AddConfirmSprite(panel_, "ui/confirm/divider.png", Vec2(center.x, height - 96));

        auto* heading = CreateLabel("", 36, kConfirmTitleColor);
        if (!heading->setTTFConfig(TTFConfig(kConfirmTitleFont, 36))) ApplyDefaultFont(*heading, 36);
        heading->setString(title);
        heading->enableShadow(kConfirmTextShadow, Size(0, -1));
        const float title_width = heading->getContentSize().width;
        if (title_width > 496) heading->setScale(496 / title_width);
        CenterConfirmText(heading, Vec2(center.x, height - 55));
        panel_->addChild(heading, 1, "ui.confirm.title");

        const float first_y = height - 142 - (extra - (rows.size() - 1) * kConfirmLineStep) / 2;
        auto* copy = Node::create();
        copy->setCascadeOpacityEnabled(true);
        panel_->addChild(copy, 1, "ui.confirm.body");
        for (size_t i = 0; i < rows.size(); ++i) {
            if (rows[i].empty()) continue;
            auto* label = CreateLabel(rows[i], 22, kConfirmBodyColor);
            label->enableShadow(kConfirmTextShadow, Size(0, -1));
            CenterConfirmText(label, Vec2(center.x, first_y - i * kConfirmLineStep));
            copy->addChild(label);
        }
        cancel_ = AddButton("取消", "ui.confirm.cancel", center.x - 110, false);
        confirm_ = AddButton("确认", "ui.confirm.accept", center.x + 110, true);
    }

    void Present() {
        RefreshViewport();
        scheduleUpdate();
        panel_->setOpacity(0);
        panel_->setScale(0.94f);
        panel_->setPosition(0, -8);
        WakeCrest();
        runAction(FadeTo::create(kConfirmAppear, kConfirmShade));
        auto* arrive = Spawn::create(FadeIn::create(kConfirmAppear), ScaleTo::create(kConfirmAppear, 1),
                                    MoveTo::create(kConfirmAppear, Vec2::ZERO), nullptr);
        panel_->runAction(Sequence::create(EaseSineOut::create(arrive), CallFunc::create([this] {
            SetButtonsInteractive(true);
            RestCrest();
        }), nullptr));
        BindInput();
    }

protected:
    void update(float) override { RefreshViewport(); }

    void onExit() override {
        ClearConfirmation();
        LayerColor::onExit();
    }

    void cleanup() override {
        ClearConfirmation();
        LayerColor::cleanup();
    }

private:
    void ClearConfirmation() {
        if (!confirmation_) return;
        confirmation_->action = {};
        confirmation_->removeFromParent();
        confirmation_ = nullptr;
    }

    float CrestHeightScale() const {
        // Fit the arcs above the crest even when the existing panel only has a narrow top margin.
        const float headroom = 0.5f * (getContentSize().height / placement_->getScale() -
                                       panel_->getContentSize().height);
        return std::min(1.0f, (headroom - 4) / 64);
    }

    void WakeCrest() {
        if (crest_) {
            crest_->setOpacity(150);
            crest_->runAction(EaseSineInOut::create(FadeTo::create(kConfirmAppear, 255)));
        }
        if (crest_light_) crest_light_->runAction(EaseSineIn::create(FadeTo::create(kConfirmAppear, 126)));
        auto* group = Node::create();
        if (!group) return;
        group->setPosition(crest_center_);
        const ConfirmMoteTextures art(true);
        const Vec2 starts[] = {{-114, 13}, {-95, 36}, {-78, -3}, {-72, 50}, {-56, 22}, {-44, 42}, {-26, 58},
                               {-18, 19}, {5, 61}, {21, 43}, {35, 24}, {52, 53}, {67, 37}, {80, 3},
                               {96, 21}, {115, 34}};
        const float height_scale = CrestHeightScale();
        for (size_t i = 0; i < std::size(starts); ++i) {
            const Vec2 start(starts[i].x, starts[i].y * height_scale);
            const auto shape = i % 4 == 0 ? ConfirmMoteShape::Crystal :
                               i % 4 == 1 ? ConfirmMoteShape::Rune : ConfirmMoteShape::Dust;
            auto* mote = art.Make(shape, 0.75f + 0.11f * (i % 3), i % 3 == 0, 82);
            if (!mote) continue;
            mote->setPosition(start);
            mote->setOpacity(0);
            group->addChild(mote);
            const float time = 0.19f + 0.021f * (i % 5);
            ccBezierConfig arc;
            arc.endPosition = start * 0.07f;
            arc.controlPoint_1 = start * 0.68f + Vec2(0, 10 * height_scale);
            arc.controlPoint_2 = start * 0.25f + Vec2(0, 5 * height_scale);
            mote->runAction(Spawn::createWithTwoActions(EaseSineInOut::create(BezierTo::create(time, arc)),
                Sequence::create(FadeTo::create(0.045f, 222), DelayTime::create(0.07f),
                                 FadeOut::create(time - 0.115f), nullptr)));
        }
        AttachConfirmMotes(panel_, group, kConfirmGatherMotes, kConfirmGatherTime);
    }

    void RestCrest() {
        if (crest_light_) {
            crest_light_->stopAllActions();
            crest_light_->runAction(RepeatForever::create(Sequence::createWithTwoActions(
                EaseSineInOut::create(FadeTo::create(1.18f, 77)), EaseSineInOut::create(FadeTo::create(1.32f, 105)))));
        }
        auto* group = Node::create();
        if (!group) return;
        group->setPosition(crest_center_);
        const ConfirmMoteTextures art(false);
        const Vec2 positions[] = {{-40, 12}, {-18, 37}, {15, 27}, {46, 10}};
        const float height_scale = CrestHeightScale();
        for (size_t i = 0; i < std::size(positions); ++i) {
            auto* mote = art.Make(ConfirmMoteShape::Dust, 0.69f + 0.08f * (i % 2), i % 2 != 0, 53);
            if (!mote) continue;
            mote->setPosition(positions[i].x, positions[i].y * height_scale);
            mote->setOpacity(0);
            group->addChild(mote);
            const Vec2 travel(RandomHelper::random_real(-3.0f, 3.0f),
                              height_scale * RandomHelper::random_real(4.0f, 8.0f));
            const float time = 0.86f + 0.18f * i + RandomHelper::random_real(0.0f, 0.18f);
            auto* up = Spawn::createWithTwoActions(EaseSineInOut::create(MoveBy::create(time, travel)),
                EaseSineInOut::create(FadeTo::create(time, 140 - 5 * i)));
            auto* down = Spawn::createWithTwoActions(EaseSineInOut::create(MoveBy::create(time, -travel)),
                EaseSineInOut::create(FadeTo::create(time, 66 + 4 * i)));
            mote->runAction(RepeatForever::create(Sequence::createWithTwoActions(up, down)));
        }
        AttachConfirmMotes(panel_, group, kConfirmRestMotes, 0);
    }

    void ReleaseCrest(bool confirmed) {
        for (const auto* name : {kConfirmGatherMotes, kConfirmRestMotes}) {
            if (auto* group = panel_->getChildByName(name)) panel_->removeChild(group);
        }
        for (auto* button : {confirm_, cancel_}) {
            if (button) {
                if (auto* group = button->getChildByName(kConfirmHoverMotes)) button->removeChild(group);
            }
        }
        if (crest_) {
            crest_->stopAllActions();
            crest_->runAction(FadeTo::create(kConfirmDisappear, 150));
        }
        if (crest_light_) {
            crest_light_->stopAllActions();
            crest_light_->runAction(FadeOut::create(kConfirmDisappear));
        }
        if (confirmed && !confirm_) return;
        auto* group = Node::create();
        if (!group) return;
        const ConfirmMoteTextures art(confirmed);
        const float height_scale = CrestHeightScale();
        for (const float side : {-1.0f, 1.0f}) {
            for (int i = 0; i < 3; ++i) {
                const auto shape = i != 1 ? ConfirmMoteShape::Dust :
                                   confirmed ? ConfirmMoteShape::Crystal : ConfirmMoteShape::Diamond;
                auto* mote = art.Make(shape, 0.88f + 0.07f * i, i == 1, 76);
                if (!mote) continue;
                const Vec2 start = confirmed ? Vec2(98 + side * (74 + 12 * i), 24 + (i - 1) * 9)
                                             : crest_center_ + Vec2(side * (12 + 9 * i), (2 + 7 * i) * height_scale);
                const Vec2 travel = confirmed ? Vec2(-side * (10 + 12 * i), (1 - i) * 7)
                                              : Vec2(side * (22 - 3 * i), (6 + 6 * i) * height_scale);
                mote->setPosition(start);
                mote->setOpacity(209 - 14 * i);
                group->addChild(mote);
                mote->runAction(Spawn::create(EaseSineOut::create(MoveBy::create(kConfirmDisappear, travel)),
                    EaseSineIn::create(FadeOut::create(kConfirmDisappear)),
                    ScaleTo::create(kConfirmDisappear, mote->getScale() * 0.54f), nullptr));
            }
        }
        AttachConfirmMotes(confirmed ? static_cast<Node*>(confirm_) : panel_, group, kConfirmCloseMotes,
                           kConfirmDisappear);
    }

    ConfirmButton* AddButton(const char* caption, const char* name, float x, bool confirm) {
        auto* button = ConfirmButton::create();
        if (!button) return nullptr;
        button->SetCaption(caption);
        button->setCascadeOpacityEnabled(true);
        button->setPosition(Vec2(x, 56));
        button->addClickEventListener([this, confirm](Ref*) {
            Close(confirm);
        });
        panel_->addChild(button, 1, name);
        return button;
    }

    void RefreshViewport() {
        auto* director = Director::getInstance();
        const auto size = director->getVisibleSize();
        const auto origin = director->getVisibleOrigin();
        if (size.equals(getContentSize()) && origin.equals(origin_)) return;
        if (size.width <= 0 || size.height <= 0) return;
        origin_ = origin;
        setPosition(getParent()->convertToNodeSpace(origin));
        setContentSize(size);
        placement_->setPosition(size.width / 2, size.height / 2);
        placement_->setScale(std::min(1.0f, std::min(size.width / (kConfirmWidth + 48),
            size.height / (panel_->getContentSize().height + 48))));
    }

    void BindInput() {
        auto* dispatcher = getEventDispatcher();
        auto* touch = EventListenerTouchOneByOne::create();
        touch->setSwallowTouches(true);
        touch->onTouchBegan = [](Touch*, Event*) { return true; };
        dispatcher->addEventListenerWithSceneGraphPriority(touch, this);

        auto* mouse = EventListenerMouse::create();
        const auto swallow = [](EventMouse* event) { event->stopPropagation(); };
        mouse->onMouseMove = swallow;
        mouse->onMouseDown = swallow;
        mouse->onMouseUp = swallow;
        mouse->onMouseScroll = swallow;
        dispatcher->addEventListenerWithSceneGraphPriority(mouse, this);

        auto* keyboard = EventListenerKeyboard::create();
        keyboard->onKeyPressed = [](EventKeyboard::KeyCode, Event* event) { event->stopPropagation(); };
        keyboard->onKeyReleased = [this](EventKeyboard::KeyCode key, Event* event) {
            event->stopPropagation();
            if (key == EventKeyboard::KeyCode::KEY_ESCAPE) Close(false);
        };
        dispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);

        // Release touches that were already claimed by the covered controls.
        auto* view = Director::getInstance()->getOpenGLView();
        if (!view) return;
        const auto held = view->getAllTouches();
        if (held.empty()) return;
        EventTouch cancel;
        cancel.setEventCode(EventTouch::EventCode::CANCELLED);
        cancel.setTouches(held);
        dispatcher->dispatchEvent(&cancel);
    }

    void SetButtonsInteractive(bool enabled) {
        if (cancel_) cancel_->setTouchEnabled(enabled);
        if (confirm_) confirm_->setTouchEnabled(enabled);
    }

    void Close(bool confirmed) {
        if (closing_) return;
        closing_ = true;
        if (!confirmed) ClearConfirmation();
        SetButtonsInteractive(false);
        PlaySfx(confirmed ? kConfirmAccept : kConfirmCancel);
        ReleaseCrest(confirmed);
        stopAllActions();
        panel_->stopAllActions();
        runAction(FadeOut::create(kConfirmDisappear));
        auto* leave = Spawn::create(FadeOut::create(kConfirmDisappear),
                                    ScaleTo::create(kConfirmDisappear, 0.96f),
                                    MoveTo::create(kConfirmDisappear, Vec2(0, -4)), nullptr);
        panel_->runAction(Sequence::create(leave, CallFunc::create([this] {
            auto action = confirmation_ ? std::move(confirmation_->action) : std::function<void()>{};
            removeFromParent();
            if (action) action();
        }), nullptr));
    }

    Node* placement_ = nullptr;
    Node* panel_ = nullptr;
    Sprite* crest_ = nullptr;
    Sprite* crest_light_ = nullptr;
    Vec2 crest_center_;
    ConfirmButton* cancel_ = nullptr;
    ConfirmButton* confirm_ = nullptr;
    Vec2 origin_;
    bool closing_ = false;
    RefPtr<ConfirmCallback> confirmation_;
};

constexpr auto kVictoryName = "ui.victory";
constexpr auto kVictoryGather = "ui.victory.gather";
constexpr auto kVictoryBurst = "ui.victory.burst";
constexpr auto kVictoryAfterglow = "ui.victory.afterglow";
constexpr float kVictoryGatherTime = 0.25f;
constexpr float kVictoryBurstTime = 0.45f;
constexpr float kVictoryAfterglowTime = 1.30f;
constexpr float kTau = 6.2831853f;

struct VictoryStyle {
    int gathering;
    int crystals;
    int sparks;
    int rays;
    int rising;
    float radius;
    uint8_t glow;
};

constexpr VictoryStyle kVictoryRestrained{14, 16, 24, 3, 12, 160, 51};
#ifdef CARDGAME_UI_TEST
constexpr VictoryStyle kVictoryBalanced{20, 20, 32, 5, 17, 190, 73};
constexpr VictoryStyle kVictoryOrnate{25, 24, 43, 7, 24, 220, 94};
#endif
const Color3B kVictoryDeepJade(56, 159, 151);
const Color3B kVictoryJade(120, 220, 193);
const Color3B kVictoryFrost(217, 245, 231);
const Color3B kVictoryOldGold(198, 164, 103);
const Color3B kVictoryGold(237, 209, 139);
const Color3B kVictoryWarmLight(255, 240, 197);

struct VictoryTextures {
    Texture2D* shards = nullptr;
    Texture2D* dust = nullptr;
    Texture2D* light = nullptr;

    VictoryTextures() {
        auto* cache = Director::getInstance()->getTextureCache();
        shards = cache->addImage(kClickShards);
        dust = cache->addImage(kToastMoteAtlas);
        light = cache->addImage(kClickGlow);
        if (shards) shards->setAliasTexParameters();
        if (dust) dust->setAliasTexParameters();
        if (light) light->setAntiAliasTexParameters();
    }
};

class VictoryEffect final : public Node {
public:
    CREATE_FUNC(VictoryEffect);

    void Play(const VictoryStyle& style, uint32_t seed) {
        style_ = style;
        random_.seed(seed);
        Gather();
        runAction(Sequence::create(
            DelayTime::create(kVictoryGatherTime), CallFunc::create([this] {
                if (auto* gather = getChildByName(kVictoryGather)) removeChild(gather);
                Bloom();
            }),
            DelayTime::create(kVictoryBurstTime), CallFunc::create([this] {
                if (auto* burst = getChildByName(kVictoryBurst)) removeChild(burst);
            }),
            DelayTime::create(kVictoryAfterglowTime), RemoveSelf::create(), nullptr));
    }

    void cleanup() override {
        Node::cleanup();
        removeAllChildren();
    }

private:
    float Range(float low, float high) { return std::uniform_real_distribution<float>(low, high)(random_); }

    Vec2 Direction(int index, int count, float offset) {
        const float angle = offset + kTau * (index + Range(0.10f, 0.90f)) / count;
        return Vec2(std::cos(angle), std::sin(angle));
    }

    Node* Layer(const char* name, int z) {
        auto* layer = Node::create();
        if (layer) addChild(layer, z, name);
        return layer;
    }

    Sprite* Particle(Node* layer, Texture2D* texture, int tile, int cell, const Vec2& pos,
                     float scale, const Color3B& tint, uint8_t alpha, int z = 0) {
        if (!texture) return nullptr;
        auto* sprite = cell > 0
            ? Sprite::createWithTexture(texture, CC_RECT_PIXELS_TO_POINTS(Rect(tile * cell, 0, cell, cell)))
            : Sprite::createWithTexture(texture);
        if (!sprite) return nullptr;
        sprite->setCameraMask(getCameraMask());
        sprite->setPosition(pos);
        sprite->setScale(scale * CC_CONTENT_SCALE_FACTOR());
        sprite->setColor(tint);
        sprite->setOpacity(alpha);
        layer->addChild(sprite, z);
        return sprite;
    }

    void Gather() {
        const VictoryTextures art;
        auto* layer = Layer(kVictoryGather, 0);
        if (!layer) return;
        if (auto* light = Particle(layer, art.light, 0, 0, Vec2::ZERO, 4.7f, kVictoryDeepJade, 0, -1)) {
            light->runAction(Spawn::createWithTwoActions(
                EaseSineIn::create(FadeTo::create(kVictoryGatherTime, style_.glow)),
                EaseSineInOut::create(ScaleTo::create(kVictoryGatherTime, 2.35f * CC_CONTENT_SCALE_FACTOR()))));
        }
        const float offset = Range(0, kTau);
        for (int i = 0; i < style_.gathering; ++i) {
            const Vec2 dir = Direction(i, style_.gathering, offset);
            const Vec2 from = Vec2(dir.x, dir.y * 0.80f) * (style_.radius * Range(0.42f, 0.81f));
            const bool rune = i % 6 == 0;
            auto* sprite = Particle(layer, art.dust, rune ? 2 : i % 2, 8, from, Range(0.85f, 1.42f),
                                    rune ? kVictoryFrost : kVictoryJade, 0);
            if (!sprite) continue;
            const float time = Range(0.18f, kVictoryGatherTime);
            const Vec2 bend(-dir.y * 17, dir.x * 17);
            ccBezierConfig curve;
            curve.endPosition = from * 0.045f;
            curve.controlPoint_1 = from * 0.80f + bend;
            curve.controlPoint_2 = from * 0.32f + bend * 0.53f;
            sprite->runAction(Spawn::createWithTwoActions(EaseSineIn::create(BezierTo::create(time, curve)),
                Sequence::create(FadeTo::create(0.044f, rune ? 239 : 215), DelayTime::create(time - 0.11f),
                                 FadeOut::create(0.066f), nullptr)));
        }
    }

    void Bloom() {
        const VictoryTextures art;
        if (auto* layer = Layer(kVictoryBurst, 1)) {
            BurstLight(layer, art);
            const float offset = Range(0, kTau);
            for (int i = 0; i < style_.crystals; ++i) {
                const Vec2 dir = Direction(i, style_.crystals, offset);
                const bool gold = i % 3 != 1;
                const Color3B& tint = gold ? (i % 5 == 0 ? kVictoryWarmLight : kVictoryGold) : kVictoryJade;
                auto* crystal = Particle(layer, art.shards, i % 3, 10, dir * Range(2, 10),
                                         Range(1.05f, 2.15f), tint, 245, 1);
                if (!crystal) continue;
                crystal->setRotation(Range(-40, 40));
                const Vec2 travel = Vec2(dir.x, dir.y * 0.84f) * (style_.radius * Range(0.60f, 0.92f));
                const float time = Range(0.30f, kVictoryBurstTime);
                crystal->runAction(Spawn::create(EaseSineOut::create(MoveBy::create(time, travel)),
                    RotateBy::create(time, Range(-98, 98)), ScaleTo::create(time, crystal->getScale() * 0.57f),
                    EaseSineIn::create(FadeOut::create(time)), nullptr));
            }
            SparkField(layer, art, style_.sparks - style_.rising, false);
        }
        if (auto* layer = Layer(kVictoryAfterglow, 0)) SparkField(layer, art, style_.rising, true);
    }

    void BurstLight(Node* layer, const VictoryTextures& art) {
        const auto unit = CC_CONTENT_SCALE_FACTOR();
        if (auto* light = Particle(layer, art.light, 0, 0, Vec2::ZERO, 3.5f, kVictoryGold, style_.glow, -2)) {
            const float size = style_.radius / 27.0f * unit;
            light->runAction(Spawn::createWithTwoActions(EaseSineOut::create(ScaleTo::create(0.26f, size, size * 0.72f)),
                FadeOut::create(0.26f)));
        }
        if (auto* core = Particle(layer, art.shards, 1, 10, Vec2::ZERO, 2.6f, kVictoryWarmLight, 236)) {
            core->runAction(Spawn::createWithTwoActions(ScaleTo::create(0.17f, 1.0f * unit), FadeOut::create(0.17f)));
        }
        const float offset = Range(0, kTau);
        for (int i = 0; i < style_.rays; ++i) {
            const Vec2 dir = Direction(i, style_.rays, offset);
            auto* ray = Particle(layer, art.shards, 1, 10, dir * 13, 1,
                                 i % 3 == 0 ? kVictoryJade : kVictoryGold, style_.glow + 36, -1);
            if (!ray) continue;
            ray->setScale(Range(3.8f, 6.2f) * unit, Range(0.45f, 0.68f) * unit);
            ray->setRotation(-std::atan2(dir.y, dir.x) * 360.0f / kTau);
            const float time = Range(0.17f, 0.27f);
            ray->runAction(Spawn::createWithTwoActions(EaseSineOut::create(MoveBy::create(time, dir * style_.radius * 0.4f)),
                FadeOut::create(time)));
        }
    }

    void SparkField(Node* layer, const VictoryTextures& art, int count, bool rises) {
        const float offset = Range(0, kTau);
        for (int i = 0; i < count; ++i) {
            const Vec2 dir = Direction(i, count, offset);
            const bool rune = !rises && i % 4 == 0;
            const auto& tint = rune ? kVictoryWarmLight : (i % 2 == 0 ? kVictoryJade : kVictoryOldGold);
            auto* spark = Particle(layer, art.dust, rune ? 2 : i % 2, 8, dir * Range(0, 12),
                                   rises ? Range(0.85f, 1.28f) : Range(0.90f, 1.56f), tint, rune ? 226 : 199);
            if (!spark) continue;
            const float reach = style_.radius * (rises ? Range(0.30f, 0.63f) : Range(0.38f, 0.80f));
            const Vec2 scatter = Vec2(dir.x, dir.y * 0.79f) * reach;
            if (!rises) {
                const float time = Range(0.26f, kVictoryBurstTime);
                spark->runAction(Spawn::createWithTwoActions(EaseSineOut::create(MoveBy::create(time, scatter)),
                    EaseSineIn::create(FadeOut::create(time))));
                continue;
            }
            const float drift_time = Range(0.76f, kVictoryAfterglowTime);
            if (i % 5 == 0) {
                spark->setCascadeOpacityEnabled(true);
                Particle(spark, art.light, 0, 0, spark->getContentSize() * 0.5f, 0.82f, tint, 48, -1);
            }
            auto* release = Spawn::createWithTwoActions(EaseSineOut::create(MoveBy::create(kVictoryBurstTime, scatter)),
                                                       FadeTo::create(kVictoryBurstTime, 145));
            auto* drift = Spawn::create(EaseSineOut::create(MoveBy::create(drift_time, Vec2(Range(-14, 14), Range(31, 67)))),
                ScaleTo::create(drift_time, spark->getScale() * 0.58f), EaseSineIn::create(FadeOut::create(drift_time)), nullptr);
            spark->runAction(Sequence::create(release, drift, RemoveSelf::create(), nullptr));
        }
    }

    VictoryStyle style_ = kVictoryRestrained;
    std::minstd_rand random_;
};

void PlayVictory(Node* parent, const Vec2& pos, const VictoryStyle& style, uint32_t seed) {
    if (!parent) return;
    auto* effect = VictoryEffect::create();
    if (!effect) return;
    effect->setPosition(pos);
    effect->setCameraMask(parent->getCameraMask());
    parent->addChild(effect, kOverlay, kVictoryName);
    effect->Play(style, seed);
}
}  // namespace

Label* CreateLabel(const std::string& text, float font_size, const Color4B& color) {
    auto* label = Label::create();
    ApplyDefaultFont(*label, font_size);
    label->setString(text);
    label->setTextColor(color);
    label->setAlignment(TextHAlignment::CENTER, TextVAlignment::CENTER);
    return label;
}

ui::Button* CreateButton(const std::string& title, const Size& size,
                         std::function<void()> on_click) {
    return RelicButton::Create(title, size, std::move(on_click));
}

void ShowToast(Node* parent, const std::string& message, bool is_error) {
    if (!parent || message.empty()) return;
    auto* host = ToastHost(parent);
    if (HasVisibleDialog(host)) return;

    auto* director = Director::getInstance();
    const Size size = director->getVisibleSize();
    if (size.width <= 0 || size.height <= 0) return;
    const float scale = std::min(size.height / 720, size.width / 320);
    const float max_width = std::min(kToastMaxWidth, size.width / scale - 32);
    const auto origin = director->getVisibleOrigin();
    const auto center = host->convertToNodeSpace(origin + Vec2(size.width * 0.5f, size.height * 0.81f));

    auto* previous = host->getChildByName(kToastName);
    auto* toast = dynamic_cast<Toast*>(previous);
    const bool new_message = !toast || !toast->Matches(message, is_error);
    if (new_message) {
        toast = Toast::create();
        if (!toast) return;
        toast->SetMessage(message, is_error);
        if (previous) previous->removeFromParent();
        host->addChild(toast, kOverlay - 1, kToastName);
    }
    toast->Present(center, scale, max_width, new_message);
    if (new_message) PlaySfx(is_error ? kToastErrorSfx : kToastNormalSfx);
}

void ShowConfirmDialog(Node* parent, const std::string& title,
                       const std::string& body, std::function<void()> on_confirm) {
    if (!parent) return;
    auto* host = ToastHost(parent);
    if (host->getChildByName(kConfirmName)) return;
    const auto size = Director::getInstance()->getVisibleSize();
    if (size.width <= 0 || size.height <= 0) return;
    auto* dialog = ConfirmDialog::create();
    if (!dialog) return;
    dialog->SetContents(title, body, parent == host ? nullptr : parent, std::move(on_confirm));
    if (auto* toast = host->getChildByName(kToastName)) toast->removeFromParent();
    host->addChild(dialog, kOverlay + 1, kConfirmName);
    dialog->Present();
    PlaySfx(kConfirmOpen);
}

void PlaySfx(const std::string& path) {
    if (!path.empty() && FileUtils::getInstance()->isFileExist(path)) {
        AudioEngine::play2d(path, false, kSfxVolume);
    }
}

void SpawnVictoryParticles(Node* parent, const Vec2& pos) {
    if (!parent) return;
    PlayVictory(parent, pos, kVictoryRestrained, RandomHelper::random_int(1, 2147483646));
}

#ifdef CARDGAME_UI_TEST
void SpawnVictoryPreview(Node* parent, const Vec2& pos, size_t preset) {
    constexpr VictoryStyle presets[] = {kVictoryRestrained, kVictoryBalanced, kVictoryOrnate};
    if (preset < std::size(presets)) PlayVictory(parent, pos, presets[preset], 15691);
}
#endif

}  // namespace ui_helper
