#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"

#include <functional>
#include <string>

// 通用 UI 辅助组件库。
// 统一封装项目字体标签、黄铜风格按钮、轻提示横幅、模态确认弹窗、音效入口及胜利粒子特效。
namespace ui_helper {

// 创建采用项目默认中文字体（缺失时自动回退系统字体）并居中对齐的文本标签。
cocos2d::Label* CreateLabel(const std::string& text, float font_size, const cocos2d::Color4B& color);

// 创建带悬停/按下/禁用状态切换与防穿透判断的黄铜风格九宫格按钮。
cocos2d::ui::Button* CreateButton(const std::string& title, const cocos2d::Size& size,
                                  std::function<void()> on_click);

// 在 parent 所属场景顶层弹出自动淡入淡出的悬浮提示横幅（Toast）；空消息不显示。
// 若相同文案正在显示则复用节点并重置停留时长；存在可见确认弹窗时自动抑制显示。
// is_error 为 true 时采用偏红错误配色与轻微抖动提示。
void ShowToast(cocos2d::Node* parent, const std::string& message, bool is_error = false);

// 弹出拦截底层触摸/鼠标/键盘事件的模态确认弹窗（含“取消”“确认”按钮与 Esc 关闭）。
// body 支持中文语义断行与自动高度扩展；玩家点击“确认”且淡出完成后触发 on_confirm。
// 若发起弹窗的 parent 节点在弹窗关闭前被销毁，回调会自动解绑以防止悬空调用。
void ShowConfirmDialog(cocos2d::Node* parent, const std::string& title,
                       const std::string& body, std::function<void()> on_confirm);

// 播放短音效的统一兼容入口（当前保留空实现以兼容各场景调用，不加载已下线音频资源）。
void PlaySfx(const std::string& path);

// 在指定父节点的 pos 位置播放战斗胜利聚光与粒子绽放特效（播完后自动销毁）。
void SpawnVictoryParticles(cocos2d::Node* parent, const cocos2d::Vec2& pos);

}  // namespace ui_helper
