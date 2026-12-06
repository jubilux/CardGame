#include "Adventure/MapManager.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

bool MapNode::LeadsTo(NodeId other) const {
  return std::find(next_nodes.begin(), next_nodes.end(), other) !=
         next_nodes.end();
}

MapManager::MapManager()
    : nodes_{
          {0, "Fog Harbor", Nodetype::Start, {}, {1, 2}},
          {1, "Salt Mine", Nodetype::Battle, {1}, {3}},
          {2, "Old Bell Tower", Nodetype::Battle, {2}, {3}},
          {3, "Tidal Dock", Nodetype::Battle, {1, 2}, {4}},
          {4, "Lighthouse Camp", Nodetype::Camp, {}, {5, 6}},
          {5, "Old Warehouse", Nodetype::Battle, {3}, {7}},
          {6, "Watch Post", Nodetype::Battle, {2, 2}, {7}},
          {7, "Broken Belfry", Nodetype::Boss, {4}, {}},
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
