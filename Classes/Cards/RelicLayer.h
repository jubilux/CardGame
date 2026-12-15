#pragma once

#include "Common/GameTypes.h"
#include "cocos2d.h"

#include <vector>

class RelicLayer : public cocos2d::Layer {
public:
    void Refresh(const std::vector<RelicId>& relic_ids);

private:
    std::vector<RelicId> displayed_;
};
