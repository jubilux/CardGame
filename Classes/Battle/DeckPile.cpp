#include"Battle/DeckPile.h"
#include<algorithm>
#include<utility>

void DiscardPile::Add(CardSnapshot card)
{
	cards_.push_back(card);
}
int DiscardPile::Size()const
{
	return static_cast<int>(cards_.size());
}
std::vector<CardSnapshot> DiscardPile::TakeAll()
{
	return std::exchange(cards_, {});
}
void Deck::Reset(std::vector<CardSnapshot> batch, std::mt19937& rng)
{
	cards_ = std::move(batch);
	std::shuffle(cards_.begin(), cards_.end(), rng);
}
bool Deck::Draw(DiscardPile& discard, std::mt19937& rng, CardSnapshot& out)
{
	if (cards_.empty())
	{
		Reset(discard.TakeAll(), rng);
	}
	if (cards_.empty())
	{
		return false;
	}
	out = cards_.back();
	cards_.pop_back();
	return true;
}
int Deck::Size()const
{
	return static_cast<int>(cards_.size());
}
const CardSnapshot* Hand::Find(CardInstanceId id)const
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
		[id](const CardSnapshot& card) {return card.instance_id == id; });
	if (it != cards_.end())
		cards_.erase(it);
}
void Hand::Add(CardSnapshot card)
{
	cards_.push_back(card);
}
const std::vector<CardSnapshot>& Hand::View()const
{
	return cards_;
}