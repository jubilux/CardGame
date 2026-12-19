#include "Relic.h"

#include "Card.h"
#include "Battle/IBattleEffects.h"

#include <stdexcept>

namespace {

class HarborCharm final : public Relic {
public:
    RelicId Id() const override { return 1; }
    std::string Name() const override { return "开场护符"; }
    std::string Description() const override { return "战斗开始时获得 4 点护盾，仅首轮生效。"; }
    void OnBattleStart(IBattleEffects& fx, PlayerId owner) override {
        fx.GainBlock(owner, 4);
    }
};

class KindleFlint final : public Relic {
public:
    RelicId Id() const override { return 2; }
    std::string Name() const override { return "引火石"; }
    std::string Description() const override { return "每回合首次成功出牌后回复 1 点能量。"; }
    void OnBattleStart(IBattleEffects&, PlayerId) override { used_ = false; }
    void OnTurnStart() override { used_ = false; }
    void OnCardPlayed(IBattleEffects& fx, PlayerId owner, const Card&, EntityId) override {
        if (used_) return;
        used_ = true;
        fx.GainEnergy(owner, 1);
    }

private:
    bool used_ = false;
};

class VenomPendant final : public Relic {
public:
    RelicId Id() const override { return 3; }
    std::string Name() const override { return "淬毒吊坠"; }
    std::string Description() const override {
        return "单体攻击后，若目标存活且仍中毒，追加 1 层中毒和 2 点伤害。";
    }
    void OnCardPlayed(IBattleEffects& fx, PlayerId owner,
                      const Card& card, EntityId target) override {
        const auto& info = card.Info();
        // Check poison after Ignite has consumed its stacks.
        if (info.type != CardType::Attack || info.target != TargetType::SingleEnemy ||
            !fx.IsAlive(target) || fx.GetPoison(target) <= 0) return;
        fx.ApplyPoison(target, 1);
        fx.DealDamage(target, 2, owner);
    }
};

class WatchBadge final : public Relic {
public:
    RelicId Id() const override { return 4; }
    std::string Name() const override { return "守夜徽章"; }
    std::string Description() const override {
        return "回合结束获得 3 点护盾，随后若护盾达到 8 点，再获得 2 点。";
    }
    void OnTurnEnd(IBattleEffects& fx, PlayerId owner) override {
        fx.GainBlock(owner, 3);
        if (fx.GetBlock(owner) >= 8) fx.GainBlock(owner, 2);
    }
};

}  // namespace

std::unique_ptr<Relic> Relic::Create(RelicId id) {
    switch (id) {
        case 1: return std::make_unique<HarborCharm>();
        case 2: return std::make_unique<KindleFlint>();
        case 3: return std::make_unique<VenomPendant>();
        case 4: return std::make_unique<WatchBadge>();
        default: throw std::invalid_argument("Unknown relic ID: " + std::to_string(id));
    }
}

RelicId Relic::MaxRelicId() { return 4; }
