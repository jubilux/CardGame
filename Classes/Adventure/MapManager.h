#pragma once

#include <string>
#include <vector>

#include "Common/GameTypes.h"

struct MapNode {
  NodeId id = 0;
  std::string title;
  NodeType type = NodeType::Battle;
  std::vector<int> enemy_kinds;
  std::vector<NodeId> next_nodes;
  // 精英仍走战斗流程，路线预告与胜利后的额外补给共用这一标记。
  bool elite = false;
  // 分层布局元信息：layer 为 0..5，lane 为同层由上至下的轨道序号。
  int layer = 0;
  int lane = 0;

  bool LeadsTo(NodeId other) const;
};

enum class MapMode {
  Classic,     // 经典 8 节点 4 路线固定图
  Procedural,  // 按战役种子生成的 6 层无交叉随机分支图
};

struct MapValidationReport {
  bool ok = true;
  bool has_branch = false;
  int dead_end_count = 0;
  int unreachable_boss_count = 0;
  int missing_camp_path_count = 0;
  int consecutive_elite_edges = 0;
  std::string first_error;
};

namespace map_validator {
// 校验有向无环图 5 项硬不变量：结构合法、无死路、全可达首领、必经营地、无连续精英。
MapValidationReport Validate(const std::vector<MapNode>& nodes);
}  // namespace map_validator

namespace map_generator {
std::vector<MapNode> BuildClassicChapter1(unsigned seed);
std::vector<MapNode> GenerateChapter1(unsigned seed);
}  // namespace map_generator

class MapManager {
 public:
  explicit MapManager(unsigned seed = 0, MapMode mode = MapMode::Classic);

  MapMode Mode() const { return mode_; }
  const MapNode& CurrentNode() const;
  const MapNode& NodeAt(NodeId id) const;
  const std::vector<MapNode>& AllNodes() const;
  bool CanEnter(NodeId id) const;
  bool Enter(NodeId id);

 private:
  MapMode mode_ = MapMode::Classic;
  std::vector<MapNode> nodes_;
  NodeId current_ = 0;
};
