#include "Battle/DeckPile.h"

#include <algorithm>  // 查找、排序与洗牌
#include <utility>    // 移动和交换容器

int CardPile::Size() const
{
    return static_cast<int>(cards_.size());
}

void DiscardPile::Add(CardSnapshot card)
{
    cards_.push_back(card);
}

std::vector<CardSnapshot> DiscardPile::TakeAll()
{
    return std::exchange(cards_, {});
}

std::vector<CardId> DiscardPile::GetDisplayCards() const
{
    std::vector<CardId> ids;
    ids.reserve(cards_.size());
    for (auto it = cards_.crbegin(); it != cards_.crend(); ++it)
        ids.push_back(it->card_id);
    return ids;
}

void Deck::Reset(std::vector<CardSnapshot> batch, std::mt19937& rng)
{
    cards_ = std::move(batch);
    std::shuffle(cards_.begin(), cards_.end(), rng);
}

bool Deck::Draw(DiscardPile& discard, std::mt19937& rng, CardSnapshot& out)
{
    if (cards_.empty())
        Reset(discard.TakeAll(), rng);

    // 两个牌堆均为空时停止抽牌，保留原有输出参数。
    if (cards_.empty())
        return false;

    out = cards_.back();
    cards_.pop_back();
    return true;
}

std::vector<CardId> Deck::GetDisplayCards() const
{
    std::vector<CardId> ids;
    ids.reserve(cards_.size());
    for (const auto& card : cards_)
        ids.push_back(card.card_id);
    std::sort(ids.begin(), ids.end());
    return ids;
}

const CardSnapshot* Hand::Find(CardInstanceId id) const
{
    for (const auto& card : cards_)
    {
        if (card.instance_id == id)
            return &card;
    }
    return nullptr;
}

void Hand::Erase(CardInstanceId id)
{
    auto it = std::find_if(cards_.begin(), cards_.end(),
        [id](const CardSnapshot& card) { return card.instance_id == id; });
    if (it != cards_.end())
        cards_.erase(it);
}

void Hand::Add(CardSnapshot card)
{
    cards_.push_back(card);
}

const std::vector<CardSnapshot>& Hand::View() const
{
    return cards_;
}
