#pragma once
#include <algorithm>
#include <random>
#include <vector>
#include "Common/BattleSnapshot.h"

enum class PileType { Draw, Discard };
// 合并 Deck / Hand / DiscardPile 三个紧凑牌堆类

class DiscardPile
{
public:
    void Add(CardSnapshot card);
    std::vector<CardSnapshot> TakeAll();
    int Size() const;
    std::vector<CardId> GetDisplayCards() const
    {
        std::vector<CardId> ids;
        ids.reserve(cards_.size());
        for (auto it = cards_.crbegin(); it != cards_.crend(); ++it)
            ids.push_back(it->card_id);
        return ids;
    }
private:
    std::vector<CardSnapshot> cards_;
};

class Deck
{
public:
    void Reset(std::vector<CardSnapshot> batch, std::mt19937& rng);
    // 抽牌堆为空时内部把 DiscardPile 洗回；两堆皆空返回 false
    bool Draw(DiscardPile& discard, std::mt19937& rng, CardSnapshot& out);
    int Size() const;
    // 只对展示副本排序，不暴露或修改实际抽取顺序。
    std::vector<CardId> GetDisplayCards() const
    {
        std::vector<CardId> ids;
        ids.reserve(cards_.size());
        for (const auto& card : cards_) ids.push_back(card.card_id);
        std::sort(ids.begin(), ids.end());
        return ids;
    }
private:
    std::vector<CardSnapshot> cards_;
};

class Hand
{
public:
    const CardSnapshot* Find(CardInstanceId id) const;
    void Erase(CardInstanceId id);
    void Add(CardSnapshot card);
    const std::vector<CardSnapshot>& View() const;
private:
    std::vector<CardSnapshot> cards_;
};