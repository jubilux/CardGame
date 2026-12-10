#include "Battle/BattleLog.h"
#include <utility>

void BattleLog::Add(std::string event) {
    if (events_.size() == config::kMaxLogLines) {
        events_.erase(events_.begin());
    }
    events_.push_back(std::move(event));
}

const std::vector<std::string>& BattleLog::View() const {
    return events_;
}

void BattleLog::Clear() {
    events_.clear();
}