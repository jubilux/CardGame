#include "Adventure/MapManager.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <unordered_set>

#include "Adventure/Enemy.h"

bool MapNode::LeadsTo(NodeId other) const {
  return std::find(next_nodes.begin(), next_nodes.end(), other) !=
         next_nodes.end();
}

namespace {

// 跨编译器比特级一致的轻量伪随机流（避免 MSVC 与 libstdc++ 分布实现差异）。
class DeterministicRng {
 public:
  explicit DeterministicRng(unsigned seed)
      : state_(seed == 0 ? 0x6D2B79F5u : static_cast<std::uint32_t>(seed)) {}

  std::uint32_t Next() {
    std::uint32_t x = state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state_ = x;
    return x;
  }

  int Range(int low, int high_inclusive) {
    const auto span = static_cast<std::uint32_t>(high_inclusive - low + 1);
    return low + static_cast<int>(Next() % span);
  }

  bool Chance(int percent) { return Range(0, 99) < percent; }

 private:
  std::uint32_t state_;
};

// 独立于抽牌和战后奖励的随机序列，重开和查看地图不会改变哨站阵容。
const std::vector<int>& WatchPostEnemies(unsigned seed) {
  static const std::array<std::vector<int>, 3> kEncounters = {{
      {LurkerEnemy::kKind},
      {MirrorKnightEnemy::kKind},
      {TidePriestEnemy::kKind, TideSpawnEnemy::kKind, TideSpawnEnemy::kKind},
  }};
  return kEncounters[seed % kEncounters.size()];
}

const std::vector<int>& EarlyBattleEnemies(std::uint32_t pick) {
  static const std::array<std::vector<int>, 3> kPool = {{
      {SlimeEnemy::kKind},
      {CultistEnemy::kKind},
      {SlimeEnemy::kKind, SlimeEnemy::kKind},
  }};
  return kPool[pick % kPool.size()];
}

const std::vector<int>& MidBattleEnemies(std::uint32_t pick) {
  static const std::array<std::vector<int>, 3> kPool = {{
      {SlimeEnemy::kKind, CultistEnemy::kKind},
      {WraithEnemy::kKind},
      {CultistEnemy::kKind, CultistEnemy::kKind},
  }};
  return kPool[pick % kPool.size()];
}

void AddEdgeUnique(MapNode& from, NodeId to) {
  if (!from.LeadsTo(to)) {
    from.next_nodes.push_back(to);
  }
}

// 检查在 prev_layer[src_idx] -> next_layer[dst_idx] 连线时是否与已有同层边交叉。
bool WouldCrossEdge(const std::vector<MapNode>& nodes,
                    const std::vector<NodeId>& prev_layer,
                    const std::vector<NodeId>& next_layer, int src_idx,
                    int dst_idx) {
  for (int u = 0; u < static_cast<int>(prev_layer.size()); ++u) {
    if (u == src_idx) {
      continue;
    }
    const auto& u_node = nodes[static_cast<std::size_t>(prev_layer[u])];
    for (int v = 0; v < static_cast<int>(next_layer.size()); ++v) {
      if (!u_node.LeadsTo(next_layer[static_cast<std::size_t>(v)])) {
        continue;
      }
      if ((u < src_idx && v > dst_idx) || (u > src_idx && v < dst_idx)) {
        return true;
      }
    }
  }
  return false;
}

// 相邻层平面无交叉连接：按轨道单调投影建立主边，补足零入度并在无交叉前提下随机分叉。
void ConnectLayersPlanar(std::vector<MapNode>& nodes,
                         const std::vector<NodeId>& prev_layer,
                         const std::vector<NodeId>& next_layer,
                         DeterministicRng& rng) {
  const int p_cnt = static_cast<int>(prev_layer.size());
  const int n_cnt = static_cast<int>(next_layer.size());
  std::vector<int> main_dst(static_cast<std::size_t>(p_cnt), 0);

  for (int i = 0; i < p_cnt; ++i) {
    const int mapped = (p_cnt == 1) ? 0 : (i * (n_cnt - 1)) / (p_cnt - 1);
    main_dst[static_cast<std::size_t>(i)] = mapped;
    AddEdgeUnique(nodes[static_cast<std::size_t>(prev_layer[i])],
                  next_layer[static_cast<std::size_t>(mapped)]);
  }

  for (int j = 0; j < n_cnt; ++j) {
    bool has_in = false;
    for (int i = 0; i < p_cnt; ++i) {
      if (nodes[static_cast<std::size_t>(prev_layer[i])].LeadsTo(
              next_layer[static_cast<std::size_t>(j)])) {
        has_in = true;
        break;
      }
    }
    if (!has_in) {
      const int src = (n_cnt == 1) ? 0 : (j * (p_cnt - 1)) / (n_cnt - 1);
      AddEdgeUnique(nodes[static_cast<std::size_t>(prev_layer[src])],
                    next_layer[static_cast<std::size_t>(j)]);
    }
  }

  for (int i = 0; i < p_cnt; ++i) {
    const int cur = main_dst[static_cast<std::size_t>(i)];
    if (cur + 1 < n_cnt &&
        !WouldCrossEdge(nodes, prev_layer, next_layer, i, cur + 1) &&
        rng.Chance(55)) {
      AddEdgeUnique(nodes[static_cast<std::size_t>(prev_layer[i])],
                    next_layer[static_cast<std::size_t>(cur + 1)]);
    }
    if (cur - 1 >= 0 &&
        !WouldCrossEdge(nodes, prev_layer, next_layer, i, cur - 1) &&
        rng.Chance(45)) {
      AddEdgeUnique(nodes[static_cast<std::size_t>(prev_layer[i])],
                    next_layer[static_cast<std::size_t>(cur - 1)]);
    }
  }

  for (NodeId src : prev_layer) {
    auto& next = nodes[static_cast<std::size_t>(src)].next_nodes;
    std::sort(next.begin(), next.end());
  }
}

std::vector<MapNode> BuildProceduralCandidate(unsigned seed) {
  DeterministicRng rng(seed ^ 0x9E3779B9u);

  const int l1_count = rng.Range(2, 3);
  const int l2_count = rng.Range(2, 3);
  const int l3_count = rng.Range(1, 2);  // 必经营地层
  const int l4_count = rng.Range(2, 3);  // 后期挑战层（含精英）

  std::vector<MapNode> nodes;
  std::array<std::vector<NodeId>, 6> layers;

  auto push_node = [&](int layer, int lane, std::string title, NodeType type,
                       std::vector<int> enemies, bool elite) -> NodeId {
    const NodeId id = static_cast<NodeId>(nodes.size());
    nodes.push_back(
        {id, std::move(title), type, std::move(enemies), {}, elite, layer, lane});
    layers[static_cast<std::size_t>(layer)].push_back(id);
    return id;
  };

  push_node(0, 0, "雾港码头", NodeType::Start, {}, false);

  static const std::array<const char*, 3> kL1Names = {
      "盐雾矿坑", "古旧钟楼", "沉锚栈桥"};
  const int l1_event_lane =
      (l1_count == 3 || rng.Chance(55)) ? rng.Range(0, l1_count - 1) : -1;
  for (int lane = 0; lane < l1_count; ++lane) {
    if (lane == l1_event_lane) {
      push_node(1, lane, "迷雾奇遇", NodeType::Event, {}, false);
    } else {
      push_node(1, lane, kL1Names[static_cast<std::size_t>(lane)],
                NodeType::Battle, EarlyBattleEnemies(rng.Next()), false);
    }
  }

  static const std::array<const char*, 3> kL2Names = {
      "潮汐港湾", "礁石水道", "破损船坞"};
  const int l2_event_lane =
      (l1_event_lane < 0 || rng.Chance(55)) ? rng.Range(0, l2_count - 1) : -1;
  for (int lane = 0; lane < l2_count; ++lane) {
    if (lane == l2_event_lane) {
      push_node(2, lane, "暗礁奇遇", NodeType::Event, {}, false);
    } else {
      push_node(2, lane, kL2Names[static_cast<std::size_t>(lane)],
                NodeType::Battle, MidBattleEnemies(rng.Next()), false);
    }
  }

  static const std::array<const char*, 2> kCampNames = {"灯塔营地", "避风港棚"};
  for (int lane = 0; lane < l3_count; ++lane) {
    push_node(3, lane, kCampNames[static_cast<std::size_t>(lane)],
              NodeType::Camp, {}, false);
  }

  const int elite_lane = rng.Range(0, l4_count - 1);
  for (int lane = 0; lane < l4_count; ++lane) {
    if (lane == elite_lane) {
      push_node(4, lane, "守望哨站", NodeType::Battle,
                WatchPostEnemies(seed + static_cast<unsigned>(lane)), true);
    } else if (l4_count == 3 && rng.Chance(40)) {
      push_node(4, lane, "诡谲遗迹", NodeType::Event, {}, false);
    } else {
      push_node(4, lane, (lane == 0 ? "废弃仓库" : "旧灯塔廊"),
                NodeType::Battle, {WraithEnemy::kKind}, false);
    }
  }

  push_node(5, 0, "断钟尖塔", NodeType::Boss, {BossEnemy::kKind}, false);

  for (NodeId dst : layers[1]) {
    AddEdgeUnique(nodes[0], dst);
  }
  ConnectLayersPlanar(nodes, layers[1], layers[2], rng);
  ConnectLayersPlanar(nodes, layers[2], layers[3], rng);
  ConnectLayersPlanar(nodes, layers[3], layers[4], rng);
  const NodeId boss_id = layers[5][0];
  for (NodeId src : layers[4]) {
    AddEdgeUnique(nodes[static_cast<std::size_t>(src)], boss_id);
  }

  return nodes;
}

void RecordValidationError(MapValidationReport& report, const std::string& msg) {
  report.ok = false;
  if (report.first_error.empty()) {
    report.first_error = msg;
  }
}

}  // namespace

namespace map_validator {

MapValidationReport Validate(const std::vector<MapNode>& nodes) {
  MapValidationReport report;
  if (nodes.size() < 2) {
    RecordValidationError(report, "Map has fewer than 2 nodes");
    return report;
  }

  const std::size_t n = nodes.size();
  const NodeId boss_id = static_cast<NodeId>(n - 1);
  if (nodes[0].type != NodeType::Start || nodes[n - 1].type != NodeType::Boss) {
    RecordValidationError(report, "Map must start with Start(0) and end with Boss");
    return report;
  }

  std::vector<std::vector<NodeId>> reverse_adj(n);
  for (std::size_t i = 0; i < n; ++i) {
    const auto& node = nodes[i];
    if (node.id != static_cast<NodeId>(i)) {
      RecordValidationError(report, "MapNode id is not contiguous");
      return report;
    }
    std::unordered_set<NodeId> seen_next;
    for (NodeId dst : node.next_nodes) {
      if (dst < 0 || static_cast<std::size_t>(dst) >= n) {
        RecordValidationError(report, "Edge target out of range");
        return report;
      }
      if (!seen_next.insert(dst).second) {
        RecordValidationError(report, "Duplicate edge detected");
      }
      if (nodes[static_cast<std::size_t>(dst)].layer <= node.layer) {
        RecordValidationError(report, "Non-forward edge violates DAG invariant");
      }
      if (node.elite && nodes[static_cast<std::size_t>(dst)].elite) {
        ++report.consecutive_elite_edges;
        RecordValidationError(report, "Consecutive elite encounter edge detected");
      }
      reverse_adj[static_cast<std::size_t>(dst)].push_back(node.id);
    }
  }

  // 平面无交叉校验：同一层相邻跳边不允许出现 (lane_a < lane_b && dst_lane_a > dst_lane_b)。
  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = i + 1; j < n; ++j) {
      if (nodes[i].layer != nodes[j].layer) {
        continue;
      }
      for (NodeId dst_i : nodes[i].next_nodes) {
        for (NodeId dst_j : nodes[j].next_nodes) {
          const auto& di = nodes[static_cast<std::size_t>(dst_i)];
          const auto& dj = nodes[static_cast<std::size_t>(dst_j)];
          if (di.layer != dj.layer) {
            continue;
          }
          if ((nodes[i].lane < nodes[j].lane && di.lane > dj.lane) ||
              (nodes[i].lane > nodes[j].lane && di.lane < dj.lane)) {
            RecordValidationError(report, "Crossing planar edges detected");
          }
        }
      }
    }
  }

  // 正向 BFS：起点可达集合与有效分叉检测。
  std::vector<bool> from_start(n, false);
  std::queue<NodeId> q;
  from_start[0] = true;
  q.push(0);
  while (!q.empty()) {
    const NodeId cur = q.front();
    q.pop();
    const auto& node = nodes[static_cast<std::size_t>(cur)];
    if (node.next_nodes.size() >= 2) {
      report.has_branch = true;
    }
    for (NodeId dst : node.next_nodes) {
      const auto idx = static_cast<std::size_t>(dst);
      if (!from_start[idx]) {
        from_start[idx] = true;
        q.push(dst);
      }
    }
  }

  // 反向 BFS：能否从任意可达节点抵达终点首领。
  std::vector<bool> to_boss(n, false);
  to_boss[static_cast<std::size_t>(boss_id)] = true;
  q.push(boss_id);
  while (!q.empty()) {
    const NodeId cur = q.front();
    q.pop();
    for (NodeId prev : reverse_adj[static_cast<std::size_t>(cur)]) {
      const auto idx = static_cast<std::size_t>(prev);
      if (!to_boss[idx]) {
        to_boss[idx] = true;
        q.push(prev);
      }
    }
  }

  if (!from_start[static_cast<std::size_t>(boss_id)]) {
    ++report.unreachable_boss_count;
    RecordValidationError(report, "Boss node is unreachable from Start");
  }
  if (!report.has_branch) {
    RecordValidationError(report, "Map has no reachable branching node");
  }
  for (std::size_t i = 0; i < n; ++i) {
    if (!from_start[i]) {
      continue;
    }
    if (i != n - 1 && nodes[i].next_nodes.empty()) {
      ++report.dead_end_count;
      RecordValidationError(report, "Reachable non-boss node is a dead end");
    }
    if (!to_boss[i]) {
      ++report.unreachable_boss_count;
      RecordValidationError(report, "Reachable node cannot reach Boss");
    }
  }

  // DAG 层序动态规划：检验是否所有 Start->Boss 路径均至少经过 1 个营地节点。
  std::vector<bool> no_camp(n, false);
  no_camp[0] = (nodes[0].type != NodeType::Camp);
  std::vector<std::size_t> order(n);
  for (std::size_t i = 0; i < n; ++i) {
    order[i] = i;
  }
  std::sort(order.begin(), order.end(), [&nodes](std::size_t a, std::size_t b) {
    return nodes[a].layer < nodes[b].layer;
  });
  for (std::size_t u : order) {
    if (!no_camp[u]) {
      continue;
    }
    for (NodeId dst : nodes[u].next_nodes) {
      const auto v = static_cast<std::size_t>(dst);
      if (nodes[v].type != NodeType::Camp) {
        no_camp[v] = true;
      }
    }
  }
  if (no_camp[static_cast<std::size_t>(boss_id)]) {
    ++report.missing_camp_path_count;
    RecordValidationError(report, "Exists a Start->Boss path without any Camp");
  }

  return report;
}

}  // namespace map_validator

namespace map_generator {

std::vector<MapNode> BuildClassicChapter1(unsigned seed) {
  return {
      {0, "雾港码头", NodeType::Start, {}, {1, 2}, false, 0, 0},
      {1, "盐雾矿坑", NodeType::Battle, {SlimeEnemy::kKind}, {3}, false, 1, 0},
      {2, "古旧钟楼", NodeType::Battle, {CultistEnemy::kKind}, {3}, false, 1, 1},
      {3, "潮汐港湾", NodeType::Battle,
       {SlimeEnemy::kKind, CultistEnemy::kKind}, {4}, false, 2, 0},
      {4, "灯塔营地", NodeType::Camp, {}, {5, 6}, false, 3, 0},
      {5, "废弃仓库", NodeType::Battle, {WraithEnemy::kKind}, {7}, false, 4, 0},
      {6, "守望哨站", NodeType::Battle, WatchPostEnemies(seed), {7}, true, 4, 1},
      {7, "断钟尖塔", NodeType::Boss, {BossEnemy::kKind}, {}, false, 5, 0},
  };
}

std::vector<MapNode> GenerateChapter1(unsigned seed) {
  for (unsigned attempt = 0; attempt < 8; ++attempt) {
    auto candidate = BuildProceduralCandidate(seed + attempt * 0x45D9F3Bu);
    if (map_validator::Validate(candidate).ok) {
      return candidate;
    }
  }
  return BuildClassicChapter1(seed);
}

}  // namespace map_generator

MapManager::MapManager(unsigned seed, MapMode mode)
    : mode_(mode),
      nodes_(mode == MapMode::Procedural
                 ? map_generator::GenerateChapter1(seed)
                 : map_generator::BuildClassicChapter1(seed)) {}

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
