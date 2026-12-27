#pragma once

#include "cocos2d.h"

class GameSession;

// 单人模式的角色选择场景。
// 展示可选职业立绘、基础属性与被动说明，支持预览初始卡组，并通过 GameSession 发起开局或返回主菜单。
class CharacterSelectScene : public cocos2d::Scene {
public:
    // 创建角色选择场景并绑定会话对象；若 session 为空或资源加载失败则返回 nullptr。
    static CharacterSelectScene* CreateScene(GameSession* session);
};
