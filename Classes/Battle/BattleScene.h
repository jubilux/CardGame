#pragma once

#include "cocos2d.h"               // Cocos2d-x 核心类及基础组件
#include "ui/UIButton.h"           // 按钮组件
#include "Common/BattleSnapshot.h" // 战斗状态快照
#include "Common/GameTypes.h"      // 公共数据类型及枚举
#include "BattleManager.h"         // 战斗核心逻辑管理

#include <vector>      // 动态数组，存储玩家及敌人视图
#include <memory>      // 智能指针，管理共享网络对象
#include <functional>  // 回调函数
#include <string>      // 字符串处理
#include <deque>       // 双端队列，存储待播放的战斗事件

// 使用类的前置声明，减少头文件之间的依赖
class NetworkBattleSync;
class BattleHUDLayer;
class BattleLogPanel;
class HandLayer;
class EnemyView;
class RelicLayer;
class PotionLayer;

/*
 * 战斗场景类
 *
 * 继承自 cocos2d::Scene，负责战斗场景的创建、界面组件管理、
 * 玩家操作响应、战斗动画播放及单人与联机模式下的状态同步。
 *
 * 通过组合方式管理战斗管理器、状态显示层、手牌层、
 * 遗物层、药剂层及敌人视图等组件。
 *
 * 根据战斗快照刷新界面，通过战斗事件队列控制动画播放顺序，
 * 将战斗规则结算与视觉表现分离。
 *
 * 单人模式通过 BattleManager 处理战斗指令，
 * 联机模式通过 NetworkBattleSync 进行操作提交与状态同步。
 */
class BattleScene : public cocos2d::Scene
{
public:
    // 创建联机战斗场景，共享网络同步对象
    static BattleScene* CreateOnline(
        std::shared_ptr<NetworkBattleSync> link);

    // 创建默认战斗场景
    static BattleScene* CreateScene();

    // 根据指定战斗配置创建场景，构成函数重载
    static BattleScene* CreateScene(
        const BattleSetup& setup);

    // 注册单机战斗结束及返回菜单的回调函数
    void SetSoloCallbacks(
        std::function<void(const BattleSnapshot&)> finish,
        std::function<void()> menu);

    // 根据当前战斗快照刷新场景
    void RefreshFromSnapshot();

    // 重写父类逐帧更新函数，处理网络同步及战斗事件播放
    void update(float dt) override;

private:
    /*
     * 玩家战斗视图结构体
     *
     * 作为 BattleScene 的私有嵌套结构体，集中管理单个玩家的
     * 角色立绘、生命条、护盾、状态文字及动画相关数据。
     *
     * 将玩家的界面表现与实际战斗属性分开存储，
     * 便于统一管理单人及双人模式下的角色显示。
     */
    struct PlayerView
    {
        // 玩家编号与角色类型编号
        PlayerId id = 0;
        int character_id = 0;

        // 玩家视图的根节点
        cocos2d::Node* root = nullptr;

        // 角色动作节点，用于控制攻击、受击等动画
        cocos2d::Node* motion_node = nullptr;

        // 角色立绘与地面阴影
        cocos2d::Sprite* portrait = nullptr;
        cocos2d::DrawNode* shadow = nullptr;

        // 护盾装饰节点与护盾数值
        cocos2d::Node* guard = nullptr;
        cocos2d::Label* guard_value = nullptr;

        // 生命条背景、填充区域及边框
        cocos2d::DrawNode* hp_background = nullptr;
        cocos2d::DrawNode* hp_fill = nullptr;
        cocos2d::DrawNode* hp_border = nullptr;

        // 当前生命值及状态效果文字
        cocos2d::Label* hp_label = nullptr;
        cocos2d::Label* status_label = nullptr;

        // 角色初始位置，用于动画结束后恢复站位
        cocos2d::Vec2 home_position;

        // 角色初始缩放比例
        float base_scale = 1.0f;

        // 生命条显示宽度
        float hp_width = 210.0f;

        // 缓存上次显示的生命比例
        float last_hp_ratio = -1.0f;
    };

    // 战斗阶段提示文字
    void ShowPhase(
        const std::string& first,
        const std::string& next = "");

    // 记录是否已显示战斗结果，避免重复触发结算
    bool result_shown_ = false;

    // 根据战斗配置初始化场景
    bool InitWithSetup(const BattleSetup& setup);

    // 场景背景、战斗区域及状态栏的创建
    void CreateBackground();
    bool CreateBattleAreas();
    void CreateHUD();

    // 玩家、敌人及手牌区域的刷新
    void RefreshPlayers();
    void RefreshEnemies();
    void RefreshHand();

    // 药剂使用条件判断及界面刷新
    bool CanUsePotion() const;
    void RefreshPotions();

    // 药剂选择、取消瞄准及使用指令提交
    void SelectPotion(int index, PotionId id);
    void CancelPotionTarget();
    void SubmitPotion(UsePotionCommand cmd);

    // 药剂显示层
    PotionLayer* potion_layer_ = nullptr;

    // 药剂操作面板初始化
    bool InitPotionOverlay();

    // 处理药剂使用与丢弃操作
    void ChoosePotionAction(bool discard);

    // 根据鼠标或触摸位置确定药剂作用目标
    EntityId AimPotionAt(const cocos2d::Vec2& world);

    // 药剂交互覆盖层及操作菜单
    cocos2d::Node* potion_overlay_ = nullptr;
    cocos2d::Node* potion_menu_ = nullptr;

    // 药剂瞄准箭头绘制节点
    cocos2d::DrawNode* potion_aim_ = nullptr;

    // 药剂名称与操作提示
    cocos2d::Label* potion_title_ = nullptr;
    cocos2d::Label* potion_tip_ = nullptr;

    // 药剂瞄准箭头的起始位置
    cocos2d::Vec2 potion_origin_;

    // 药剂瞄准状态及当前触摸点编号
    bool aiming_potion_ = false;
    int potion_touch_ = -1;

    // 暂存待提交的药剂指令，不直接修改玩家库存
    UsePotionCommand pending_potion_{};

    // 指定卡牌的抽牌动画
    void PlayDrawCards(
        const std::vector<CardInstanceId>& ids);

    // 整手卡牌的抽取动画
    void PlayFullHandDraw();

    // 创建玩家视图
    void CreatePlayerView(
        PlayerView& view,
        const PlayerSnapshot& player,
        const cocos2d::Vec2& position);

    // 根据玩家快照更新角色显示状态
    void UpdatePlayerView(
        PlayerView& view,
        const PlayerSnapshot& player);

    // 更新玩家生命条及护盾显示
    void UpdatePlayerHp(
        PlayerView& view,
        const PlayerSnapshot& player);

    // 根据玩家编号查找对应视图
    PlayerView* FindPlayerView(PlayerId id);

    // 战斗操作按钮的响应函数
    void OnEndTurn();
    void OnReturnToMenu();
    void OnRestart();

    // 向战斗逻辑层提交出牌指令
    bool SubmitCard(EntityId target_id);

    // 绑定手牌拖拽事件
    void BindDrag();

    // 处理卡牌拖拽的开始、移动与释放
    bool BeginDrag(CardInstanceId id);

    bool MoveDrag(
        CardInstanceId id,
        const cocos2d::Vec2& world);

    bool DropCard(
        CardInstanceId id,
        const cocos2d::Vec2& world);

    // 重置目标瞄准状态及取消拖拽
    void ResetAim();
    void CancelDrag();

    // 绘制卡牌目标指向箭头
    void DrawArrow(
        cocos2d::Vec2 end,
        const cocos2d::Color4F& color);

    // 重写场景退出函数，处理退出时的清理工作
    void onExit() override;

    // 判断当前行动权限及目标合法性
    bool IsMyTurn() const;
    bool IsValidTarget(EntityId target_id) const;

    // 获取本地玩家及当前选中卡牌的只读快照
    const PlayerSnapshot* GetLocalPlayer() const;
    const CardSnapshot* GetSelectedCard() const;

    // 当前战斗的初始化配置
    BattleSetup setup_;

    // 单机战斗管理器，负责实际战斗逻辑结算
    BattleManager battle_;

    // 共享智能指针，管理联机战斗同步对象
    std::shared_ptr<NetworkBattleSync> link_;

    // 已接收并处理的网络状态版本号
    unsigned seen_revision_ = 0;

    // 网络请求等待状态及累计等待时间
    bool awaiting_ = false;
    float reply_time_ = 0;

    // 处理联机消息及战斗状态同步
    bool PumpOnline(float dt);

    // 当前用于界面显示的战斗快照
    BattleSnapshot snapshot_;

    /*
     * 战斗动画与状态同步
     *
     * 战斗逻辑结算完成后，暂存最终战斗快照。
     * 界面按照事件发生顺序播放动画并更新显示数值，
     * 全部事件处理完成后再同步最终状态。
     */

     // 等待同步的最终战斗快照
    BattleSnapshot pending_snapshot_;

    // 是否存在尚未同步的战斗快照
    bool has_pending_snapshot_ = false;

    // 当前是否正在处理回合结束事件
    bool resolving_turn_ = false;

    // 战斗界面是否已经完成初始化
    bool display_initialized_ = false;

    // 根据战斗事件更新界面中的数值
    void ApplyVisualEvent(
        const BattleEvent& event);

    // 刷新角色、敌人及顶部状态栏
    void RefreshCombatVisuals();

    // 将待同步快照更新为当前显示状态
    void CommitPendingSnapshot();

    // 刷新全部战斗界面组件
    void RefreshAllViews();

    // 使用双端队列按顺序存储待播放的战斗事件
    std::deque<BattleEvent> event_queue_;

    // 当前事件的剩余等待时间
    float event_wait_time_ = 0.0f;

    // 本地玩家编号
    PlayerId local_player_id_ = 1;

    // 当前选中及已经打出的卡牌实例编号
    CardInstanceId selected_card_id_ = 0;
    CardInstanceId played_card_id_ = 0;

    // 卡牌瞄准箭头绘制节点
    cocos2d::DrawNode* aim_ = nullptr;

    // 玩家目标判定区域，用于援护等友方指向卡牌
    std::vector<cocos2d::Rect> player_bounds_;

    // 瞄准箭头的起始位置
    cocos2d::Vec2 arrow_start_;

    // 当前拖拽卡牌的目标类型
    TargetType drag_type_ = TargetType::NoTarget;

    // 卡牌拖拽状态及箭头起点记录标记
    bool dragging_ = false;
    bool have_anchor_ = false;

    // 当前拖拽操作指向的目标编号
    EntityId drag_target_ = 0;

    // 战斗状态显示层、日志面板及手牌层
    BattleHUDLayer* hud_layer_ = nullptr;
    BattleLogPanel* log_panel_ = nullptr;
    HandLayer* hand_layer_ = nullptr;

    // 遗物显示层
    RelicLayer* relic_layer_ = nullptr;

    // 战斗结束后的继续按钮
    cocos2d::ui::Button* continue_button_ = nullptr;

    // 战斗结束及返回菜单的回调函数
    std::function<void(const BattleSnapshot&)> finish_;
    std::function<void()> menu_;

    // 玩家区域与敌人区域的父节点
    cocos2d::Node* player_area_ = nullptr;
    cocos2d::Node* enemy_area_ = nullptr;

    // 战斗数值飘字层
    cocos2d::Node* floating_layer_ = nullptr;

    // 战斗操作提示文字
    cocos2d::Label* hint_label_ = nullptr;

    // 玩家视图集合
    std::vector<PlayerView> player_views_;

    // 敌人视图及其对应的实体编号
    std::vector<EnemyView*> enemy_views_;
    std::vector<EnemyId> enemy_ids_;

    // 胜利特效播放标记，避免重复播放
    bool victory_effect_played_ = false;

    // 接收战斗管理器产生的战斗事件
    void CollectBattleEvents();

    // 逐帧更新战斗事件播放队列
    void UpdateBattleEvents(float dt);

    // 播放单个战斗事件并返回对应的等待时间
    float PlayBattleEvent(
        const BattleEvent& event);

    // 清空待播放的战斗事件
    void ClearBattleEvents();

    // 根据实体编号查找敌人视图
    EnemyView* FindEnemyView(EntityId id);

    // 获取玩家或敌人的动作节点
    cocos2d::Node* GetEntityArt(EntityId id);

    // 攻击突进动画与受击震动动画
    void PlayAttackAnimation(EntityId id);
    void PlayHitAnimation(EntityId id);

    // 判断当前是否仍有战斗事件正在播放
    bool IsPlayingBattleEvents() const;

    // 获取指定实体在战斗场景中的位置
    bool GetEntityPosition(
        EntityId id,
        cocos2d::Vec2& position);

    // 创建伤害、护盾等数值飘字
    void ShowFloatingText(
        EntityId target_id,
        const std::string& text,
        const cocos2d::Color4B& color,
        float font_size = 26.0f);

    // 根据战斗事件播放对应的数值反馈
    void PlayFloatingEffect(
        const BattleEvent& event);

    // 清除所有数值飘字
    void ClearFloatingTexts();

    // 普通攻击与重击的斩击特效
    void PlaySlashEffect(
        EntityId target,
        bool heavy);

    // 命中时产生的火花与碎片特效
    void PlayBurstEffect(
        const cocos2d::Vec2& position,
        const cocos2d::Color4F& color,
        int count,
        float distance);

    // 扩散冲击波特效
    void PlayShockwaveEffect(
        const cocos2d::Vec2& position,
        const cocos2d::Color4F& color,
        float radius,
        float duration);

    // 护盾生成、格挡及破盾特效
    void PlayShieldEffect(
        EntityId target,
        bool broken);

    // 施加中毒及毒素引爆特效
    void PlayPoisonEffect(
        EntityId target,
        bool explode);

    // 首领狂暴特效
    void PlayEnrageEffect(
        EntityId target);
};