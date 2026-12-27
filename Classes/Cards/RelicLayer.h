#pragma once

#include "Common/GameTypes.h"
#include "cocos2d.h"

#include <vector>

// 顶部遗物栏图层。
// 负责按获得顺序横向排列玩家已拥有的遗物图标，并在鼠标悬停时弹出对应效果说明框。
class RelicLayer : public cocos2d::Layer {
public:
    // 按最新遗物编号列表刷新展示；若列表与当前已展示内容一致则跳过重建。
    void Refresh(const std::vector<RelicId>& relic_ids);

private:
    std::vector<RelicId> displayed_;  // 当前已渲染的遗物编号缓存，用于避免重复重建节点
};
