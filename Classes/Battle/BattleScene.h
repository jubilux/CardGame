#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"
#include "BattleManager.h"

#include <vector>
#include <memory>
class NetworkBattleSync;
#include <functional>
#include <string>
#include <deque>

class BattleHUDLayer;
class BattleLogPanel;
class HandLayer;
class EnemyView;
class RelicLayer;
class PotionLayer;

class BattleScene : public cocos2d::Scene
{
public:
    static BattleScene* CreateOnline(std::shared_ptr<NetworkBattleSync> link);
    static BattleScene* CreateScene();
    static BattleScene* CreateScene(const BattleSetup& setup);

    void SetSoloCallbacks(
        std::function<void(const BattleSnapshot&)> finish,
        std::function<void()> menu);

    void RefreshFromSnapshot();
    void update(float dt) override;

private:
    // 单个玩家的界面节点
    // 单个玩家的战斗视图
    struct PlayerView
    {
        PlayerId id = 0;

        int character_id = 0;



        // 玩家整体节点
        cocos2d::Node* root = nullptr;

        // 玩家立绘动作节点
        cocos2d::Node* motion_node = nullptr;
        // 角色立绘
        cocos2d::Sprite* portrait = nullptr;

        // 角色地面阴影
        cocos2d::DrawNode* shadow = nullptr;

        cocos2d::Node* guard = nullptr;
        cocos2d::Label* guard_value = nullptr;

        // 血条背景
        cocos2d::DrawNode* hp_background = nullptr;

        // 血条前景
        cocos2d::DrawNode* hp_fill = nullptr;

        // 血条边框
        cocos2d::DrawNode* hp_border = nullptr;

        // 生命值文字
        cocos2d::Label* hp_label = nullptr;

        // 状态文字
        cocos2d::Label* status_label = nullptr;

        // 角色原始位置
        cocos2d::Vec2 home_position;

        // 角色原始缩放比例
        float base_scale = 1.0f;

        // 血条宽度
        float hp_width = 210.0f;

        // 上一次生命比例
        float last_hp_ratio = -1.0f;
    };

    void ShowPhase(const std::string& first, const std::string& next = "");
    bool result_shown_ = false;
    bool InitWithSetup(const BattleSetup& setup);

    void CreateBackground();
    bool CreateBattleAreas();
    void CreateHUD();

    void RefreshPlayers();
    void RefreshEnemies();
    void RefreshHand();

    bool CanUsePotion() const;
    void RefreshPotions();
    void SelectPotion(int index, PotionId id);
    void CancelPotionTarget();
    void SubmitPotion(UsePotionCommand cmd);
    PotionLayer* potion_layer_ = nullptr;
    bool InitPotionOverlay();
    void ChoosePotionAction(bool discard);
    EntityId AimPotionAt(const cocos2d::Vec2& world);
    cocos2d::Node* potion_overlay_ = nullptr;
    cocos2d::Node* potion_menu_ = nullptr;
    cocos2d::DrawNode* potion_aim_ = nullptr;
    cocos2d::Label* potion_title_ = nullptr;
    cocos2d::Label* potion_tip_ = nullptr;
    cocos2d::Vec2 potion_origin_;
    bool aiming_potion_ = false;
    int potion_touch_ = -1;
    // 只记录选敌意图，不持有可写库存。-1 表示没有待选目标。
    UsePotionCommand pending_potion_{};

    // 播放指定手牌的抽牌动画
    void PlayDrawCards(
        const std::vector<CardInstanceId>& ids);

    // 播放整手抽牌动画
    void PlayFullHandDraw();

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
    std::shared_ptr<NetworkBattleSync> link_;
    unsigned seen_revision_ = 0;
    bool awaiting_ = false;
    float reply_time_ = 0;
    bool PumpOnline(float dt);
    BattleSnapshot snapshot_;

    // =====================================
// 战斗动画与数值同步
// =====================================

// 战斗核心计算完成后的最终快照
    BattleSnapshot pending_snapshot_;

    // 是否存在等待同步的快照
    bool has_pending_snapshot_ = false;

    // 当前是否正在播放结束回合事件
    bool resolving_turn_ = false;

    // 是否已经初始化过战斗界面
    bool display_initialized_ = false;

    // 根据战斗事件更新显示中的数值
    void ApplyVisualEvent(
        const BattleEvent& event);

    // 刷新角色、敌人和顶部状态栏
    void RefreshCombatVisuals();

    // 完成快照同步
    void CommitPendingSnapshot();

    // 刷新完整界面
    void RefreshAllViews();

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
    // 战斗数值飘字层
    cocos2d::Node* floating_layer_ = nullptr;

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
    // 查找敌人视图
    EnemyView* FindEnemyView(EntityId id);

    // 获取角色或敌人的动作节点
    cocos2d::Node* GetEntityArt(EntityId id);

    // 攻击突进动画
    void PlayAttackAnimation(EntityId id);

    // 受击震动动画
    void PlayHitAnimation(EntityId id);

    // 当前是否正在播放战斗事件
    bool IsPlayingBattleEvents() const;
    // 获取玩家或敌人在战斗场景中的位置
    bool GetEntityPosition(
        EntityId id,
        cocos2d::Vec2& position);

    // 创建数值飘字
    void ShowFloatingText(
        EntityId target_id,
        const std::string& text,
        const cocos2d::Color4B& color,
        float font_size = 26.0f);

    // 根据战斗事件播放数值反馈
    void PlayFloatingEffect(
        const BattleEvent& event);

    // 清除所有飘字
    void ClearFloatingTexts();
    // =====================================
// 战斗视觉特效
// =====================================

// 攻击斩击
    void PlaySlashEffect(
        EntityId target,
        bool heavy);

    // 命中火花与碎片
    void PlayBurstEffect(
        const cocos2d::Vec2& position,
        const cocos2d::Color4F& color,
        int count,
        float distance);

    // 扩散冲击波
    void PlayShockwaveEffect(
        const cocos2d::Vec2& position,
        const cocos2d::Color4F& color,
        float radius,
        float duration);

    // 护盾生成及格挡
    void PlayShieldEffect(
        EntityId target,
        bool broken);

    // 中毒效果
    void PlayPoisonEffect(
        EntityId target,
        bool explode);

    // Boss 狂暴效果
    void PlayEnrageEffect(
        EntityId target);
};
