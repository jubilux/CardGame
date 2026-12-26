#include "PotionFactory.h"

#include "Battle/IBattleEffects.h"

namespace {

const PotionInfo* FindInfo(PotionId id) {
    for (const auto& info : potion_factory::AllSpecs()) {
        if (info.id == id) return &info;
    }
    return nullptr;
}

// 按静态配置编号分派具体药水效果的统一实现类。
class ConfiguredPotion final : public Potion {
public:
    explicit ConfiguredPotion(const PotionInfo& info) : info_(info) {}

    const PotionInfo& Info() const override { return info_; }

    void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const override {
        switch (info_.id) {
            case 1: fx.GainBlock(owner, 12); break;     // 钢铁药剂
            case 2: fx.ApplyPoison(target, 5); break;   // 剧毒药剂
            case 3: fx.GainEnergy(owner, 2); break;     // 能量药剂
        }
    }

private:
    const PotionInfo& info_;
};

}  // namespace

namespace potion_factory {

bool Exists(PotionId id) {
    return FindInfo(id) != nullptr;
}

std::unique_ptr<Potion> Create(PotionId id) {
    const auto* info = FindInfo(id);
    if (!info) return nullptr;
    return std::make_unique<ConfiguredPotion>(*info);
}

}  // namespace potion_factory
