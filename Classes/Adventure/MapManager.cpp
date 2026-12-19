#include "Adventure/MapManager.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>

#include "Adventure/Enemy.h"

bool MapNode::LeadsTo(NodeId other) const {
  return std::find(next_nodes.begin(), next_nodes.end(), other) !=
         next_nodes.end();
}

namespace {
// 独立于抽牌和战后奖励的随机序列，重开和查看地图不会改变哨站阵容。
const std::vector<int>& WatchPostEnemies(unsigned seed) {
  static const std::array<std::vector<int>, 3> encounters = {{
      {LurkerEnemy::kKind},
      {MirrorKnightEnemy::kKind},
      {TidePriestEnemy::kKind, TideSpawnEnemy::kKind, TideSpawnEnemy::kKind},
  }};
  return encounters[seed % encounters.size()];
}
}  // namespace

MapManager::MapManager(unsigned seed)
    : nodes_{
          {0, "雾港码头", NodeType::Start, {}, {1, 2}},
          {1, "盐雾矿坑", NodeType::Battle, {SlimeEnemy::kKind}, {3}},
          {2, "古旧钟楼", NodeType::Battle, {CultistEnemy::kKind}, {3}},
          {3, "潮汐港湾", NodeType::Battle, {SlimeEnemy::kKind, CultistEnemy::kKind}, {4}},
          {4, "灯塔营地", NodeType::Camp, {}, {5, 6}},
          {5, "废弃仓库", NodeType::Battle, {WraithEnemy::kKind}, {7}},
          {6, "守望哨站", NodeType::Battle, WatchPostEnemies(seed), {7}, true},
          {7, "断钟尖塔", NodeType::Boss, {BossEnemy::kKind}, {}},
      } {}

const MapNode& MapManager::CurrentNode() const {
  return nodes_.at(static_cast<std::size_t>(current_));
}

const MapNode& MapManager::NodeAt(NodeId id) const {
  if (id < 0 || static_cast<std::size_t>(id) >= nodes_.size()) {
    throw std::out_of_range("MapNode id out of range");
  }
  return nodes_[static_cast<std::size_t>(id)];
}

const std::vector<MapNode>& MapManager::AllNodes() const { return nodes_; }

bool MapManager::CanEnter(NodeId id) const {
  if (id < 0 || static_cast<std::size_t>(id) >= nodes_.size()) {
    return false;
  }
  return CurrentNode().LeadsTo(id);
}

bool MapManager::Enter(NodeId id) {
  if (!CanEnter(id)) {
    return false;
  }
  current_ = id;
  return true;
}
