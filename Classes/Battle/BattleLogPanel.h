#pragma once

#include "cocos2d.h"         // Cocos2d-x 核心类及基础组件
#include "ui/UIButton.h"     // 按钮组件
#include "ui/UIScrollView.h" // 滚动视图组件

#include <string>  // 日志文本处理
#include <vector>  // 动态数组，缓存日志记录

/*
 * 战斗日志显示面板
 *
 * 继承自 cocos2d::Node，负责战斗日志的显示、滚动浏览、
 * 展开与收起，并根据日志内容设置不同的文字颜色。
 *
 * 通过组合背景图层、按钮和滚动视图构建日志面板，
 * 使用本地缓存判断日志内容是否发生变化，减少不必要的界面刷新。
 * 日志数据由外部传入，实现日志管理与界面显示的分离。
 */
class BattleLogPanel : public cocos2d::Node
{
public:
    // 自动生成静态 create() 函数
    CREATE_FUNC(BattleLogPanel);

    // 重写父类初始化函数
    bool init() override;

    // 通过常量引用接收日志列表并刷新显示内容
    void Refresh(
        const std::vector<std::string>& lines);

    // 切换日志面板的展开与收起状态
    void ToggleCollapsed();

private:
    // 面板折叠状态，默认收起
    bool collapsed_ = true;

    // 日志面板背景图层
    cocos2d::LayerColor* background_ = nullptr;

    // 控制面板展开与收起的按钮
    cocos2d::ui::Button* toggle_button_ = nullptr;

    // 支持上下滚动浏览日志的视图
    cocos2d::ui::ScrollView* scroll_view_ = nullptr;

    // 缓存上次显示的日志内容，避免重复创建文字节点
    std::vector<std::string> cached_lines_;
};