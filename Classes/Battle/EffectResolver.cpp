#include "Battle/EffectResolver.h"
#include <algorithm>

void effect_resolver::ApplyDamage(Vitals& target, int amount) {
    if (amount <= 0) return;

    const int absorbed = std::min(target.block, amount);
    target.block -= absorbed;
    target.hp = std::max(0, target.hp - (amount - absorbed));
}

void effect_resolver::TickPoison(Vitals& target) {
    if (target.hp <= 0 || target.poison <= 0) return;

    target.hp = std::max(0, target.hp - target.poison);
    --target.poison;
}