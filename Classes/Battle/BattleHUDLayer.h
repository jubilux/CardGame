#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"

#include <vector>
#include <array>
#include <functional>

enum class PileType;

class BattleHUDLayer : public cocos2d::Layer
{
public:
    CREATE_FUNC(BattleHUDLayer);

    bool init() override;

    // 血条护盾装饰，玩家和敌人共用。坐标原点为血条中心。
    static cocos2d::Node* CreateGuard(float width, cocos2d::Label*& number);
    static void RefreshGuard(cocos2d::Node* root, cocos2d::Label* number, int block);

    // 根据战斗快照刷新界面
    void Refresh(
        const BattleSnapshot& snapshot,
        PlayerId local_player_id);

    // 注册按钮回调
    void SetCallbacks(
        std::function<void()> on_end_turn,
        std::function<void()> on_menu,
        std::function<void()> on_restart);

    // 设置战斗动画播放状态
    void SetAnimationBusy(bool busy);
    void SetPileCallback(std::function<void(PileType)> callback);
    void OpenPile(PileType type, const std::vector<CardId>& cards);
    bool IsPileOpen() const;
    void ClosePile();

private:
    // 创建顶部背景
    void CreateBackground();

    // 创建状态文字
    void CreateLabels();

    // 创建操作按钮
    void CreateButtons();

    // 创建能量球
    void CreateEnergyOrb();
    void CreateEnergyFlow();
    void UpdateEnergyFlow(int energy);

    // 创建抽牌堆和弃牌堆
    void CreatePileIcons();

    // 刷新能量球
    void UpdateEnergy(int energy);

    // 更新结束回合按钮
    void UpdateEndTurnButton();

    std::array<cocos2d::Label*, 2> hero_names_{};
    std::array<int, 2> hero_ids_{ { -1, -1 } };

    // 玩家状态
    std::array<cocos2d::Label*, 2> player_labels_{};

    // 抽牌堆、弃牌堆
    cocos2d::Label* draw_label_ = nullptr;
    cocos2d::Label* discard_label_ = nullptr;

    // 能量球
    cocos2d::Node* energy_root_ = nullptr;
    cocos2d::DrawNode* energy_orb_ = nullptr;
    cocos2d::Label* energy_label_ = nullptr;

    cocos2d::DrawNode* energy_halo_ = nullptr;
    cocos2d::DrawNode* energy_outer_ = nullptr;
    cocos2d::DrawNode* energy_inner_ = nullptr;
    cocos2d::DrawNode* energy_sparks_ = nullptr;
    cocos2d::DrawNode* energy_wave_ = nullptr;
    int last_energy_ = -1;

    // 操作按钮
    cocos2d::ui::Button* end_turn_button_ = nullptr;
    cocos2d::ui::Button* menu_button_ = nullptr;
    cocos2d::ui::Button* restart_button_ = nullptr;

    // 按钮状态
    bool my_turn_ = false;
    bool animation_busy_ = false;
    class PilePanel;
    PilePanel* pile_panel_ = nullptr;
    int previous_z_ = 0;
    std::function<void(PileType)> on_open_pile_;

    // 回调函数
    std::function<void()> on_end_turn_;
    std::function<void()> on_menu_;
    std::function<void()> on_restart_;
};
