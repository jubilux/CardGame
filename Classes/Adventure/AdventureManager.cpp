#include "Adventure/AdventureManager.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "Adventure/RewardManager.h"

namespace {

// 角色开局配置解析（与设计文档第 1.1 节严格一致；未知角色抛出异常）。
PlayerSetup BuildDefaultHero(int character_id, int& out_max_hp) {
  PlayerSetup hero;
  hero.character_id = character_id;
  hero.relics = {1, 2};
  if (character_id == 1) {
    out_max_hp = 48;
    hero.hp = 48;
    hero.deck = {1, 1, 1, 2, 3, 3, 3, 4, 9, 8};
    return hero;
  }
  if (character_id == 2) {
    out_max_hp = 40;
    hero.hp = 40;
    hero.deck = {1, 1, 3, 3, 5, 5, 5, 6, 7, 8};
    return hero;
  }
  throw std::invalid_argument("Unknown character id");
}

}  // namespace

AdventureManager::AdventureManager(int character_id, unsigned seed)
    : seed_(seed) {
  hero_ = BuildDefaultHero(character_id, max_hp_);
}

AdventureManager::AdventureManager(PlayerSetup initial_hero, int max_hp,
                                   unsigned seed)
    : hero_(std::move(initial_hero)), max_hp_(max_hp), seed_(seed) {
  if (max_hp_ <= 0 || hero_.hp <= 0 || hero_.hp > max_hp_ ||
      hero_.deck.empty()) {
    throw std::invalid_argument("Invalid hero setup for AdventureManager");
  }
}

std::vector<RelicId> AdventureManager::AvailableCampRelics() const {
  return reward_manager::GetAvailableCampRelics(hero_.relics);
}

bool AdventureManager::EnterNode(NodeId id, BattleSetup& out_setup) {
  if (step_ != AdventureStep::Map || !map_.CanEnter(id)) {
    return false;
  }
  if (!map_.Enter(id)) {
    return false;
  }
  const MapNode& node = map_.CurrentNode();
  if (node.type == Nodetype::Camp) {
    out_setup = {};
    step_ = AdventureStep::Camp;
    return true;
  }
  if (node.type == Nodetype::Battle || node.type == Nodetype::Boss) {
    BattleSetup setup;
    setup.mode = GameMode::SinglePlayer;
    setup.players = {hero_};
    setup.enemy_kinds = node.enemy_kinds;
    // 每节点使用由战役种子派生的确定性战斗种子，支持同种子完整复盘。
    setup.seed = seed_ ^ (static_cast<unsigned>(node.id + 1) * 1103515245u);
    out_setup = std::move(setup);
    step_ = AdventureStep::Battle;
    return true;
  }
  return false;
}

bool AdventureManager::ChooseCampHeal(int heal_amount) {
  if (step_ != AdventureStep::Camp || heal_amount <= 0) {
    return false;
  }
  hero_.hp = std::min(max_hp_, hero_.hp + heal_amount);
  step_ = AdventureStep::Map;
  return true;
}

bool AdventureManager::ChooseCampRelic(RelicId relic_id) {
  if (step_ != AdventureStep::Camp) {
    return false;
  }
  const auto available = AvailableCampRelics();
  if (std::find(available.begin(), available.end(), relic_id) ==
      available.end()) {
    return false;
  }
  hero_.relics.push_back(relic_id);
  step_ = AdventureStep::Map;
  return true;
}

void AdventureManager::FinishBattle(const BattleSnapshot& result) {
  const bool finished = (result.phase == BattlePhase::Victory ||
                         result.phase == BattlePhase::Defeat);
  if (step_ != AdventureStep::Battle || !finished || result.players.empty()) {
    return;
  }
  hero_.hp = std::clamp(result.players[0].hp, 0, max_hp_);
  if (result.phase == BattlePhase::Defeat || hero_.hp <= 0) {
    current_offers_.clear();
    step_ = AdventureStep::Lost;
    return;
  }
  if (map_.CurrentNode().type == Nodetype::Boss) {
    current_offers_.clear();
    step_ = AdventureStep::Won;
    return;
  }
  current_offers_ =
      reward_manager::GetCardOffers(seed_, map_.CurrentNode().id);
  step_ = AdventureStep::Reward;
}

bool AdventureManager::TakeRewardCard(CardId id) {
  if (step_ != AdventureStep::Reward) {
    return false;
  }
  if (!reward_manager::TakeCard(id, current_offers_, hero_.deck)) {
    return false;
  }
  current_offers_.clear();
  step_ = AdventureStep::Map;
  return true;
}

bool AdventureManager::SkipReward() {
  if (step_ != AdventureStep::Reward) {
    return false;
  }
  current_offers_.clear();
  step_ = AdventureStep::Map;
  return true;
}
