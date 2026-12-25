#include "PotionFactory.h"

#include "Battle/IBattleEffects.h"

namespace {

struct PotionSpec {
    PotionInfo info;
    void (*resolve)(IBattleEffects&, PlayerId, EntityId);
};

const auto& Registry() {
    static const PotionSpec specs[] = {
        {{1, "钢铁药剂", TargetType::Self, "战斗中使用：获得 12 点护盾"},
         [](IBattleEffects& fx, PlayerId owner, EntityId) {
             fx.GainBlock(owner, 12);
         }},
        {{2, "剧毒药剂", TargetType::SingleEnemy, "战斗中使用：对单体敌人施加 5 层中毒"},
         [](IBattleEffects& fx, PlayerId, EntityId target) {
             fx.ApplyPoison(target, 5);
         }},
        {{3, "能量药剂", TargetType::Self, "战斗中使用：本回合获得 2 点能量"},
         [](IBattleEffects& fx, PlayerId owner, EntityId) {
             fx.GainEnergy(owner, 2);
         }},
    };
    return specs;
}

const PotionSpec* FindSpec(PotionId id) {
    for (const auto& spec : Registry()) {
        if (spec.info.id == id) return &spec;
    }
    return nullptr;
}

class ConfiguredPotion final : public Potion {
public:
    explicit ConfiguredPotion(const PotionSpec& spec) : spec_(spec) {}

    const PotionInfo& Info() const override { return spec_.info; }

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const override {
        spec_.resolve(fx, owner, target);
    }

private:
    const PotionSpec& spec_;
};

}  // namespace

namespace potion_factory {

bool Exists(PotionId id) {
    return FindSpec(id) != nullptr;
}

std::unique_ptr<Potion> Create(PotionId id) {
    const auto* spec = FindSpec(id);
    if (!spec) return nullptr;
    return std::make_unique<ConfiguredPotion>(*spec);
}

const std::vector<PotionInfo>& AllSpecs() {
    static const auto specs = [] {
        std::vector<PotionInfo> result;
        for (const auto& spec : Registry()) {
            result.push_back(spec.info);
        }
        return result;
    }();
    return specs;
}

}  // namespace potion_factory
