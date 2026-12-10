#pragma once
#include <random>
#include <vector>
#include "Common/BattleSnapshot.h"

// 阶段 0 空壳：仅冻结公开签名，实现见阶段 1 的 DeckPile.cpp
// 合并 Deck / Hand / DiscardPile 三个紧凑牌堆类

class DiscardPile
{
public:
    void Add(CardSnapshot card);
    std::vector<CardSnapshot> TakeAll();
    int Size() const;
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