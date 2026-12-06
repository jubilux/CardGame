#pragma once

#include <string>
#include <vector>

#include "Common/GameTypes.h"

// 章节分支地图节点（注意：复用 Common/GameTypes.h 中定义的 Nodetype 枚举）。
struct MapNode {
  NodeId id = 0;
  std::string title;
  NodeType type = NodeType::Battle;
  std::vector<int> enemy_kinds;
  std::vector<NodeId> next_nodes;

  bool LeadsTo(NodeId other) const;
};

// 单机第 1 章《雾港》8 节点 4 条路线分支地图管理器。
class MapManager {
 public:
  MapManager();

  const MapNode& CurrentNode() const;
  const MapNode& NodeAt(NodeId id) const;
  const std::vector<MapNode>& AllNodes() const;
  bool CanEnter(NodeId id) const;
  bool Enter(NodeId id);

 private:
  std::vector<MapNode> nodes_;
  NodeId current_ = 0;
};
