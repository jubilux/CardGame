#pragma once

// 引入公共数据类型，包括实体编号和玩家编号
#include "Common/GameTypes.h"

/*
 * 战斗效果接口类
 * 统一定义伤害、护盾、中毒、抽牌和能量等战斗操作。
 *
 * 采用抽象类设计，通过纯虚函数规定派生类必须实现的接口，
 * 具体的战斗效果由 BattleManager 继承并实现。
 *
 * 卡牌等模块只需要依赖该接口，无需了解战斗管理器的内部实现，
 * 降低模块之间的耦合度，便于后续功能扩展和维护。
 */
class IBattleEffects
{
public:
    // 伤害相关接口
    virtual void DealDamage(EntityId target, int amount, EntityId source) = 0;
    virtual void DealDamageAllEnemies(int amount, EntityId source) = 0;
    virtual void DealDamageAllPlayers(int amount, EntityId source) = 0;

    // 护盾相关接口
    virtual void GainBlock(EntityId target, int amount) = 0;

    // 中毒状态相关接口
    virtual void ApplyPoison(EntityId target, int stacks) = 0;
    virtual int GetPoison(EntityId target) const = 0;
    virtual void ConsumePoison(EntityId target, int stacks) = 0;

    // 战斗属性及存活状态查询接口
    virtual int GetBlock(EntityId target) const = 0;
    virtual bool IsAlive(EntityId target) const = 0;

    // 抽牌与能量相关接口
    virtual void DrawCards(PlayerId owner, int count) = 0;
    virtual void GainEnergy(PlayerId owner, int amount) = 0;

    // 虚析构函数，保证通过基类指针删除派生类对象时正确析构
    virtual ~IBattleEffects() = default;
};