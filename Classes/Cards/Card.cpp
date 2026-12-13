#include "Card.h"

#include <algorithm>
#include <utility>

Card::Card(CardInfo info) : info_(std::move(info)) {}

const CardInfo& Card::Info() const {
    return info_;
}

bool Card::HasTag(CardTag tag) const {
    return std::find(info_.tags.begin(), info_.tags.end(), tag) != info_.tags.end();
}
