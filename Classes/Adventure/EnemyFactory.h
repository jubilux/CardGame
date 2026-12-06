#pragma once

#include <memory>

#include "Adventure/Enemy.h"

namespace enemy_factory {

// 根据敌人种类编号创建对应策略对象；未知编号返回 nullptr。
std::unique_ptr<Enemy> Create(int kind);

// 判断敌人种类编号是否已注册。
bool Exists(int kind);

// 返回当前已注册的最大敌人种类编号，供网络解码与配置校验使用。
int MaxEnemyKind();

}  // namespace enemy_factory
