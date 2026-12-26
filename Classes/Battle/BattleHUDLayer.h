#pragma once

#include "cocos2d.h"
#include "ui/UIButton.h"
#include "Common/BattleSnapshot.h"
#include "Common/GameTypes.h"

#include <vector>      // 动态数组，存储数量不固定的卡牌数据
#include <array>       // 固定长度数组，存储双人模式下的玩家信息
#include <functional>  // 回调函数，实现界面与战斗逻辑的解耦

// 牌堆类型的前置声明
enum class PileType;

/*
 * 战斗信息显示层
 *
 * 继承自 cocos2d::Layer，负责玩家状态、能量球、牌堆数量、
 * 护盾装饰及战斗操作按钮的显示与交互。
 *
 * 通过组合不同的界面组件构建战斗信息栏，使用只读战斗快照
 * 更新界面数据，通过回调函数将玩家操作传递给外部场景，
 * 实现战斗逻辑与界面表现的分离。
 */
class BattleHUDLayer : public cocos2d::Layer
{
public:
    // Cocos2d-x 对象创建宏
    CREATE_FUNC(BattleHUDLayer);

    // 重写父类初始化函数
    bool init() override;

    // 玩家与敌人共用的护盾装饰，坐标原点为血条中心
    // 使用静态成员函数，无需依赖具体的 HUD 实例
    static cocos2d::Node* CreateGuard(
        float width,
        cocos2d::Label*& number);

    static void RefreshGuard(
        cocos2d::Node* root,
        cocos2d::Label* number,
        int block);

    // 根据战斗快照及本地玩家编号刷新界面
    void Refresh(
        const BattleSnapshot& snapshot,
        PlayerId local_player_id);

    // 注册结束回合、返回菜单及重新开始的回调函数
    void SetCallbacks(
        std::function<void()> on_end_turn,
        std::function<void()> on_menu,
        std::function<void()> on_restart);

    // 设置战斗动画播放状态，限制动画期间的界面操作
    void SetAnimationBusy(bool busy);

    // 注册牌堆查看请求的回调函数
    void SetPileCallback(
        std::function<void(PileType)> callback);

    // 牌堆查看面板的打开、状态查询与关闭
    void OpenPile(
        PileType type,
        const std::vector<CardId>& cards);

    bool IsPileOpen() const;

    void ClosePile();

private:
    // 创建顶部状态栏背景及装饰
    void CreateBackground();

    // 创建角色名称及玩家状态标签
    void CreateLabels();

    // 创建战斗操作按钮
    void CreateButtons();

    // 能量球的创建与流光效果管理
    void CreateEnergyOrb();
    void CreateEnergyFlow();
    void UpdateEnergyFlow(int energy);

    // 创建抽牌堆与弃牌堆图标
    void CreatePileIcons();

    // 更新能量数值及显示效果
    void UpdateEnergy(int energy);

    // 根据回合、动画及面板状态更新结束回合按钮
    void UpdateEndTurnButton();

    // 玩家信息采用固定长度数组存储，兼容单人和双人模式
    std::array<cocos2d::Label*, 2> hero_names_{};

    // 缓存角色编号，避免重复获取角色名称
    std::array<int, 2> hero_ids_{ { -1, -1 } };

    // 玩家状态信息标签
    std::array<cocos2d::Label*, 2> player_labels_{};

    // 抽牌堆与弃牌堆的剩余卡牌数量
    cocos2d::Label* draw_label_ = nullptr;
    cocos2d::Label* discard_label_ = nullptr;

    // 能量球父节点、主体及数值标签
    cocos2d::Node* energy_root_ = nullptr;
    cocos2d::DrawNode* energy_orb_ = nullptr;
    cocos2d::Label* energy_label_ = nullptr;

    // 能量球动态效果的绘制节点
    cocos2d::DrawNode* energy_halo_ = nullptr;    // 外围光晕
    cocos2d::DrawNode* energy_outer_ = nullptr;   // 外层流光
    cocos2d::DrawNode* energy_inner_ = nullptr;   // 内层流光
    cocos2d::DrawNode* energy_sparks_ = nullptr;  // 闪烁光点
    cocos2d::DrawNode* energy_wave_ = nullptr;    // 波纹效果

    // 上次显示的能量值，-1 表示尚未初始化
    int last_energy_ = -1;

    // 战斗操作按钮
    cocos2d::ui::Button* end_turn_button_ = nullptr;
    cocos2d::ui::Button* menu_button_ = nullptr;
    cocos2d::ui::Button* restart_button_ = nullptr;

    // 当前是否为本地玩家的行动回合
    bool my_turn_ = false;

    // 当前是否正在播放阻塞操作的战斗动画
    bool animation_busy_ = false;

    // 私有嵌套类，封装牌堆查看面板的具体实现
    class PilePanel;

    // 牌堆查看面板实例
    PilePanel* pile_panel_ = nullptr;

    // 保存打开牌堆面板前的显示层级，关闭时恢复
    int previous_z_ = 0;

    // 牌堆查看请求回调
    std::function<void(PileType)> on_open_pile_;

    // 战斗操作回调，由外部场景注册
    std::function<void()> on_end_turn_;
    std::function<void()> on_menu_;
    std::function<void()> on_restart_;
};