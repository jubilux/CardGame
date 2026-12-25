#include "Adventure/MapScene.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "Adventure/AdventureManager.h"
#include "Adventure/EnemyFactory.h"
#include "Cards/Character.h"
#include "UI/UIHelper.h"
#include "ui/CocosGUI.h"

USING_NS_CC;

namespace {

constexpr float kHeaderHeight = 76.0f;
constexpr int kOpenPulseTag = 401;
constexpr const char* kNodeClickSfxPath = "ui/button/click.ogg";

// 地图短提示和挑战确认框都读取即将传入战斗的阵容。
struct ElitePreview {
    std::string name;
    std::string hint;
    std::string rules;
};

ElitePreview PreviewElite(const MapNode& node)
{
    std::ostringstream rules;
    const int kind = node.enemy_kinds.empty() ? 0 : node.enemy_kinds.front();
    const auto name = enemy_factory::DisplayName(kind);
    if (kind == MirrorKnightEnemy::kKind)
    {
        rules << "偶数轮获得 " << MirrorKnightEnemy::kShell
              << " 点镜甲，每次击中护盾反伤 " << MirrorKnightEnemy::kReflect
              << " 点。\n击破护盾可取消 " << MirrorKnightEnemy::kCounter
              << " 点反击。毒伤不触发反伤。";
        return {name, "破盾止反击", rules.str()};
    }
    if (kind == TidePriestEnemy::kKind)
    {
        rules << "每 " << TidePriestEnemy::kPeriod << " 轮献祭幼体。两只造成 "
              << TidePriestEnemy::kDouble << " 点，一只 " << TidePriestEnemy::kSingle
              << " 点。\n清空幼体可阻止献祭。先杀祭司，幼体仍会攻击。";
        return {name, "阻止献祭", rules.str()};
    }
    if (kind != LurkerEnemy::kKind) {
        return {name, "精英战", "请留意敌人的行动意图。"};
    }
    rules << "偶数轮重击 " << LurkerEnemy::kCrush
          << " 点，当轮直伤达 " << LurkerEnemy::kBreakDamage
          << " 点可打断。\n护盾吸收与回合毒伤不计。";
    return {name, "打断重击", rules.str()};
}

// 起点：航海指南针
// =========================================

void DrawStartSymbol(
    DrawNode* draw,
    const Color4F& color)
{
    draw->drawCircle(
        Vec2::ZERO,
        14,
        0,
        48,
        false,
        color);

    draw->drawCircle(
        Vec2::ZERO,
        17,
        0,
        48,
        false,
        Color4F(
            color.r,
            color.g,
            color.b,
            0.55f));

    // 指南针上半部分
    draw->drawTriangle(
        Vec2(7, 18),
        Vec2(-5, -2),
        Vec2(5, 2),
        color);

    // 指南针下半部分
    draw->drawTriangle(
        Vec2(-7, -18),
        Vec2(-5, -2),
        Vec2(5, 2),
        Color4F(
            color.r * 0.6f,
            color.g * 0.6f,
            color.b * 0.6f,
            1.0f));

    draw->drawSolidCircle(
        Vec2::ZERO,
        3,
        0,
        20,
        Color4F::WHITE);
}

// =========================================
// 普通战斗：怪物面具
// =========================================

void DrawBattleSymbol(
    DrawNode* draw,
    const Color4F& color)
{
    // 面具主体
    Vec2 face[] =
    {
        Vec2(-15, 10),
        Vec2(-8, 15),
        Vec2(8, 15),
        Vec2(15, 10),
        Vec2(13, -6),
        Vec2(0, -17),
        Vec2(-13, -6)
    };

    draw->drawSolidPoly(
        face,
        7,
        color);

    // 两侧尖角
    draw->drawTriangle(
        Vec2(-15, 5),
        Vec2(-19, 19),
        Vec2(-5, 10),
        color);

    draw->drawTriangle(
        Vec2(15, 5),
        Vec2(19, 19),
        Vec2(5, 10),
        color);

    const Color4F dark(
        0.04f, 0.06f, 0.09f, 1.0f);

    // 眼睛
    draw->drawTriangle(
        Vec2(-11, 6),
        Vec2(-2, 1),
        Vec2(-8, -3),
        dark);

    draw->drawTriangle(
        Vec2(11, 6),
        Vec2(2, 1),
        Vec2(8, -3),
        dark);

    // 面具下方
    draw->drawTriangle(
        Vec2(0, -2),
        Vec2(-3, -9),
        Vec2(3, -9),
        dark);
}

// =========================================
// 营地：篝火
// =========================================

void DrawCampSymbol(
    DrawNode* draw,
    const Color4F& color)
{
    // 底部木柴
    draw->drawSegment(
        Vec2(-16, -15),
        Vec2(16, -9),
        2.5f,
        color);

    draw->drawSegment(
        Vec2(-16, -9),
        Vec2(16, -15),
        2.5f,
        color);

    // 外层火焰
    draw->drawTriangle(
        Vec2(0, 21),
        Vec2(-12, -5),
        Vec2(10, -5),
        color);

    draw->drawSolidCircle(
        Vec2(0, -2),
        11,
        0,
        32,
        color);

    // 侧面火焰
    draw->drawTriangle(
        Vec2(14, 12),
        Vec2(3, 0),
        Vec2(10, -5),
        color);

    // 内层火焰
    draw->drawTriangle(
        Vec2(1, 10),
        Vec2(-6, -6),
        Vec2(6, -6),
        Color4F(1.0f, 0.89f, 0.50f, 1.0f));
}

// =========================================
// Boss：断钟尖塔
// =========================================

void DrawBossSymbol(
    DrawNode* draw,
    const Color4F& color)
{
    // 塔身
    draw->drawSolidRect(
        Vec2(-13, -18),
        Vec2(13, 10),
        color);

    // 尖塔顶部
    draw->drawTriangle(
        Vec2(0, 26),
        Vec2(-18, 9),
        Vec2(18, 9),
        color);

    // 两侧塔楼
    draw->drawSolidRect(
        Vec2(-21, -18),
        Vec2(-13, 2),
        color);

    draw->drawSolidRect(
        Vec2(13, -18),
        Vec2(21, 2),
        color);

    // 塔楼尖顶
    draw->drawTriangle(
        Vec2(-17, 12),
        Vec2(-23, 2),
        Vec2(-11, 2),
        color);

    draw->drawTriangle(
        Vec2(17, 12),
        Vec2(11, 2),
        Vec2(23, 2),
        color);

    const Color4F dark(
        0.12f, 0.03f, 0.04f, 1.0f);

    // 钟楼窗口
    draw->drawSolidCircle(
        Vec2(0, 4),
        5,
        0,
        24,
        dark);

    // 塔门
    draw->drawSolidRect(
        Vec2(-4, -18),
        Vec2(4, -7),
        dark);

    // 金色钟心
    draw->drawSolidCircle(
        Vec2(0, 4),
        2,
        0,
        16,
        Color4F(1.0f, 0.80f, 0.35f, 1.0f));
}

// =========================================
// 绘制弯曲点状航线
// =========================================

void DrawMapRoute(
    DrawNode* draw,
    const Vec2& start,
    const Vec2& end,
    bool active)
{
    const Vec2 delta = end - start;

    const float length = delta.length();

    if (length < 1.0f)
    {
        return;
    }

    const Vec2 direction =
        delta.getNormalized();

    const Vec2 normal(
        -direction.y,
        direction.x);

    // 构造二次贝塞尔曲线
    const Vec2 control =
        (start + end) * 0.5f +
        normal * 25.0f;

    const int count =
        std::max(
            10,
            static_cast<int>(length / 13.0f));

    const Color4F color =
        active
        ? Color4F(0.42f, 1.0f, 0.83f, 1.0f)
        : Color4F(0.72f, 0.77f, 0.78f, 0.65f);

    for (int i = 1; i < count; ++i)
    {
        const float t =
            static_cast<float>(i) / count;

        const float u = 1.0f - t;

        const Vec2 point =
            start * (u * u) +
            control * (2.0f * u * t) +
            end * (t * t);

        // 点状路线阴影
        draw->drawSolidCircle(
            point + Vec2(1, -1),
            active ? 4.8f : 3.5f,
            0,
            16,
            Color4F(0, 0, 0, 0.55f));

        if (active)
        {
            // 当前可行路线发光
            draw->drawSolidCircle(
                point,
                6.0f,
                0,
                16,
                Color4F(
                    0.20f,
                    0.95f,
                    0.75f,
                    0.15f));
        }

        draw->drawSolidCircle(
            point,
            active ? 3.4f : 2.3f,
            0,
            16,
            color);
    }
}

void DrawEventSymbol(DrawNode* draw, const Color4F& color) {
  // 秘境菱形符文 + 中心亮点，直观区分问号随机奇遇节点。
  const Vec2 diamond[4] = {{0.0f, 15.0f}, {12.0f, 0.0f}, {0.0f, -15.0f}, {-12.0f, 0.0f}};
  draw->drawPoly(diamond, 4, true, color);
  draw->drawSegment(Vec2(0.0f, 7.0f), Vec2(0.0f, -2.0f), 1.8f, color);
  draw->drawSolidCircle(Vec2(0.0f, -7.5f), 2.3f, 0.0f, 12, color);
}

std::vector<Vec2> ComputeNodePositions(
    const MapManager& route,
    const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin) {
  const auto& nodes = route.AllNodes();
  const float w = visible_size.width;
  const float h = visible_size.height;
  auto pos = [origin, w, h](float x, float y) {
    return origin + Vec2(w * x, h * y);
  };

  // 经典 8 节点图沿用精调海图坐标，程序化随机图按 (layer, lane) 动态居中排布。
  if (route.Mode() == MapMode::Classic && nodes.size() == 8) {
    return {
        pos(0.105f, 0.465f),
        pos(0.265f, 0.680f),
        pos(0.265f, 0.265f),
        pos(0.420f, 0.465f),
        pos(0.575f, 0.505f),
        pos(0.745f, 0.700f),
        pos(0.745f, 0.280f),
        pos(0.905f, 0.490f),
    };
  }

  int max_layer = 0;
  for (const auto& node : nodes) {
    max_layer = std::max(max_layer, node.layer);
  }
  std::vector<int> layer_sizes(static_cast<std::size_t>(max_layer + 1), 0);
  for (const auto& node : nodes) {
    ++layer_sizes[static_cast<std::size_t>(node.layer)];
  }

  std::vector<Vec2> result(nodes.size());
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const auto& node = nodes[i];
    const float tx = (max_layer == 0)
                         ? 0.5f
                         : static_cast<float>(node.layer) /
                               static_cast<float>(max_layer);
    const float nx = 0.105f + (0.900f - 0.105f) * tx;
    const int count = layer_sizes[static_cast<std::size_t>(node.layer)];
    float ny = 0.485f;
    if (count == 2) {
      ny = (node.lane == 0) ? 0.675f : 0.285f;
    } else if (count >= 3) {
      const float step = 0.440f / static_cast<float>(count - 1);
      ny = 0.705f - static_cast<float>(node.lane) * step;
    }
    result[i] = pos(nx, ny);
  }
  return result;
}

}  // namespace

MapScene* MapScene::CreateScene(GameSession* /*session*/) {
  // 待成员四合入 Classes/GameSession.h 后，在此处调用
  // BuildDataFromAdventure(*session->Adventure()) 并转发至 CreateWithData。
  return nullptr;
}

MapSceneData MapScene::BuildDataFromAdventure(
    const AdventureManager& adventure) {
  MapSceneData data;
  data.route = &adventure.Route();
  data.hp = adventure.Hero().hp;
  data.max_hp = adventure.MaxHp();
  data.deck_size = adventure.Hero().deck.size();
  data.relic_count = adventure.Hero().relics.size();
  data.seed = adventure.Seed();
  data.difficulty_name =
      difficulty_config::GetProfile(adventure.DifficultyLevel()).name;
  try {
    const auto role = Character::Create(adventure.Hero().character_id);
    if (role && role->Name() != nullptr) {
      data.hero_name = role->Name();
    }
  } catch (const std::invalid_argument&) {
    data.hero_name = "冒险者";
  }
  return data;
}

MapScene* MapScene::CreateWithData(const MapSceneData& data,
                                   MapSceneCallbacks callbacks) {
  auto* scene = new (std::nothrow) MapScene();
  if (scene != nullptr && scene->InitWithData(data, std::move(callbacks))) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool MapScene::InitWithData(
    const MapSceneData& data,
    MapSceneCallbacks callbacks)
{
    if (!Scene::init())
    {
        return false;
    }

    data_ = data;

    callbacks_ = std::move(callbacks);

    const auto visibleSize =
        Director::getInstance()->getVisibleSize();

    const auto origin =
        Director::getInstance()->getVisibleOrigin();

    // =====================================
    // 1. 默认背景
    // =====================================

    auto fallback = LayerColor::create(
        Color4B(10, 22, 36, 255),
        visibleSize.width,
        visibleSize.height);

    fallback->setPosition(origin);

    addChild(fallback, -20);

    // =====================================
    // 2. 雾港地图背景
    // =====================================

    const std::string path =
        "res/backgrounds/map_harbor.png";

    if (FileUtils::getInstance()->isFileExist(path))
    {
        auto background = Sprite::create(path);

        if (background)
        {
            const auto size =
                background->getContentSize();

            if (size.width > 0 &&
                size.height > 0)
            {
                const float scaleX =
                    visibleSize.width / size.width;

                const float scaleY =
                    visibleSize.height / size.height;

                const float scale =
                    std::max(scaleX, scaleY);

                background->setScale(scale);

                background->setPosition(
                    origin + Vec2(
                        visibleSize.width * 0.5f,
                        visibleSize.height * 0.5f));

                addChild(background, -15);
            }
        }
    }
    else
    {
        CCLOG(
            "Map background missing: %s",
            path.c_str());
    }

    // =====================================
    // 3. 轻微压暗背景
    // =====================================

    auto mask = LayerColor::create(
        Color4B(3, 10, 22, 42),
        visibleSize.width,
        visibleSize.height);

    mask->setPosition(origin);

    addChild(mask, -10);

    // =====================================
    // 4. 底部渐变阴影
    // =====================================

    auto bottomShadow = LayerGradient::create(
        Color4B(3, 8, 18, 0),
        Color4B(3, 8, 18, 225),
        Vec2(0, -1));

    bottomShadow->setContentSize(
        Size(visibleSize.width, 145));

    bottomShadow->setPosition(origin);

    addChild(bottomShadow, -5);

    // =====================================
    // 5. 创建地图界面
    // =====================================

    BuildHeaderBar(visibleSize, origin);

    BuildMapBoard(visibleSize, origin);

    BuildLegendBar(visibleSize, origin);

    return true;
}

void MapScene::BuildHeaderBar(const cocos2d::Size& visible_size,
                              const cocos2d::Vec2& origin) {
  const float bar_bottom = origin.y + visible_size.height - kHeaderHeight;
  const float bar_top = origin.y + visible_size.height;

  auto* bar_draw = cocos2d::DrawNode::create();
  bar_draw->drawSolidRect(cocos2d::Vec2(origin.x, bar_bottom),
                          cocos2d::Vec2(origin.x + visible_size.width, bar_top),
                          cocos2d::Color4F(0.025f, 0.045f, 0.075f, 0.88f));
  bar_draw->drawLine(cocos2d::Vec2(origin.x, bar_bottom),
                     cocos2d::Vec2(origin.x + visible_size.width, bar_bottom),
                     cocos2d::Color4F(0.80f, 0.65f, 0.35f, 1.0f));
  addChild(bar_draw, 1);

  std::string current_title = "雾港码头";
  if (data_.route != nullptr) {
      current_title =
          data_.route->CurrentNode().title;
  }
  auto* title_label = ui_helper::CreateLabel(
      "第一章 · 雾港    |    " + current_title,
      23.0f,
      Color4B(255, 222, 150, 255));
  title_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  title_label->setPosition(cocos2d::Vec2(origin.x + 24.0f, bar_top - 25.0f));
  addChild(title_label, 2);

  std::ostringstream stats;
  stats << (data_.hero_name.empty() ? "冒险者" : data_.hero_name)
        << "   |   难度 "
        << (data_.difficulty_name.empty() ? "试玩" : data_.difficulty_name)
        << "   |   生命 " << data_.hp << "/" << data_.max_hp
        << "   |   牌组 " << data_.deck_size << " 张"
        << "   |   遗物 " << data_.relic_count << " 件"
        << "   |   复盘种子 #" << data_.seed;
  auto* stats_label = ui_helper::CreateLabel(
      stats.str(), 14.5f, cocos2d::Color4B(186, 230, 253, 255));
  stats_label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  stats_label->setPosition(cocos2d::Vec2(origin.x + 24.0f, bar_bottom + 20.0f));
  addChild(stats_label, 2);

  auto* restart_btn = ui_helper::CreateButton(
      "重新开始", cocos2d::Size(120.0f, 40.0f), [this]() {
        ui_helper::ShowConfirmDialog(
            this, "重新开始冒险",
            "确定要放弃当前路线进度并重新开始本局冒险吗？", [this]() {
              if (callbacks_.on_restart) {
                callbacks_.on_restart();
              }
            });
      });
  restart_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width - 216.0f,
                    bar_bottom + kHeaderHeight * 0.5f));
  addChild(restart_btn, 2);

  auto* menu_btn = ui_helper::CreateButton(
      "返回菜单", cocos2d::Size(124.0f, 40.0f), [this]() {
        ui_helper::ShowConfirmDialog(
            this, "返回主菜单",
            "确定要退出当前单机冒险并返回主菜单吗？", [this]() {
              if (callbacks_.on_return_menu) {
                callbacks_.on_return_menu();
              }
            });
      });
  menu_btn->setPosition(
      cocos2d::Vec2(origin.x + visible_size.width - 80.0f,
                    bar_bottom + kHeaderHeight * 0.5f));
  addChild(menu_btn, 2);
}

void MapScene::BuildMapBoard(
    const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin)
{
    if (!data_.route)
    {
        auto label = ui_helper::CreateLabel(
            "冒险路线尚未初始化",
            22,
            Color4B::WHITE);

        label->setPosition(
            origin + Vec2(
                visible_size.width * 0.5f,
                visible_size.height * 0.5f));

        addChild(label, 5);

        return;
    }

    // =====================================
    // 1. 地图节点位置（经典 8 节点海图 / 随机图动态排布）
    // =====================================

    const auto positions =
        ComputeNodePositions(*data_.route, visible_size, origin);

    const auto& nodes =
        data_.route->AllNodes();

    const NodeId currentId =
        data_.route->CurrentNode().id;

    // =====================================
    // 2. 绘制航线
    // =====================================

    auto routes = DrawNode::create();

    addChild(routes, 1);

    for (const auto& node : nodes)
    {
        const auto index =
            static_cast<std::size_t>(node.id);

        if (index >= positions.size())
        {
            continue;
        }

        for (NodeId nextId : node.next_nodes)
        {
            const auto nextIndex =
                static_cast<std::size_t>(nextId);

            if (nextIndex >= positions.size())
            {
                continue;
            }

            const bool active =
                node.id == currentId &&
                data_.route->CanEnter(nextId);

            DrawMapRoute(
                routes,
                positions[index],
                positions[nextIndex],
                active);
        }
    }

    // =====================================
    // 3. 创建地图节点
    // =====================================

    for (const auto& node : nodes)
    {
        const auto index =
            static_cast<std::size_t>(node.id);

        if (index >= positions.size())
        {
            continue;
        }

        const bool current =
            node.id == currentId;

        const bool open =
            data_.route->CanEnter(node.id);

        const bool boss =
            node.type == NodeType::Boss;

        const bool camp =
            node.type == NodeType::Camp;

        const bool is_event =
            node.type == NodeType::Event;

        const float radius =
            boss ? 44.0f : 33.0f;

        // 节点整体容器
        auto holder = Node::create();

        holder->setPosition(
            positions[index]);

        addChild(holder, 3);

        // =====================================
        // 4. 节点颜色
        // =====================================

        Color4F border(
            0.46f, 0.51f, 0.55f, 1.0f);

        Color4F fill(
            0.045f, 0.075f, 0.105f, 0.96f);

        Color4F symbol(
            0.55f, 0.61f, 0.65f, 1.0f);

        if (boss)
        {
            border =
                Color4F(0.72f, 0.25f, 0.20f, 1);

            fill =
                Color4F(0.15f, 0.035f, 0.05f, 0.97f);

            symbol =
                Color4F(0.95f, 0.38f, 0.28f, 1);
        }

        if (camp)
        {
            symbol =
                Color4F(1.0f, 0.55f, 0.16f, 1);
        }

        if (is_event)
        {
            border = Color4F(0.64f, 0.48f, 0.90f, 1.0f);
            fill = Color4F(0.11f, 0.06f, 0.18f, 0.96f);
            symbol = Color4F(0.84f, 0.68f, 1.0f, 1.0f);
        }

        if (current)
        {
            border =
                Color4F(1.0f, 0.79f, 0.32f, 1);

            fill =
                Color4F(0.20f, 0.13f, 0.045f, 0.98f);

            symbol =
                Color4F(1.0f, 0.88f, 0.52f, 1);
        }
        else if (open)
        {
            border =
                Color4F(0.32f, 1.0f, 0.78f, 1);

            fill =
                Color4F(0.025f, 0.17f, 0.16f, 0.98f);

            if (!camp && !boss && !is_event)
            {
                symbol =
                    Color4F(0.78f, 1.0f, 0.94f, 1);
            }
        }

        if (node.elite && !current)
        {
            symbol = Color4F(1.0f, 0.65f, 0.22f, 1);
            if (open)
            {
                fill = Color4F(0.24f, 0.09f, 0.035f, 1);
            }
        }

        // =====================================
        // 5. 节点呼吸光晕
        // =====================================

        if (current || open)
        {
            auto glow = DrawNode::create();

            glow->drawSolidCircle(
                Vec2::ZERO,
                radius + 14,
                0,
                64,
                Color4F(
                    border.r,
                    border.g,
                    border.b,
                    0.10f));

            glow->drawSolidCircle(
                Vec2::ZERO,
                radius + 8,
                0,
                64,
                Color4F(
                    border.r,
                    border.g,
                    border.b,
                    0.18f));

            glow->drawCircle(
                Vec2::ZERO,
                radius + 6,
                0,
                64,
                false,
                border);

            holder->addChild(glow, -1);

            auto pulse = RepeatForever::create(
                Sequence::create(

                    EaseSineInOut::create(
                        ScaleTo::create(
                            0.85f,
                            1.12f)),

                    EaseSineInOut::create(
                        ScaleTo::create(
                            0.85f,
                            1.0f)),

                    nullptr));

            pulse->setTag(kOpenPulseTag);

            glow->runAction(pulse);
        }

        // =====================================
        // 6. 金属徽章主体
        // =====================================

        auto badge = DrawNode::create();

        // 投影
        badge->drawSolidCircle(
            Vec2(2, -4),
            radius + 3,
            0,
            64,
            Color4F(0, 0, 0, 0.65f));

        // 外层金属边框
        badge->drawSolidCircle(
            Vec2::ZERO,
            radius + 2,
            0,
            64,
            border);

        // 内层背景
        badge->drawSolidCircle(
            Vec2::ZERO,
            radius,
            0,
            64,
            fill);

        // 内层装饰环
        badge->drawCircle(
            Vec2::ZERO,
            radius - 5,
            0,
            64,
            false,
            Color4F(
                border.r,
                border.g,
                border.b,
                0.60f));

        holder->addChild(badge, 0);

        // =====================================
        // 7. 不同节点的图标
        // =====================================

        auto icon = DrawNode::create();

        switch (node.type)
        {
            case NodeType::Start:

                DrawStartSymbol(icon, symbol);

                break;

            case NodeType::Battle:

                DrawBattleSymbol(icon, symbol);

                break;

            case NodeType::Camp:

                DrawCampSymbol(icon, symbol);

                break;

            case NodeType::Event:

                DrawEventSymbol(icon, symbol);

                break;

            case NodeType::Boss:

                DrawBossSymbol(icon, symbol);

                break;
        }

        holder->addChild(icon, 1);

        // =====================================
        // 8. 当前位置指示器
        // =====================================

        if (current)
        {
            auto pointer = DrawNode::create();

            pointer->drawTriangle(
                Vec2(-9, 10),
                Vec2(9, 10),
                Vec2(0, -3),
                Color4F(
                    1.0f,
                    0.82f,
                    0.35f,
                    1.0f));

            pointer->setPosition(
                Vec2(0, radius + 20));

            holder->addChild(pointer, 3);

            pointer->runAction(
                RepeatForever::create(
                    Sequence::create(

                        EaseSineInOut::create(
                            MoveBy::create(
                                0.65f,
                                Vec2(0, 6))),

                        EaseSineInOut::create(
                            MoveBy::create(
                                0.65f,
                                Vec2(0, -6))),

                        nullptr)));
        }

        // =====================================
        // 9. 节点名称底板
        // =====================================

        const float nameY =
            -radius - 23.0f;

        auto nameBackground =
            DrawNode::create();

        nameBackground->drawSolidRect(
            Vec2(-63, nameY - 14),
            Vec2(63, nameY + 14),
            Color4F(
                0.015f,
                0.035f,
                0.055f,
                0.78f));

        nameBackground->drawSegment(
            Vec2(-52, nameY - 14),
            Vec2(52, nameY - 14),
            0.7f,
            border);

        holder->addChild(
            nameBackground,
            1);

        // =====================================
        // 10. 中文节点名称
        // =====================================

        Color4B nameColor(
            175, 188, 200, 255);

        if (current)
        {
            nameColor =
                Color4B(255, 220, 135, 255);
        }
        else if (open)
        {
            nameColor =
                Color4B(150, 255, 218, 255);
        }
        else if (boss)
        {
            nameColor =
                Color4B(255, 145, 115, 255);
        }

        auto name = ui_helper::CreateLabel(
            node.elite ? std::string("精英 · ") + node.title : node.title,
            node.elite ? 16.0f : (boss ? 20.0f : 18.0f),
            node.elite ? Color4B(255, 199, 104, 255) : nameColor);

        name->setPosition(
            Vec2(0, nameY));

        name->enableShadow(
            Color4B(0, 0, 0, 255),
            Size(2, -2),
            2);

        holder->addChild(name, 2);

        const bool is_wraith_lane =
            open && node.type == NodeType::Battle && !node.elite &&
            node.enemy_kinds.size() == 1 &&
            node.enemy_kinds[0] == WraithEnemy::kKind;
        if (node.elite || is_wraith_lane || (open && is_event))
        {
            std::string summary = is_event ? "未知奇遇 · 抉择" : "幽影 · 常规选牌";
            if (node.elite)
            {
                const auto preview = PreviewElite(node);
                summary = preview.name + " · " + preview.hint;
            }
            const Color4B hint_color =
                node.elite ? Color4B(255, 211, 135, 255)
                           : (is_event ? Color4B(220, 190, 255, 255)
                                       : Color4B(184, 246, 231, 255));
            auto hint = ui_helper::CreateLabel(summary, 15, hint_color);
            hint->enableOutline(Color4B(10, 21, 31, 255), 2);
            hint->setPosition(0, nameY - 29);
            holder->addChild(hint, 2);
        }

        // =====================================
        // 11. 点击区域
        // =====================================

        auto button = ui::Button::create();

        button->ignoreContentAdaptWithSize(false);

        button->setContentSize(
            Size(
                132.0f,
                radius * 2.0f + 46.0f));

        button->setPosition(
            Vec2(0, -18));

        button->setTouchEnabled(true);

        holder->addChild(button, 5);

        const NodeId targetId = node.id;

        // =====================================
        // 12. 保留原有节点选择逻辑
        // =====================================

        if (open)
        {
            button->addClickEventListener(
                [this, targetId](Ref*)
                {
                    if (!data_.route ||
                        !data_.route->CanEnter(targetId))
                    {
                        return;
                    }

                    ui_helper::PlaySfx(
                        kNodeClickSfxPath);

                    if (data_.route->NodeAt(targetId).elite && callbacks_.on_enter_node)
                    {
                        const auto preview = PreviewElite(data_.route->NodeAt(targetId));
                        std::ostringstream briefing;
                        briefing << preview.rules << "\n胜利后额外回复 "
                                 << AdventureManager::kRestHeal << " 点生命或领取遗物。";
                        ui_helper::ShowConfirmDialog(this, "挑战精英 · " + preview.name,
                            briefing.str(), [enter = callbacks_.on_enter_node, targetId]() {
                                enter(targetId);
                            });
                    }
                    else if (callbacks_.on_enter_node)
                    {
                        callbacks_.on_enter_node(
                            targetId);
                    }
                });
        }
        else if (current)
        {
            button->addClickEventListener(
                [this](Ref*)
                {
                    ui_helper::ShowToast(
                        this,
                        "你已位于此处，请选择发光的航线",
                        false);
                });
        }
        else
        {
            button->addClickEventListener(
                [this](Ref*)
                {
                    ui_helper::ShowToast(
                        this,
                        "无法直接抵达该区域",
                        true);
                });
        }
    }
}

void MapScene::BuildLegendBar(
    const cocos2d::Size& visible_size,
    const cocos2d::Vec2& origin)
{
    const float centerX =
        origin.x + visible_size.width * 0.5f;

    const float y = origin.y + 32.0f;

    auto background = DrawNode::create();

    background->drawSolidRect(
        Vec2(centerX - 380, y - 20),
        Vec2(centerX + 380, y + 20),
        Color4F(0.02f, 0.04f, 0.07f, 0.78f));

    background->drawSegment(
        Vec2(centerX - 360, y + 20),
        Vec2(centerX + 360, y + 20),
        0.7f,
        Color4F(0.72f, 0.57f, 0.30f, 0.80f));

    addChild(background, 4);

    auto makeLegend =
        [this, y](
            float x,
            const std::string& text,
            const Color4F& color)
        {
            auto circle = DrawNode::create();

            circle->drawSolidCircle(
                Vec2(x, y),
                6,
                0,
                24,
                color);

            addChild(circle, 5);

            auto label = ui_helper::CreateLabel(
                text,
                16.0f,
                Color4B(225, 230, 235, 255));

            label->setAnchorPoint(
                Vec2(0, 0.5f));

            label->setPosition(
                Vec2(x + 14, y));

            addChild(label, 5);
        };

    makeLegend(
        centerX - 325,
        "当前位置",
        Color4F(1.0f, 0.79f, 0.32f, 1.0f));

    makeLegend(
        centerX - 195,
        "可前往",
        Color4F(0.32f, 1.0f, 0.78f, 1.0f));

    makeLegend(
        centerX - 80,
        "随机奇遇",
        Color4F(0.76f, 0.56f, 0.96f, 1.0f));

    makeLegend(
        centerX + 55,
        "不可抵达",
        Color4F(0.46f, 0.51f, 0.55f, 1.0f));

    makeLegend(
        centerX + 190,
        "首领区域",
        Color4F(0.90f, 0.28f, 0.20f, 1.0f));
}
