#pragma once

#include "Common/GameTypes.h"

#include <memory>
#include <string>
#include <vector>

class IBattleEffects;

// 卡牌静态配置元数据，用于规则查询、费用判定以及 UI 展示。
struct CardInfo {
    CardId id = 0;                                  // 卡牌原型编号（同种卡牌共享同一 ID）
    std::string name;                               // 卡牌名称
    int cost = 0;                                   // 能量消耗
    CardType type = CardType::Attack;               // 卡牌类型（攻击 / 技能等）
    TargetType target = TargetType::SingleEnemy;    // 目标选择类型
    std::vector<CardTag> tags;                      // 机制标签（用于角色被动、遗物联动判定）
    std::string description;                        // 牌面效果描述
};

// 卡牌抽象基类。
// 通过纯虚函数 Resolve 解耦具体牌面效果与战斗状态，并支持基于 Clone 的原型复制。
class Card {
public:
    // 返回卡牌的静态配置信息。
    const CardInfo& Info() const;

    // 判断该卡牌是否包含指定机制标签。
    bool HasTag(CardTag tag) const;

    // 结算卡牌效果；调用前战斗模块已校验目标合法性并扣除对应能量。
    // 通过 fx 向战斗状态提交伤害、护盾、抽牌等请求；owner 为出牌玩家，
    // target 为目标实体（无目标或全体目标牌可忽略）。
    virtual void Resolve(IBattleEffects& fx, PlayerId owner, EntityId target) const = 0;

    // 多态克隆当前卡牌对象，用于工厂从原型表生成独立卡牌实例。
    virtual std::unique_ptr<Card> Clone() const = 0;

    virtual ~Card() = default;

protected:
    explicit Card(CardInfo info);

private:
    CardInfo info_;  // 卡牌静态信息
};
