#include "Battle/BattleLog.h"
#include <utility>  // 提供 std::move，支持移动语义

// 添加战斗日志
void BattleLog::Add(std::string event)
{
    // 先追加再淘汰旧记录，避免追加失败时丢失原有日志。
    events_.push_back(std::move(event));
    if (events_.size() > config::kMaxLogLines)
    {
        events_.erase(events_.begin());
    }
}

BattleLog& BattleLog::operator<<(std::string event)
{
    Add(std::move(event));
    return *this;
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
