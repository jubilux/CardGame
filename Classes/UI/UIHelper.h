#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"

#include <functional>
#include <string>

namespace ui_helper {

cocos2d::Label* CreateLabel(const std::string& text, float font_size, const cocos2d::Color4B& color);
cocos2d::ui::Button* CreateButton(const std::string& title, const cocos2d::Size& size,
                                  std::function<void()> on_click);
void ShowToast(cocos2d::Node* parent, const std::string& message, bool is_error = false);
void ShowConfirmDialog(cocos2d::Node* parent, const std::string& title,
                       const std::string& body, std::function<void()> on_confirm);
void PlaySfx(const std::string& path);
void SpawnVictoryParticles(cocos2d::Node* parent, const cocos2d::Vec2& pos);

}  // namespace ui_helper
