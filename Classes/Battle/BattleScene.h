#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"

#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"

#include <string>
#include <vector>

class GameSession;

class BattleHUDLayer;

class BattleLogPanel;

class HandLayer;

class RelicLayer;

class EnemyView;

class BattleScene : public cocos2d::Scene
{
public:
    static BattleScene* CreateScene(
        GameSession* session);

    void RefreshFromSnapshot();

    void update(float dt) override;

private:
    bool InitWithSession(GameSession* session);

    void CreateBackground();

    bool CreateBattleAreas();

    void CreateHUD();

    void RefreshPlayers();

    void RefreshEnemies();

    void RefreshHand();

    void OnCardClicked(CardInstanceId instance_id);

    void OnTargetClicked(EntityId target_id);

    void OnEndTurn();

    void OnReturnToMenu();

    void OnRestart();

    void CancelSelection();

    bool SubmitCard(EntityId target_id);
    void BindDrag();
    bool BeginDrag(CardInstanceId id);
    bool MoveDrag(CardInstanceId id, const cocos2d::Vec2& world);
    bool DropCard(CardInstanceId id, const cocos2d::Vec2& world);
    void ResetAim();
    void CancelDrag();
    void DrawArrow(cocos2d::Vec2 end, const cocos2d::Color4F& color);
    void ResolvePending(const BattleSnapshot& next);
    void onExit() override;

    cocos2d::DrawNode* aim_ = nullptr;
    std::vector<cocos2d::Rect> player_bounds_;
    cocos2d::Vec2 arrow_start_;
    TargetType drag_type_ = TargetType::NoTarget;
    bool dragging_ = false;
    bool have_anchor_ = false;
    EntityId drag_target_ = 0;
    CardInstanceId pending_ = 0;
    float pending_time_ = 0;
    bool refresh_due_ = false;
    std::string notice_before_play_;

    bool IsMyTurn() const;

    bool IsValidTarget(EntityId target_id) const;

    const PlayerSnapshot* GetLocalPlayer() const;

    const CardSnapshot* GetSelectedCard() const;

    GameSession* session_ = nullptr;

    BattleSnapshot snapshot_;

    PlayerId local_player_id_ = 1;

    CardInstanceId selected_card_id_ = 0;

    BattleHUDLayer* hud_layer_ = nullptr;

    BattleLogPanel* log_panel_ = nullptr;

    HandLayer* hand_layer_ = nullptr;

    RelicLayer* relic_layer_ = nullptr;

    cocos2d::Node* player_area_ = nullptr;

    cocos2d::Node* enemy_area_ = nullptr;

    cocos2d::Label* hint_label_ = nullptr;

    cocos2d::ui::Button* cancel_button_ = nullptr;

    std::vector<EnemyView*> enemy_views_;

    std::vector<EnemyId> enemy_ids_;

    std::string last_notice_;

    bool victory_effect_played_ = false;

    float refresh_timer_ = 0.0f;
};
