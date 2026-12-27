#include "Adventure/RewardManager.h"

#include <algorithm>
#include <cstddef>
#include <random>

namespace reward_manager {

namespace {

// 战后奖励候选牌池（排除基础打击 1 与基础格挡 3，共 8 张进阶策略牌）。
const std::vector<CardId>& RewardCardPool() {
  static const std::vector<CardId> kPool = {2, 4, 5, 6, 7, 8, 9, 10};
  return kPool;
}

// 灯塔营地可选遗物池：3 = 淬毒吊坠，4 = 守夜徽章。
const std::vector<RelicId>& CampRelicPool() {
  static const std::vector<RelicId> kCampRelics = {3, 4};
  return kCampRelics;
}

}  // namespace

std::vector<CardId> GetCardOffers(unsigned seed, NodeId node_id) {
  constexpr std::size_t kOfferCount = 3;
  std::vector<CardId> pool = RewardCardPool();
  // 采用固定 Knuth 乘数混合 seed 与 node_id，确保同一种子复盘时每节点候选一致。
  const unsigned mixed_seed =
      seed ^ (static_cast<unsigned>(node_id + 1) * 2654435761u);
  std::mt19937 rng(mixed_seed);
  std::shuffle(pool.begin(), pool.end(), rng);
  if (pool.size() > kOfferCount) {
    pool.resize(kOfferCount);
  }
  return pool;
}

bool TakeCard(CardId chosen, const std::vector<CardId>& offers,
              std::vector<CardId>& permanent_deck) {
  if (std::find(offers.begin(), offers.end(), chosen) == offers.end()) {
    return false;
  }
  permanent_deck.push_back(chosen);
  return true;
}

std::vector<RelicId> GetAvailableCampRelics(
    const std::vector<RelicId>& owned_relics) {
  std::vector<RelicId> available;
  for (RelicId relic_id : CampRelicPool()) {
    if (std::find(owned_relics.begin(), owned_relics.end(), relic_id) ==
        owned_relics.end()) {
      available.push_back(relic_id);
    }
  }
  return available;
}

PotionId GetPotionOffer(unsigned seed, NodeId node_id) {
  // 首版药水掉落池显式维护：1 = 钢铁药剂，2 = 剧毒药剂，3 = 能量药剂。
  static constexpr PotionId kV1PotionPool[] = {1, 2, 3};
  // 使用独立扰动常量，确保药水抽取与选牌、地图序列互不干扰且可复盘。
  const unsigned mixed =
      seed ^ (static_cast<unsigned>(node_id + 1) * 0x9E3779B1u) ^ 0x517CC1B7u;
  return kV1PotionPool[mixed % 3u];
}

}  // namespace reward_manager
