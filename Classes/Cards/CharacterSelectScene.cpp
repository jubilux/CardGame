#include "Cards/CharacterSelectScene.h"

#include "Cards/CardView.h"
#include "Cards/Character.h"
#include "GameSession.h"
#include "UI/UIHelper.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace cocos2d;

const Color3B ivory(237,225,199), gold(237,197,138);
const Color3B accents[] = {{158,207,242}, {194,217,105}};
const char* pictures[] = {"ui/character-select/bastion.png", "ui/character-select/alchemist.png"};
const Vec2 origins[] = {{891,188}, {751,512}};
constexpr float cardScale = .326f;

Label* Text(Node* parent, const std::string& value, Vec2 pos, float size,
            Color3B color = ivory, bool left = false, bool bold = false) {
    const char* font = bold ? "fonts/SourceHanSerifSC-SemiBold.otf"
                     : size <= 20 ? "fonts/SourceHanSerifSC-Medium.otf"
                                  : "fonts/SourceHanSerifSC-Regular.otf";
    auto* label = Label::createWithTTF(value,font,size);
    if (!label) label = ui_helper::CreateLabel(value, size, Color4B::WHITE);
    label->setColor(color);
    label->setAnchorPoint({left ? 0.f : .5f,.5f});
    // Align the glyph atlas to whole design pixels, even for odd line heights.
    pos.y += std::fmod(label->getContentSize().height,2.f)*.5f;
    label->setPosition(pos);
    label->enableShadow({0,0,0,175},{0,-2});
    parent->addChild(label);
    return label;
}

DrawNode* Ink(Node* parent) {
    auto* node = DrawNode::create();
    parent->addChild(node);
    return node;
}

// Local coordinates are centered on the control.
void Plate(DrawNode* ink, float x, float y, float cut, Color3B fill) {
    Vec2 corners[] = {{-x+cut,-y},{x-cut,-y},{x,-y+cut},{x,y-cut},
                      {x-cut,y},{-x+cut,y},{-x,y-cut},{-x,-y+cut}};
    ink->drawSolidPoly(corners,8,Color4F(fill));
}

void Chevron(Node* parent, float x, float direction, Color3B color = ivory) {
    auto* ink = Ink(parent);
    for (float y : {-6.f,6.f})
        ink->drawSegment({x-3*direction,y},{x+3*direction,0},1,Color4F(color));
}

Node* Group(Node* parent, Vec2 pos = Vec2::ZERO) {
    auto* node = Node::create();
    node->setPosition(pos);
    node->setCascadeOpacityEnabled(true);
    parent->addChild(node);
    return node;
}

Sprite* Glow(Node* parent, const Color3B& color, float w, float h) {
    auto* s = Sprite::create("ui/button/click-effect/glow.png");
    s->setBlendFunc(BlendFunc::ADDITIVE);
    s->setColor(color);
    s->setScale(w/s->getContentSize().width,h/s->getContentSize().height);
    parent->addChild(s);
    return s;
}

void Light(Sprite* sprite, Vec2 pos, float alpha) {
    sprite->setPosition(pos);
    sprite->setOpacity(static_cast<GLubyte>(255*std::clamp(alpha,0.f,1.f)));
}

// All sprites are allocated once. Both paintings share the harbor lights.
struct Harbor {
    Sprite *lamp, *potion, *veil, *flare, *ray, *cross, *core;
    std::array<Sprite*,7> mist;
    std::array<Sprite*,23> motes;
    std::array<Sprite*,35> sparks;
    float time = 0;
    float phase = 1;

    void Build(Node* root) {
        lamp = Glow(root,{255,144,43},102,116);
        potion = Glow(root,{198,255,69},120,108);
        for (auto& s : mist) {
            s = Glow(root,{153,189,196},413,68);
            s->setRotation(-7);
        }
        for (auto& s : motes) s = Glow(root,ivory,10,12);
        veil = Glow(root,{6,16,24},1580,1380);
        veil->setBlendFunc(BlendFunc::ALPHA_PREMULTIPLIED);
        flare = Glow(root,ivory,380,295);
        ray = Glow(root,Color3B::WHITE,316,7);
        cross = Glow(root,Color3B::WHITE,76,5);
        cross->setRotation(68);
        core = Glow(root,Color3B::WHITE,21,21);
        for (auto& s : sparks) s = Glow(root,ivory,6,8);
    }

    void Tick(float dt, int role) {
        time += dt;
        const bool wasIdle = phase>=1.f && dt>0;
        phase = std::min(1.f,phase+dt);
        const auto& color = accents[role];
        Light(lamp,{1188,555},.12f+.04f*sinf(time*5)+.03f*sinf(time*11));
        Light(potion,{765,495},role ? .18f+.1f*sinf(time*2) : 0);
        for (int i=0; i<static_cast<int>(mist.size()); ++i)
            Light(mist[i],{240.f+i*68+90*sinf(time*.18f+i),257-32*sinf(i*4+time*.29f)},.09f);
        for (int i=0; i<static_cast<int>(motes.size()); ++i) {
            float f = fmodf(time*.14f+i*.617f,1.f);
            auto point = role ? Vec2(741+sinf(i*21+f*8)*26-f*27,528+f*172)
                              : Vec2(490+(i*149)%670-f*125,70+f*345);
            motes[i]->setColor(role ? color : Color3B(255,166,86));
            Light(motes[i],point,.78f*sinf(f*3.14159f)*std::min(1.f,phase*3));
        }

        if (wasIdle) return;
        // A sharp highlight precedes the portrait, then dissolves into drifting sparks.
        const Vec2 p = origins[role];
        const float pulse = (phase-.145f)/.072f;
        const float flash = expf(-pulse*pulse);
        const float dim = (phase-.16f)/.118f;
        Light(veil,{885,384},.78f*expf(-dim*dim));
        flare->setColor(color);
        Light(flare,p,.38f*(1-std::abs(phase-.26f)/.48f));
        ray->setRotation(role ? 13.f : -20.f);
        ray->setScaleX((role ? 156.f : 316.f)/ray->getContentSize().width);
        Light(ray,p,flash);
        Light(cross,p,flash);
        Light(core,p,flash);
        float f = std::clamp((phase-.125f)/.655f,0.f,1.f);
        for (int i=0; i<static_cast<int>(sparks.size()); ++i) {
            float distance = sqrtf(f)*(38+i*5);
            sparks[i]->setColor(color);
            Light(sparks[i],p+Vec2(distance*sinf(i*8.f),f*80-distance*sinf(i*17.f)),
                  .8f*sinf(3.141593f*sqrtf(f)));
        }
    }
};

class Selection final : public CharacterSelectScene {
public:
    bool Build(GameSession* session);
    void update(float dt) override { harbor.Tick(dt,selected); }

private:
    enum Action { None, Back, Deck, Warrior, Alchemist, Start, Close };
    struct Control { Node* node; Rect bounds; };
    GameSession* session_ = nullptr; // The session owns navigation and outlives this scene.
    std::array<Control,Start+1> controls{};
    std::array<std::unique_ptr<Character>,2> heroes;
    Node* profiles[2]{};
    Sprite* art[2]{};
    Sprite* faces[2]{};
    Node* highlights[2]{};
    Harbor harbor;
    Node* modal = nullptr;
    int selected = 0;
    Action hover = None, press = None;
    bool leaving = false;

    Node* Button(Action action, Vec2 pos, Size size, Node* parent);
    void Profile(int index);
    void Portrait(int index);
    void Select(int index);
    void ShowDeck();
    void Activate(Action action);
    Action Hit(Vec2 p) const;
    void Feedback();
    void Bind();
};

Node* Selection::Button(Action action, Vec2 pos, Size size, Node* parent) {
    auto* node = Group(parent,pos);
    controls[action] = {node,Rect(pos.x-size.width/2,pos.y-size.height/2,size.width,size.height)};
    return node;
}

void Selection::Profile(int index) {
    auto* page = profiles[index] = Group(this);
    const auto& hero = heroes[index];
    auto* name = Text(page,hero->Name(),{90,553},56,ivory,true,true);
    name->setAdditionalKerning(3);
    const auto hp = std::to_string(hero->MaxHp());
    Text(page,hp+" / "+hp,{132,479},31,ivory,true);
    auto* heart = Ink(page);
    const Color4F red(.69f,.4f,.35f,1);
    heart->drawSolidCircle({97,485},7,0,24,red);
    heart->drawSolidCircle({111,485},7,0,24,red);
    Vec2 tip[] = {{90,484},{118,484},{104,468}};
    heart->drawSolidPoly(tip,3,red);
    for (float y : {430.f,279.f}) {
        auto* line = LayerGradient::create({195,180,147,171},{195,180,147,0},{1,0});
        line->setContentSize({378,1});
        line->setPosition(90,y);
        page->addChild(line);
    }
    Text(page,index ? "淬毒" : "坚守",{90,391},29,accents[index],true,true)->setAdditionalKerning(3);
    std::string description = hero->PassiveDescription();
    constexpr std::string_view fullStop = "。";
    const auto firstStop = description.find(fullStop);
    if (firstStop != std::string::npos && firstStop + fullStop.size() < description.size()) {
        description.insert(firstStop + fullStop.size(), "\n");
    }
    auto* passive = Text(page,description,{90,336},18,ivory,true);
    passive->setMaxLineWidth(378);
    passive->setLineSpacing(3);
    page->setOpacity(index ? 0 : 255);
}

void Selection::Portrait(int index) {
    auto* face = Button(index ? Alchemist : Warrior,{583.5f+113*index,75},{86,86},this);
    const auto color = accents[index];
    Plate(Ink(face),42.5f,42.5f,9,{104,93,76});
    auto* light = highlights[index] = Group(face);
    for (float side : {-42.f,42.f}) {
        Light(Glow(light,color,35,132),{side,0},.44f);
        Light(Glow(light,color,132,35),{0,side},.44f);
    }
    Plate(Ink(light),42.5f,42.5f,9,color);
    Ink(light)->drawSolidRect({-26,-54},{26,-52},Color4F(color));
    Light(Glow(light,color,83,14),{0,-53},.8f);

    auto* stencil = DrawNode::create();
    Plate(stencil,40.5f,40.5f,8,Color3B::WHITE);
    auto* clip = ClippingNode::create(stencil);
    face->addChild(clip);
    const auto size = art[index]->getTexture()->getContentSize();
    const float unit = size.width/600.f;
    Rect crop((index ? 357 : 383)*unit,(index ? 15 : 6)*unit,81*unit,81*unit);
    auto* image = faces[index] = Sprite::createWithTexture(art[index]->getTexture(),crop);
    image->setScale(1/unit);
    clip->addChild(image);
}

bool Selection::Build(GameSession* session) {
    if (!init()) return false;
    session_ = session;
    for (int i=0;i<2;++i) {
        heroes[i] = Character::Create(i+1);
        art[i] = Sprite::create(pictures[i]);
        if (!art[i] || !heroes[i]) return false;
        art[i]->setPosition(640,360);
        auto size = art[i]->getContentSize();
        art[i]->setScale(1280/size.width,720/size.height);
        addChild(art[i]);
    }
    art[1]->setOpacity(0);
    auto* bottom = LayerGradient::create({6,11,14,0},{6,11,14,232});
    bottom->setContentSize({1280,173});
    addChild(bottom);
    auto* left = LayerGradient::create({6,10,13,105},{6,10,13,0},{1,0});
    left->setContentSize({615,720});
    addChild(left);
    if (!Director::getInstance()->getTextureCache()->addImage("ui/button/click-effect/glow.png"))
        return false;
    harbor.Build(this);
    harbor.Tick(0,0);
    for (int i=0;i<2;++i) {
        Profile(i);
        Portrait(i);
    }

    auto* deck = Button(Deck,{168,237},{178,48},this);
    Text(deck,"初始卡组",{8,0},20)->setAdditionalKerning(2);
    Chevron(deck,74,1);
    auto* symbol = Ink(deck);
    for (float angle : {-.27f,0.f,.27f}) {
        Vec2 rect[] = {{-7,-10},{7,-10},{7,10},{-7,10}};
        for (auto& v : rect) v = v.rotateByAngle(Vec2::ZERO,-angle)+Vec2(-63+angle*18,0);
        symbol->drawPolygon(rect,4,{.1f,.11f,.11f,1},.6f,Color4F(ivory));
    }
    auto* back = Button(Back,{94,72},{108,56},this);
    Chevron(back,-28,-1);
    Text(back,"返回",{12,0},22);
    auto* go = Button(Start,{1102,72},{236,58},this);
    auto* panel = Ink(go);
    Plate(panel,118,29,10,{184,144,91});
    Plate(panel,116,27,9,{23,21,20});
    Plate(panel,113,24,8,{132,104,67});
    Plate(panel,112,23,7,{43,36,29});
    // Optical centering: the arrow follows the title, shifted left by 6 px.
    Text(go,"启程",{-6,0},27,gold)->setAdditionalKerning(3);
    Chevron(go,45,1,gold);
    Bind();
    Feedback();
    scheduleUpdate();
    return true;
}

void Selection::Select(int index) {
    if (selected == index) return;
    selected = index;
    harbor.phase = 0;
    art[1]->stopAllActions();
    art[1]->runAction(Sequence::create(DelayTime::create(.11f),
        FadeTo::create(.29f,index ? 255 : 0),nullptr));
    for (int i=0;i<2;++i) {
        profiles[i]->stopAllActions();
        profiles[i]->runAction(Sequence::create(FadeOut::create(.12f),DelayTime::create(.09f),
            FadeTo::create(.34f,i==selected ? 255 : 0),nullptr));
    }
    Feedback();
}

void Selection::ShowDeck() {
    const auto& hero = heroes[selected];
    auto deck = hero->StarterDeck();
    std::vector<std::pair<CardId,int>> stacks;
    for (CardId id : deck) {
        auto entry = std::find_if(stacks.begin(),stacks.end(),
                                  [id](const auto& pair){return pair.first==id;});
        if (entry == stacks.end()) stacks.emplace_back(id,1);
        else ++entry->second;
    }
    modal = LayerColor::create({3,11,18,181});
    addChild(modal,10);
    auto* panel = Ink(modal);
    panel->setPosition(640,360);
    Plate(panel,570,260,9,{174,145,101});
    Plate(panel,569,259,8,{13,21,24});
    Plate(panel,565,255,6,{101,86,65});
    Plate(panel,564,254,5,{23,36,41});
    Text(modal,"初始卡组",{640,572},34,ivory,false,true);
    Text(modal,std::string(hero->Name())+" · 共 "+std::to_string(deck.size())+" 张",
         {640,528},18,{172,189,190});
    panel->drawLine({-535,137},{535,137},{.74f,.67f,.53f,.33f});
    float spacing = std::min(181.5f,1090.f/std::max<size_t>(1,stacks.size()));
    const float deckScale = std::min(cardScale,(spacing-12)/500);
    for (size_t i=0;i<stacks.size();++i) {
        auto* card = CardView::Create(stacks[i].first);
        if (!card) {
            Activate(Close);
            ui_helper::ShowToast(this,"卡牌资源加载失败",true);
            return;
        }
        float x = 640+(i-(stacks.size()-1)*.5f)*spacing;
        card->setPosition(x,350);
        card->setScale(deckScale);
        modal->addChild(card,1);
        Text(modal,"×"+std::to_string(stacks[i].second),{x,210},20);
    }
    auto* close = ui_helper::CreateButton("关闭",{148,46},[this] { Activate(Close); });
    if (close) {
        close->setPosition({640,149});
        modal->addChild(close);
    }
}

void Selection::Activate(Action action) {
    if (leaving || action==None || (modal && action!=Close)) return;
    if (action==Warrior || action==Alchemist) {
        if (selected==action-Warrior) return;
        Select(action-Warrior);
        ui_helper::PlaySfx("ui/button/click.ogg");
        return;
    }
    hover = press = None;
    if (action==Close && modal) {
        modal->removeFromParent();
        modal = nullptr;
    } else if (action==Deck) {
        ui_helper::PlaySfx("ui/confirm/open.ogg");
        ShowDeck();
    } else if (action==Start || action==Back) {
        leaving = true;
        ui_helper::PlaySfx("ui/button/click.ogg");
        if (action==Start) session_->StartSoloRun(heroes[selected]->Id());
        else session_->ReturnToMenu();
        return;
    }
    Feedback();
}

Selection::Action Selection::Hit(Vec2 point) const {
    if (modal) return None;
    for (Action action : {Back,Deck,Warrior,Alchemist,Start})
        if (controls[action].bounds.containsPoint(point)) return action;
    return None;
}

void Selection::Feedback() {
    for (int i=0;i<2;++i) {
        highlights[i]->setVisible(i==selected);
        faces[i]->setColor(i==selected || hover==Warrior+i ? Color3B::WHITE : Color3B(175,175,175));
    }
    for (int i=Back;i<=Start;++i) {
        auto* node = controls[i].node;
        if (!node) continue;
        node->setScale(press==i ? .97f : hover==i ? 1.04f : 1.f);
    }
}

void Selection::Bind() {
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](EventMouse* event) {
        const auto action = Hit({event->getCursorX(),event->getCursorY()});
        if (action==hover) return;
        hover = action;
        Feedback();
    };
    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* t,Event*) {
        if (modal) return true; // The common close button receives touches first.
        if (leaving || press!=None) return false;
        press = Hit(t->getLocation());
        Feedback();
        return press!=None;
    };
    touch->onTouchCancelled = [this](Touch*,Event*) { press=None; Feedback(); };
    touch->onTouchEnded = [this](Touch* t,Event*) {
        Action action = press;
        press = None;
        Feedback();
        if (action==Hit(t->getLocation()) && t->getLocation().distance(t->getStartLocation())<10)
            Activate(action);
    };
    auto* keys = EventListenerKeyboard::create();
    keys->onKeyReleased = [this](EventKeyboard::KeyCode key,Event*) {
        if (key==EventKeyboard::KeyCode::KEY_ESCAPE) Activate(modal ? Close : Back);
        else if (!modal && (key==EventKeyboard::KeyCode::KEY_LEFT_ARROW ||
                            key==EventKeyboard::KeyCode::KEY_RIGHT_ARROW))
            Activate(selected ? Warrior : Alchemist);
    };
    auto* dispatch = getEventDispatcher();
    dispatch->addEventListenerWithSceneGraphPriority(mouse,this);
    dispatch->addEventListenerWithSceneGraphPriority(touch,this);
    dispatch->addEventListenerWithSceneGraphPriority(keys,this);
}
} // namespace

CharacterSelectScene* CharacterSelectScene::CreateScene(GameSession* session) {
    if (!session) return nullptr;
    auto* scene = new Selection();
    if (!scene->Build(session)) {
        scene->release();
        return nullptr;
    }
    scene->autorelease();
    return scene;
}


