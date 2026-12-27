#pragma once

#include <algorithm>   // STL算法库，用于排序、洗牌等操作
#include <random>      // 随机数生成器，用于控制洗牌顺序
#include <vector>      // 动态数组，用于存储卡牌
#include "Common/BattleSnapshot.h"  // 卡牌快照及相关数据类型

// 强类型枚举，区分抽牌堆和弃牌堆
enum class PileType { Draw, Discard };

/*
 * 弃牌堆类
 * 负责保存战斗过程中使用或丢弃的卡牌，
 * 支持添加卡牌、取出全部卡牌和查询弃牌堆信息。
 *
 * 采用封装思想，将存储卡牌的容器设为私有成员，
 * 外部通过公共接口操作弃牌堆，避免直接修改内部数据。
 */
class DiscardPile
{
public:
    // 弃牌堆的操作与查询接口
    void Add(CardSnapshot card);
    std::vector<CardSnapshot> TakeAll();
    int Size() const;

    // 按照弃牌的先后顺序逆序展示，最近丢弃的牌优先显示
    std::vector<CardId> GetDisplayCards() const
    {
        std::vector<CardId> ids;
        ids.reserve(cards_.size());

        for (auto it = cards_.crbegin(); it != cards_.crend(); ++it)
            ids.push_back(it->card_id);

        return ids;
    }

private:
    // 使用动态数组保存弃牌堆中的卡牌快照
    std::vector<CardSnapshot> cards_;
};

/*
 * 抽牌堆类
 * 负责牌堆初始化、洗牌、抽牌以及弃牌堆的回收。
 * 当抽牌堆为空时，将弃牌堆中的卡牌重新洗入抽牌堆。
 *
 * 将抽牌和洗牌逻辑封装在类内部，
 * 通过引用与弃牌堆对象及随机数生成器进行协作，
 * 外部无需了解牌堆内部的具体实现。
 */
class Deck
{
public:
    // 牌堆初始化与洗牌接口
    void Reset(std::vector<CardSnapshot> batch, std::mt19937& rng);

    // 抽牌接口，抽牌堆和弃牌堆均为空时返回 false
    bool Draw(DiscardPile& discard, std::mt19937& rng, CardSnapshot& out);

    int Size() const;

    // 仅对展示副本排序，避免暴露或改变实际抽牌顺序
    std::vector<CardId> GetDisplayCards() const
    {
        std::vector<CardId> ids;
        ids.reserve(cards_.size());

        for (const auto& card : cards_)
            ids.push_back(card.card_id);

        std::sort(ids.begin(), ids.end());

        return ids;
    }

private:
    // 保存抽牌堆中的卡牌快照
    std::vector<CardSnapshot> cards_;
};

/*
 * 手牌类
 * 负责管理玩家当前持有的卡牌，
 * 支持根据卡牌实例编号查找、删除和添加卡牌。
 *
 * 通过私有容器封装手牌数据，
 * 使用常量指针和常量引用提供只读访问接口，
 * 避免外部直接修改手牌，同时减少不必要的数据复制。
 */
class Hand
{
public:
    // 手牌的查找、删除与添加接口
    const CardSnapshot* Find(CardInstanceId id) const;
    void Erase(CardInstanceId id);
    void Add(CardSnapshot card);

    // 通过常量引用提供手牌的只读访问
    const std::vector<CardSnapshot>& View() const;

private:
    // 保存玩家当前持有的卡牌快照
    std::vector<CardSnapshot> cards_;
};