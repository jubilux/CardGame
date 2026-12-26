#include "Character.h"

#include "Card.h"
#include "Battle/IBattleEffects.h"

#include <stdexcept>

namespace {

// 角色 1：铁壁战士 —— 偏向防御与队友援护，具备防御牌额外加盾与回合护盾保留被动。
class Bastion final : public Character {
public:
    int Id() const override { return 1; }
    const char* Name() const override { return "铁壁战士"; }
    const char* PassiveDescription() const override {
        return "打出防御牌时自身额外获得 1 点护盾。新回合可保留至多 2 点护盾。";
    }
    int MaxHp() const override { return 47; }
    int MaxRetainedBlock() const override { return 2; }
    std::vector<CardId> StarterDeck() const override {
        return {1, 1, 1, 1, 2, 3, 4, 9, 7, 8};
    }
    void OnCardPlayed(IBattleEffects& fx, PlayerId owner, const Card& card, EntityId) override {
        // 即使“援护”选择为队友加盾，战士自身的防御被动依然加在施法者本人身上
        if (card.HasTag(CardTag::Defense)) fx.GainBlock(owner, 1);
    }
};

// 角色 2：雾港毒术师 —— 围绕施毒叠加与“引爆”爆发输出。
class Alchemist final : public Character {
public:
    int Id() const override { return 2; }
    const char* Name() const override { return "雾港毒术师"; }
    const char* PassiveDescription() const override {
        return "打出施毒牌时对同一目标额外施加 1 层中毒。用引爆消耗中毒造成伤害。";
    }
    int MaxHp() const override { return 46; }
    std::vector<CardId> StarterDeck() const override {
        return {1, 3, 3, 4, 5, 5, 5, 6, 7, 8};
    }
    void OnCardPlayed(IBattleEffects& fx, PlayerId, const Card& card, EntityId target) override {
        if (card.HasTag(CardTag::Poison)) fx.ApplyPoison(target, 1);
    }
};

}  // namespace

std::unique_ptr<Character> Character::Create(int id) {
    switch (id) {
        case 1: return std::make_unique<Bastion>();
        case 2: return std::make_unique<Alchemist>();
        default: throw std::invalid_argument("Unknown character ID: " + std::to_string(id));
    }
}
