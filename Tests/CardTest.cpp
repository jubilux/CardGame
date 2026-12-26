#include "Cards/CardFactory.h"
#include "Cards/Character.h"
#include "Cards/RelicManager.h"
#include "Battle/IBattleEffects.h"

#include <algorithm>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace {

// 简易断言宏：条件不满足时抛出包含行号与表达式的异常，便于定位失败用例
#define CHECK(condition) \
    do { if (!(condition)) throw std::runtime_error( \
        std::string("line ") + std::to_string(__LINE__) + ": " #condition); } while (false)

// 记录战斗效果调用的事件类型与四元组（效果类型、目标、数值、来源）。
enum class Effect { Hit, HitEnemies, HitPlayers, Block, Poison, Consume, Draw, Energy };
using Event = std::tuple<Effect, EntityId, int, EntityId>;

// IBattleEffects 的轻量测试替身（Mock）。
// 仅记录效果请求序列以及中毒/护盾/生命等少量必要状态，不依赖完整战斗引擎。
class MockBattleEffects final : public IBattleEffects {
public:
    std::vector<Event> events;
    std::map<EntityId, int> poison, block, hp;

    void DealDamage(EntityId target, int amount, EntityId source) override {
        events.emplace_back(Effect::Hit, target, amount, source);
        // 仅在用例显式设置了目标血量时才模拟扣血与致死判定
        if (hp.count(target)) hp[target] -= amount;
    }
    void DealDamageAllEnemies(int amount, EntityId source) override {
        events.emplace_back(Effect::HitEnemies, 0, amount, source);
    }
    void DealDamageAllPlayers(int amount, EntityId source) override {
        events.emplace_back(Effect::HitPlayers, 0, amount, source);
    }
    void GainBlock(EntityId target, int amount) override {
        events.emplace_back(Effect::Block, target, amount, 0);
        block[target] += amount;
    }
    void ApplyPoison(EntityId target, int stacks) override {
        events.emplace_back(Effect::Poison, target, stacks, 0);
        poison[target] += stacks;
    }
    int GetPoison(EntityId target) const override {
        return poison.count(target) ? poison.at(target) : 0;
    }
    void ConsumePoison(EntityId target, int stacks) override {
        CHECK(stacks > 0 && stacks <= GetPoison(target));
        events.emplace_back(Effect::Consume, target, stacks, 0);
        poison[target] -= stacks;
    }
    int GetBlock(EntityId target) const override {
        return block.count(target) ? block.at(target) : 0;
    }
    bool IsAlive(EntityId target) const override {
        return !hp.count(target) || hp.at(target) > 0;
    }
    void DrawCards(PlayerId owner, int count) override {
        events.emplace_back(Effect::Draw, owner, count, 0);
    }
    void GainEnergy(PlayerId owner, int amount) override {
        events.emplace_back(Effect::Energy, owner, amount, 0);
    }
};

// 验证测试替身的基础护盾、施毒与消毒状态更新。
void TestEffects() {
    MockBattleEffects fx;
    IBattleEffects& effects = fx;
    effects.GainBlock(1, 5);
    effects.ApplyPoison(101, 4);
    effects.ConsumePoison(101, 3);
    CHECK(effects.GetBlock(1) == 5 && effects.GetPoison(101) == 1);
    CHECK(fx.events.size() == 3);
}

template <typename F>
void CheckInvalid(F create) {
    try {
        create();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected invalid_argument");
}

// 验证基础攻击牌的克隆独立性、标签判定与非法 ID 异常处理。
void TestAttacks() {
    for (int id : {1, 2}) {
        const auto card = card_factory::Create(id);
        const auto copy = card->Clone();
        CHECK(copy.get() != card.get());
        CHECK(copy->HasTag(id == 1 ? CardTag::Basic : CardTag::Heavy));
        CHECK(!copy->HasTag(CardTag::Defense));
        MockBattleEffects fx;
        copy->Resolve(fx, 2, 102);
        CHECK(fx.events == std::vector<Event>({{Effect::Hit, 102, id == 1 ? 6 : 12, 2}}));
    }
    CHECK(!card_factory::Exists(-1));
    CheckInvalid([] { card_factory::Create(0); });
}

// 遍历校验卡牌工厂注册表中的所有卡牌配置、克隆副本及单卡结算行为。
void TestRegistry() {
    using T = TargetType;
    using G = CardTag;
    struct Expected {
        int cost;
        CardType type;
        T target;
        std::vector<G> tags;
        EntityId choice;
        std::vector<Event> events;
    };
    const std::vector<Expected> cases = {
        {1, CardType::Attack, T::SingleEnemy, {G::Basic}, 101, {{Effect::Hit, 101, 6, 1}}},
        {2, CardType::Attack, T::SingleEnemy, {G::Heavy}, 101, {{Effect::Hit, 101, 12, 1}}},
        {1, CardType::Skill, T::Self, {G::Defense}, 0, {{Effect::Block, 1, 5, 0}}},
        {2, CardType::Skill, T::Self, {G::Defense}, 0, {{Effect::Block, 1, 10, 0}}},
        {1, CardType::Skill, T::SingleEnemy, {G::Poison}, 101, {{Effect::Poison, 101, 3, 0}}},
        {1, CardType::Attack, T::SingleEnemy, {G::PoisonConsume}, 101, {{Effect::Hit, 101, 2, 1}}},
        {1, CardType::Skill, T::NoTarget, {G::Draw}, 0, {{Effect::Draw, 1, 2, 0}}},
        {1, CardType::Skill, T::NoTarget, {G::Draw, G::Energy}, 0,
            {{Effect::Draw, 1, 1, 0}, {Effect::Energy, 1, 1, 0}}},
        {1, CardType::Skill, T::AllyOrSelf, {G::Defense, G::Coop}, 2, {{Effect::Block, 2, 6, 0}}},
        {2, CardType::Attack, T::AllEnemies, {G::Aoe}, 0, {{Effect::HitEnemies, 0, 5, 1}}},
    };
    CHECK(card_factory::MaxCardId() == 10);
    CHECK(card_factory::AllSpecs().size() == cases.size());
    std::set<CardId> seen;
    for (const auto& spec : card_factory::AllSpecs()) {
        CHECK(seen.insert(spec.id).second && card_factory::Exists(spec.id));
        const auto& expected = cases.at(spec.id - 1);
        auto card = card_factory::Create(spec.id);
        auto copy = card->Clone();
        CHECK(card.get() != copy.get());
        for (const Card* item : {card.get(), copy.get()}) {
            const auto& info = item->Info();
            CHECK(info.id == spec.id && info.name == spec.name && !info.name.empty());
            CHECK(info.description == spec.description && !info.description.empty());
            CHECK(info.cost == expected.cost && info.cost == spec.cost);
            CHECK(info.type == expected.type && info.type == spec.type);
            CHECK(info.target == expected.target && info.target == spec.target);
            CHECK(info.tags == expected.tags && info.tags == spec.tags);
            MockBattleEffects fx;
            item->Resolve(fx, 1, expected.choice);
            CHECK(fx.events == expected.events);
        }
    }
    MockBattleEffects fx;
    card_factory::Create(9)->Resolve(fx, 1, 1);
    CHECK(fx.GetBlock(1) == 6);
    CheckInvalid([] { card_factory::Create(11); });
}

// 覆盖不同中毒层数下“引爆”的消耗上限（至多 3 层）与伤害公式。
void TestIgnite() {
    for (int layers : {0, 1, 2, 3, 4, 10}) {
        MockBattleEffects fx;
        fx.poison[102] = layers;
        card_factory::Create(6)->Resolve(fx, 2, 102);
        const int used = std::min(3, layers);
        CHECK(fx.GetPoison(102) == layers - used);
        std::vector<Event> expected;
        if (used) expected.emplace_back(Effect::Consume, 102, used, 0);
        expected.emplace_back(Effect::Hit, 102, 2 + used * 3, 2);
        CHECK(fx.events == expected);
    }
}

// 验证铁壁战士与雾港毒术师的基础属性、初始牌组及出牌被动触发条件。
void TestCharacters() {
    auto warrior = Character::Create(1);
    auto alchemist = Character::Create(2);
    CHECK(warrior->Id() == 1 && warrior->MaxHp() == 47 && warrior->MaxRetainedBlock() == 2);
    CHECK(alchemist->Id() == 2 && alchemist->MaxHp() == 46 && alchemist->MaxRetainedBlock() == 0);
    CHECK(warrior->StarterDeck() == std::vector<CardId>({1, 1, 1, 1, 2, 3, 4, 9, 7, 8}));
    CHECK(alchemist->StarterDeck() == std::vector<CardId>({1, 3, 3, 4, 5, 5, 5, 6, 7, 8}));
    CheckInvalid([] { Character::Create(0); });

    MockBattleEffects fx;
    auto link = card_factory::Create(9);
    link->Resolve(fx, 1, 2);
    warrior->OnCardPlayed(fx, 1, *link, 2);
    CHECK(fx.GetBlock(2) == 6 && fx.GetBlock(1) == 1);
    auto needle = card_factory::Create(5);
    needle->Resolve(fx, 2, 102);
    alchemist->OnCardPlayed(fx, 2, *needle, 102);
    CHECK(fx.GetPoison(102) == 4);
    warrior->OnCardPlayed(fx, 1, *needle, 102);
    alchemist->OnCardPlayed(fx, 2, *card_factory::Create(6), 102);
    CHECK(fx.events.size() == 4);
}

// 验证遗物工厂、RelicManager 去重与各遗物生命周期钩子（开场/回合重置/回合结束）。
void TestRelics() {
    CHECK(Relic::MaxRelicId() == 4);
    for (int id = 1; id <= 4; ++id) {
        auto relic = Relic::Create(id);
        CHECK(relic->Id() == id && !relic->Name().empty() && !relic->Description().empty());
    }
    CheckInvalid([] { Relic::Create(5); });
    RelicManager first, second;
    CHECK(first.Add(1) && first.Add(2) && second.Add(2));
    CHECK(!first.Add(2) && !first.Add(0) && !first.Add(5));
    CHECK(first.Ids() == std::vector<RelicId>({1, 2}));
    MockBattleEffects fx;
    first.OnBattleStart(fx, 1);
    CHECK(fx.GetBlock(1) == 4);
    const auto strike = card_factory::Create(1);
    first.OnTurnStart();
    CHECK(fx.GetBlock(1) == 4);
    first.OnCardPlayed(fx, 1, *strike, 101);
    first.OnCardPlayed(fx, 1, *strike, 101);
    second.OnCardPlayed(fx, 2, *strike, 101);
    first.OnTurnStart();
    first.OnCardPlayed(fx, 1, *strike, 101);
    CHECK(fx.events == std::vector<Event>({{Effect::Block, 1, 4, 0}, {Effect::Energy, 1, 1, 0},
                                          {Effect::Energy, 2, 1, 0}, {Effect::Energy, 1, 1, 0}}));
    first.OnBattleStart(fx, 1);
    first.OnCardPlayed(fx, 1, *strike, 101);
    CHECK(fx.events.size() == 6 && fx.events.back() == Event(Effect::Energy, 1, 1, 0));

    for (const auto& [before, after] : std::map<int, int>{{0, 3}, {4, 7}, {5, 10}, {8, 13}}) {
        fx.block[2] = before;
        Relic::Create(4)->OnTurnEnd(fx, 2);
        CHECK(fx.GetBlock(2) == after);
    }
}

// 验证遗物严格按获得顺序触发，以及淬毒吊坠对非单体攻击/无毒/已死目标的过滤。
void TestRelicOrder() {
    const auto strike = card_factory::Create(1);
    for (bool flint_first : {false, true}) {
        RelicManager relics;
        CHECK(relics.Add(flint_first ? 2 : 3));
        CHECK(relics.Add(flint_first ? 3 : 2));
        MockBattleEffects fx;
        fx.poison[101] = 1;
        relics.OnCardPlayed(fx, 2, *strike, 101);
        std::vector<Event> expected{{Effect::Poison, 101, 1, 0}, {Effect::Hit, 101, 2, 2}};
        expected.insert(flint_first ? expected.begin() : expected.end(), Event(Effect::Energy, 2, 1, 0));
        CHECK(fx.events == expected);
    }
    MockBattleEffects fx;
    auto pendant = Relic::Create(3);
    pendant->OnCardPlayed(fx, 1, *strike, 101);
    fx.poison[101] = 2;
    pendant->OnCardPlayed(fx, 1, *card_factory::Create(10), 101);
    pendant->OnCardPlayed(fx, 1, *card_factory::Create(5), 101);
    fx.hp[101] = 0;
    pendant->OnCardPlayed(fx, 1, *strike, 101);
    CHECK(fx.events.empty());
}

// 综合联动测试：按“卡牌结算 -> 角色被动 -> 遗物钩子”顺序验证战士与毒术师的典型连招。
void TestCombos() {
    MockBattleEffects fx;
    RelicManager warrior_relics, alchemist_relics;
    CHECK(warrior_relics.Add(4) && alchemist_relics.Add(3));
    auto warrior = Character::Create(1);
    auto alchemist = Character::Create(2);
    // 按约定顺序依次调用三层钩子，在不重复实现 BattleManager 的前提下验证联动规则
    auto play = [&](Character& role, RelicManager& relics, PlayerId owner, CardId id, EntityId target) {
        auto card = card_factory::Create(id);
        card->Resolve(fx, owner, target);
        role.OnCardPlayed(fx, owner, *card, target);
        relics.OnCardPlayed(fx, owner, *card, target);
    };
    play(*warrior, warrior_relics, 1, 3, 1);
    CHECK(fx.GetBlock(1) == 6);
    warrior_relics.OnTurnEnd(fx, 1);
    CHECK(fx.GetBlock(1) == 11);

    fx.events.clear();
    play(*alchemist, alchemist_relics, 2, 5, 102);
    CHECK(fx.GetPoison(102) == 4);
    play(*alchemist, alchemist_relics, 2, 6, 102);
    CHECK(fx.GetPoison(102) == 2);
    CHECK(fx.events == std::vector<Event>({
        {Effect::Poison, 102, 3, 0}, {Effect::Poison, 102, 1, 0},
        {Effect::Consume, 102, 3, 0}, {Effect::Hit, 102, 11, 2},
        {Effect::Poison, 102, 1, 0}, {Effect::Hit, 102, 2, 2}}));
    for (const auto& [layers, hp] : std::map<int, int>{{3, 30}, {4, 11}}) {
        fx.events.clear();
        fx.poison[102] = layers;
        fx.hp[102] = hp;
        play(*alchemist, alchemist_relics, 2, 6, 102);
        CHECK(fx.events.size() == 2 && fx.GetPoison(102) == layers - 3);
    }
}

}  // namespace

/*int main() {
    try {
        TestEffects();
        TestAttacks();
        TestRegistry();
        TestIgnite();
        TestCharacters();
        TestRelics();
        TestRelicOrder();
        TestCombos();
        std::cout << "CardTest passed\n";
    } catch (const std::exception& error) {
        std::cerr << "CardTest failed: " << error.what() << '\n';
        return 1;
    }
}*/
