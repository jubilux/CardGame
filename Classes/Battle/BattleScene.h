#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"
#include "BattleManager.h"

#include <vector>
#include <functional>
#include <string>
#include <deque>

class BattleHUDLayer;
class BattleLogPanel;
class HandLayer;
class EnemyView;
class RelicLayer;

class BattleScene : public cocos2d::Scene
{
public:
    static BattleScene* CreateScene();
    static BattleScene* CreateScene(const BattleSetup& setup);

    void SetSoloCallbacks(
        std::function<void(const BattleSnapshot&)> finish,
        std::function<void()> menu);

    void RefreshFromSnapshot();
    void update(float dt) override;

private:
    // 单个玩家的界面节点
    struct PlayerView
    {
        PlayerId id = 0;

        int character_id = 0;

        std::string character_name;

        // 玩家整体节点
        cocos2d::Node* root = nullptr;

        // 背景面板
        cocos2d::LayerColor* panel = nullptr;

        // 面板边框
        cocos2d::DrawNode* border = nullptr;

        // 玩家姓名
        cocos2d::Label* name_label = nullptr;

        // 血条背景
        cocos2d::DrawNode* hp_background = nullptr;

        // 血条前景
        cocos2d::DrawNode* hp_fill = nullptr;

        // 生命值文字
        cocos2d::Label* hp_label = nullptr;

        // 护盾、中毒、能量文字
        cocos2d::Label* status_label = nullptr;

        // 上一次生命比例
        float last_hp_ratio = -1.0f;
    };
    bool InitWithSetup(const BattleSetup& setup);

    void CreateBackground();
    bool CreateBattleAreas();
    void CreateHUD();

    void RefreshPlayers();
    void RefreshEnemies();
    void RefreshHand();

    void CreatePlayerView(
        PlayerView& view,
        const PlayerSnapshot& player,
        const cocos2d::Vec2& position);

    void UpdatePlayerView(
        PlayerView& view,
        const PlayerSnapshot& player);

    void UpdatePlayerHp(
        PlayerView& view,
        const PlayerSnapshot& player);

    PlayerView* FindPlayerView(PlayerId id);

    void OnEndTurn();
    void OnReturnToMenu();
    void OnRestart();

    bool SubmitCard(EntityId target_id);

    void BindDrag();
    bool BeginDrag(CardInstanceId id);
    bool MoveDrag(CardInstanceId id, const cocos2d::Vec2& world);
    bool DropCard(CardInstanceId id, const cocos2d::Vec2& world);

    void ResetAim();
    void CancelDrag();

    void DrawArrow(
        cocos2d::Vec2 end,
        const cocos2d::Color4F& color);

    void onExit() override;

    bool IsMyTurn() const;
    bool IsValidTarget(EntityId target_id) const;

    const PlayerSnapshot* GetLocalPlayer() const;
    const CardSnapshot* GetSelectedCard() const;

    BattleSetup setup_;
    BattleManager battle_;
    BattleSnapshot snapshot_;

    // 等待播放的战斗事件
    std::deque<BattleEvent> event_queue_;

    // 当前事件剩余等待时间
    float event_wait_time_ = 0.0f;

    PlayerId local_player_id_ = 1;
    CardInstanceId selected_card_id_ = 0;
    CardInstanceId played_card_id_ = 0;

    cocos2d::DrawNode* aim_ = nullptr;
    std::vector<cocos2d::Rect> player_bounds_;

    cocos2d::Vec2 arrow_start_;

    TargetType drag_type_ = TargetType::NoTarget;

    bool dragging_ = false;
    bool have_anchor_ = false;

    EntityId drag_target_ = 0;

    BattleHUDLayer* hud_layer_ = nullptr;
    BattleLogPanel* log_panel_ = nullptr;
    HandLayer* hand_layer_ = nullptr;

    RelicLayer* relic_layer_ = nullptr;
    cocos2d::ui::Button* continue_button_ = nullptr;

    std::function<void(const BattleSnapshot&)> finish_;
    std::function<void()> menu_;

    cocos2d::Node* player_area_ = nullptr;
    cocos2d::Node* enemy_area_ = nullptr;

    cocos2d::Label* hint_label_ = nullptr;

    std::vector<PlayerView> player_views_;

    std::vector<EnemyView*> enemy_views_;
    std::vector<EnemyId> enemy_ids_;

    bool victory_effect_played_ = false;
    // 接收战斗核心产生的事件
    void CollectBattleEvents();

    // 更新事件播放队列
    void UpdateBattleEvents(float dt);

    // 处理单个战斗事件
    float PlayBattleEvent(
        const BattleEvent& event);

    // 清空事件播放队列
    void ClearBattleEvents();
};