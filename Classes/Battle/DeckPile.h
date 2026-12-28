#pragma once

#include "Common/BattleSnapshot.h"  // 卡牌快照与编号
#include <random>                   // 洗牌使用的随机数生成器
#include <vector>                   // 保存卡牌与展示用的编号

enum class PileType { Draw, Discard };

/*
 * 抽牌堆与弃牌堆的抽象基类。
 * 两者共用卡牌存储和数量查询，具体的展示顺序由派生类决定。
 * 界面只能取得编号副本，不能通过展示接口修改实际牌序。
 */
class CardPile
{
public:
    virtual ~CardPile() = default;

    int Size() const;
    virtual std::vector<CardId> GetDisplayCards() const = 0;

protected:
    // 保留派生类的复制和移动能力，限制外部直接操作基类部分。
    CardPile() = default;
    CardPile(const CardPile&) = default;
    CardPile& operator=(const CardPile&) = default;
    CardPile(CardPile&&) noexcept = default;
    CardPile& operator=(CardPile&&) noexcept = default;

    std::vector<CardSnapshot> cards_;
};

// 弃牌堆按弃牌顺序保存卡牌，查看时优先显示最近弃掉的牌。
class DiscardPile : public CardPile
{
public:
    void Add(CardSnapshot card);
    std::vector<CardSnapshot> TakeAll();
    std::vector<CardId> GetDisplayCards() const override;
};

// 抽牌堆负责洗牌和抽牌。查看时只排序编号副本，隐藏后续抽牌顺序。
class Deck : public CardPile
{
public:
    void Reset(std::vector<CardSnapshot> batch, std::mt19937& rng);
    bool Draw(DiscardPile& discard, std::mt19937& rng, CardSnapshot& out);
    std::vector<CardId> GetDisplayCards() const override;
};

/*
 * 手牌按实例编号区分同名卡牌。
 * 战斗界面需要按原顺序读取完整快照，因此手牌保留独立的只读接口。
 */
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
