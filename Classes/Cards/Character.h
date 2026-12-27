#pragma once

#include "Common/GameTypes.h"

#include <memory>
#include <vector>

class Card;
class IBattleEffects;

// 可选职业（角色）抽象基类。
// 封装角色的生命上限、初始牌组、护盾保留上限以及出牌被动触发逻辑。
class Character {
public:
    // 角色唯一编号（1：铁壁战士，2：雾港毒术师）。
    virtual int Id() const = 0;

    // 角色中文名称。
    virtual const char* Name() const = 0;

    // 角色被动能力描述文本。
    virtual const char* PassiveDescription() const = 0;

    // 角色基础最大生命值。
    virtual int MaxHp() const = 0;

    // 回合切换时允许保留的护盾上限，默认不保留（0）。
    virtual int MaxRetainedBlock() const { return 0; }

    // 返回该角色的初始牌组（CardId 列表）。
    virtual std::vector<CardId> StarterDeck() const = 0;

    // 玩家成功打出任意卡牌后的被动触发钩子。
    // 通过 fx 提交额外效果，owner 为出牌玩家，card 与 target 为本次打出的卡牌及目标。
    virtual void OnCardPlayed(IBattleEffects& fx, PlayerId owner,
                              const Card& card, EntityId target) = 0;

    // 根据角色编号创建对应职业实例；未知编号将抛出 std::invalid_argument。
    static std::unique_ptr<Character> Create(int id);

    virtual ~Character() = default;
};
