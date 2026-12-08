#pragma once

#include "Card.h"

namespace card_factory {

// Throws std::invalid_argument for an unknown card.
std::unique_ptr<Card> Create(CardId id);
bool Exists(CardId id);
CardId MaxCardId();
const std::vector<CardInfo>& AllSpecs();

}  // namespace card_factory
