#pragma once

#include <functional>

#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"
#include "cocos2d.h"
#include "ui/CocosGUI.h"

// 敌人头顶下一步行动意图预告视图（独立 Node，支持首领回合内变招即时刷新）。
class IntentView : public cocos2d::Node 
{
public:
  static IntentView* Create();

  bool init() override;
  void Refresh(const IntentSnapshot& intent, bool enraged);

private:
    // 意图背景及图标
    cocos2d::DrawNode* badge_draw_ = nullptr;

    // 行动意图文字
    cocos2d::Label* intent_label_ = nullptr;

    // 行动目标
    cocos2d::Label* target_label_ = nullptr;
};

// 战斗界面中的单个敌人视图组件：
// 展示敌人名称/立绘（缺图时程序绘制占位徽章）、血条、护盾、中毒层数、
// 狂暴标记、头顶意图预告，以及选牌后作为合法目标的发光高亮与点击回调。
class EnemyView : public cocos2d::Node 
{
public:
  static EnemyView* Create(const EnemySnapshot& enemy, bool targetable,
                           std::function<void(EnemyId)> on_target_click);

  bool InitWithSnapshot(const EnemySnapshot& enemy, bool targetable,
                        std::function<void(EnemyId)> on_target_click);

  // 根据最新战斗快照局部刷新视觉表现与目标可选状态（不触发 AI 重算）。
  void Refresh(const EnemySnapshot& enemy, bool targetable);

  EnemyId GetEnemyId() const { return enemy_id_; }

  // 获取敌人立绘动作节点
  cocos2d::Node* GetArtNode() const
  {
      return motion_node_;
  }

  // 播放死亡动画
  void PlayDeathAnimation();

private:
  void RebuildVisuals(const EnemySnapshot& enemy, bool targetable);

  EnemyId enemy_id_ = 0;
  std::function<void(EnemyId)> on_target_click_;

  cocos2d::DrawNode* card_draw_ = nullptr;
  cocos2d::DrawNode* hp_draw_ = nullptr;
  cocos2d::Node* art_container_ = nullptr;
  // 独立动作节点，避免攻击动画与呼吸动画冲突
  cocos2d::Node* motion_node_ = nullptr;

  // 是否正在播放死亡动画
  bool dying_ = false;
  cocos2d::Label* name_label_ = nullptr;
  cocos2d::Label* enrage_label_ = nullptr;
  cocos2d::Label* hp_label_ = nullptr;
  // 状态图标容器
  cocos2d::Node* status_root_ = nullptr;

  // 护盾状态
  cocos2d::Node* block_root_ = nullptr;
  cocos2d::Label* block_label_ = nullptr;

  // 中毒状态
  cocos2d::Node* poison_root_ = nullptr;
  cocos2d::Label* poison_label_ = nullptr;

  // 创建状态图标
  void CreateStatusIcons();

  // 刷新护盾及中毒状态
  void UpdateStatusIcons(
      const EnemySnapshot& enemy);
  cocos2d::Label* target_hint_label_ = nullptr;
  cocos2d::ui::Button* hit_button_ = nullptr;
  IntentView* intent_view_ = nullptr;
};
