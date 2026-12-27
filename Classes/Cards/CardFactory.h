#pragma once

#include "Card.h"

// 卡牌工厂与原型目录查询接口。
// 内部维护全量卡牌原型表，按 CardId 克隆出独立的卡牌实例。
namespace card_factory {

// 根据卡牌编号创建对应卡牌实例；若 id 不存在则抛出 std::invalid_argument。
std::unique_ptr<Card> Create(CardId id);

// 检查指定卡牌编号是否已注册。
bool Exists(CardId id);

// 返回当前已注册卡牌中的最大编号。
CardId MaxCardId();

// 返回所有已注册卡牌的静态配置列表，供 UI、图鉴与奖励生成只读查询。
const std::vector<CardInfo>& AllSpecs();

}  // namespace card_factory
