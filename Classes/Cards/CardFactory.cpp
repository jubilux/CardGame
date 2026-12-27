#include "CardFactory.h"

#include "Battle/IBattleEffects.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

// ---- 具体卡牌效果派生类（通过参数化复用同类型机制） ----

// 单体直接伤害牌（如打击、重击）。
class DamageCard final : public Card {
public:
    DamageCard(CardInfo info, int damage) : Card(std::move(info)), damage_(damage) {}

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const override {
        fx.DealDamage(target, damage_, owner);
    }
    std::unique_ptr<Card> Clone() const override {
        return std::make_unique<DamageCard>(*this);
    }

private:
    int damage_;
};

// 护盾牌（兼容仅自身加盾与援护队友/自身两种目标模式）。
class BlockCard final : public Card {
public:
    BlockCard(CardInfo info, int block)
        : Card(std::move(info)), block_(block) {}

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const override {
        fx.GainBlock(Info().target == TargetType::Self ? owner : target, block_);
    }
    std::unique_ptr<Card> Clone() const override {
        return std::make_unique<BlockCard>(*this);
    }

private:
    int block_;
};

// 单体施毒牌（如毒针）。
class PoisonCard final : public Card {
public:
    PoisonCard(CardInfo info, int stacks)
        : Card(std::move(info)), stacks_(stacks) {}

    void Resolve(IBattleEffects& fx, PlayerId, EntityId target) const override {
        fx.ApplyPoison(target, stacks_);
    }
    std::unique_ptr<Card> Clone() const override {
        return std::make_unique<PoisonCard>(*this);
    }

private:
    int stacks_;
};

// 消耗中毒结算爆发伤害牌（如引爆）。
class IgniteCard final : public Card {
public:
    IgniteCard(CardInfo info, int limit, int base, int bonus)
        : Card(std::move(info)), limit_(limit), base_(base), bonus_(bonus) {}

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const override {
        // 先按上限结算可消耗的中毒层数，再按基础伤害 + 每层加成造成伤害
        const int consumed = std::min(fx.GetPoison(target), limit_);
        if (consumed > 0) fx.ConsumePoison(target, consumed);
        fx.DealDamage(target, base_ + bonus_ * consumed, owner);
    }
    std::unique_ptr<Card> Clone() const override {
        return std::make_unique<IgniteCard>(*this);
    }

private:
    int limit_;
    int base_;
    int bonus_;
};

// 抽牌与可选回能牌（如洞察、整备）。
class DrawCard final : public Card {
public:
    DrawCard(CardInfo info, int draw, int energy)
        : Card(std::move(info)), draw_(draw), energy_(energy) {}

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId) const override {
        fx.DrawCards(owner, draw_);
        if (energy_ > 0) fx.GainEnergy(owner, energy_);
    }
    std::unique_ptr<Card> Clone() const override {
        return std::make_unique<DrawCard>(*this);
    }

private:
    int draw_;
    int energy_;
};

// 全体敌人伤害牌（如疾风斩）。
class AoeDamageCard final : public Card {
public:
    AoeDamageCard(CardInfo info, int damage)
        : Card(std::move(info)), damage_(damage) {}

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId) const override {
        fx.DealDamageAllEnemies(damage_, owner);
    }
    std::unique_ptr<Card> Clone() const override {
        return std::make_unique<AoeDamageCard>(*this);
    }

private:
    int damage_;
};

using Type = CardType;
using Target = TargetType;
using Tag = CardTag;
using Prototypes = std::vector<std::unique_ptr<Card>>;

// 构造全量卡牌原型表；新增同类牌只需在此追加原型条目。
Prototypes BuildCards() {
    Prototypes cards;
    cards.push_back(std::make_unique<DamageCard>(CardInfo{
        1, "打击", 1, Type::Attack, Target::SingleEnemy, {Tag::Basic}, "造成 6 点伤害"}, 6));
    cards.push_back(std::make_unique<DamageCard>(CardInfo{
        2, "重击", 2, Type::Attack, Target::SingleEnemy, {Tag::Heavy}, "造成 12 点伤害"}, 12));
    cards.push_back(std::make_unique<BlockCard>(CardInfo{
        3, "格挡", 1, Type::Skill, Target::Self, {Tag::Defense}, "获得 5 点护盾"}, 5));
    cards.push_back(std::make_unique<BlockCard>(CardInfo{
        4, "壁垒", 2, Type::Skill, Target::Self, {Tag::Defense}, "获得 10 点护盾"}, 10));
    cards.push_back(std::make_unique<PoisonCard>(CardInfo{
        5, "毒针", 1, Type::Skill, Target::SingleEnemy, {Tag::Poison}, "施加 3 层中毒"}, 3));
    cards.push_back(std::make_unique<IgniteCard>(CardInfo{
        6, "引爆", 1, Type::Attack, Target::SingleEnemy, {Tag::PoisonConsume},
        "消耗至多 3 层中毒，造成 2 点伤害，每层再加 3 点"}, 3, 2, 3));
    cards.push_back(std::make_unique<DrawCard>(CardInfo{
        7, "洞察", 1, Type::Skill, Target::NoTarget, {Tag::Draw}, "抽 2 张牌"}, 2, 0));
    cards.push_back(std::make_unique<DrawCard>(CardInfo{
        8, "整备", 1, Type::Skill, Target::NoTarget, {Tag::Draw, Tag::Energy},
        "抽 1 张牌，回复 1 点能量"}, 1, 1));
    cards.push_back(std::make_unique<BlockCard>(CardInfo{
        9, "援护", 1, Type::Skill, Target::AllyOrSelf, {Tag::Defense, Tag::Coop},
        "为自己或队友提供 6 点护盾"}, 6));
    cards.push_back(std::make_unique<AoeDamageCard>(CardInfo{
        10, "疾风斩", 2, Type::Attack, Target::AllEnemies, {Tag::Aoe},
        "对所有存活敌人各造成 5 点伤害"}, 5));

    return cards;
}

// 惰性初始化的全局只读卡牌原型注册表。
const Prototypes& Registry() {
    static const Prototypes cards = BuildCards();
    return cards;
}

const Card* FindCard(CardId id) {
    for (const auto& card : Registry()) {
        if (card->Info().id == id) return card.get();
    }
    return nullptr;
}

}  // namespace

namespace card_factory {

std::unique_ptr<Card> Create(CardId id) {
    const Card* prototype = FindCard(id);
    if (!prototype) throw std::invalid_argument("Unknown card ID: " + std::to_string(id));
    return prototype->Clone();
}

bool Exists(CardId id) {
    return FindCard(id) != nullptr;
}

CardId MaxCardId() {
    CardId result = 0;
    for (const auto& card : Registry()) result = std::max(result, card->Info().id);
    return result;
}

const std::vector<CardInfo>& AllSpecs() {
    static const auto specs = [] {
        std::vector<CardInfo> result;
        for (const auto& card : Registry()) result.push_back(card->Info());
        return result;
    }();
    return specs;
}

}  // namespace card_factory
