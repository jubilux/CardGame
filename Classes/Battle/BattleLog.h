#pragma once

#include <string>  // 存储战斗日志文本
#include <vector>  // 动态数组，存储日志记录

#include "Common/GameConfig.h"  

/*
 * 战斗日志管理类
 *
 * 负责战斗过程中日志信息的添加、读取与清空。
 * 使用 vector 按事件发生顺序存储日志，最多保留最近 64 条记录，
 * 超出容量限制时自动删除最早的记录。
 *
 * 通过私有成员变量封装日志数据，对外提供只读访问接口，
 * 将日志数据管理与界面显示分离。
 */
class BattleLog
{
public:
    // 添加新的战斗日志
    void Add(std::string event);

    // 每个 << 写入一条独立日志，返回当前对象以支持连续写入。
    BattleLog& operator<<(std::string event);

    // 通过常量引用返回日志列表，避免数据复制及外部修改
    const std::vector<std::string>& View() const;

    // 清空全部日志记录
    void Clear();

private:
    // 按事件发生顺序存储战斗日志
    std::vector<std::string> events_;
};
