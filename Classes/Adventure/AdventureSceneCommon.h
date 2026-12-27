#pragma once

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

#include "UI/UIHelper.h"
#include "cocos2d.h"

namespace adventure_ui {

// 统一的场景等比铺满背景 + 降级纯色底 + 暗色遮罩，避免各冒险界面重复编写缩放逻辑。
inline void AddCoverBackground(
    cocos2d::Scene* scene, const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin, const std::string& image_path,
    const cocos2d::Color4B& fallback_color, const cocos2d::Color4B& mask_color,
    const cocos2d::Color3B& sprite_tint = cocos2d::Color3B::WHITE) {
  auto* fallback = cocos2d::LayerColor::create(
      fallback_color, visible_size.width, visible_size.height);
  fallback->setPosition(origin);
  scene->addChild(fallback, -20);

  if (!image_path.empty() &&
      cocos2d::FileUtils::getInstance()->isFileExist(image_path)) {
    if (auto* bg = cocos2d::Sprite::create(image_path)) {
      const auto size = bg->getContentSize();
      if (size.width > 0.0f && size.height > 0.0f) {
        const float scale = std::max(visible_size.width / size.width,
                                     visible_size.height / size.height);
        bg->setScale(scale);
        bg->setPosition(origin + cocos2d::Vec2(visible_size.width * 0.5f,
                                               visible_size.height * 0.5f));
        bg->setColor(sprite_tint);
        scene->addChild(bg, -15);
      }
    }
  }

  auto* mask = cocos2d::LayerColor::create(mask_color, visible_size.width,
                                           visible_size.height);
  mask->setPosition(origin);
  scene->addChild(mask, -10);
}

// 绘制统一风格的八角切角面板（用于营地、药水奖励与结算界面）。
inline void DrawChamferedPanel(cocos2d::DrawNode* draw, float half_w,
                               float half_h, float cut,
                               const cocos2d::Color4F& fill,
                               const cocos2d::Color4F& border,
                               bool fill_panel = true) {
  const cocos2d::Vec2 points[8] = {
      {-half_w + cut, half_h},  {half_w - cut, half_h},
      {half_w, half_h - cut},   {half_w, -half_h + cut},
      {half_w - cut, -half_h},  {-half_w + cut, -half_h},
      {-half_w, -half_h + cut}, {-half_w, half_h - cut},
  };
  if (fill_panel) {
    draw->drawSolidPoly(points, 8, fill);
  }
  draw->drawPoly(points, 8, true, border);
}

// 右上角统一的「返回菜单」带二次确认按钮。
inline cocos2d::ui::Button* CreateReturnMenuButton(
    cocos2d::Scene* scene, const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin, const std::string& confirm_body,
    std::function<void()> on_confirm, int z_order = 10) {
  auto* btn = ui_helper::CreateButton(
      "返回菜单", cocos2d::Size(136.0f, 44.0f),
      [scene, confirm_body, cb = std::move(on_confirm)]() {
        ui_helper::ShowConfirmDialog(scene, "返回主菜单", confirm_body,
                                     [cb]() {
                                       if (cb) {
                                         cb();
                                       }
                                     });
      });
  btn->setPosition(origin + cocos2d::Vec2(visible_size.width - 92.0f,
                                          visible_size.height - 42.0f));
  scene->addChild(btn, z_order);
  return btn;
}

}  // namespace adventure_ui
