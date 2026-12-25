#pragma once

#include "Potion.h"

#include <memory>
#include <vector>

namespace potion_factory {

bool Exists(PotionId id);
// Returns nullptr for an empty slot or an unknown ID.
std::unique_ptr<Potion> Create(PotionId id);
// Contains the implemented potions in ascending ID order.
const std::vector<PotionInfo>& AllSpecs();

}  // namespace potion_factory
