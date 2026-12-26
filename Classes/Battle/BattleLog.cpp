#include "Battle/BattleLog.h"
#include <utility>  // 提供 std::move，支持移动语义

// 添加战斗日志
void BattleLog::Add(std::string event)
{
    // 日志数量达到上限时，删除最早的记录
    if (events_.size() == config::kMaxLogLines)
    {
        events_.erase(events_.begin());
    }

    // 使用移动语义将新日志添加至容器末尾，减少字符串复制
    events_.push_back(std::move(event));
}

// 通过常量引用提供只读访问，避免复制整个日志容器
const std::vector<std::string>& BattleLog::View() const
{
    return events_;
}

// 清空全部战斗日志
void BattleLog::Clear()
{
    events_.clear();
}