#include "Adventure/AdventureManager.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "Adventure/RewardManager.h"
#include "Cards/Character.h"

AdventureManager::AdventureManager(int character_id, unsigned seed,
                                   MapMode map_mode, Difficulty difficulty)
    : map_(seed, map_mode), seed_(seed), difficulty_(difficulty) {
  // 通过成员二的角色工厂动态获取角色最大生命与初始牌组（遵循开闭原则 OCP）。
  const auto role = Character::Create(character_id);
  if (!role) {
    throw std::invalid_argument("Unknown character id");
  }
  max_hp_ = role->MaxHp();
  hero_.character_id = role->Id();
  hero_.hp = max_hp_;
  hero_.deck = role->StarterDeck();
  hero_.relics = {1, 2};
  hero_.potions = { 1, 2, 3 };
}

AdventureManager::AdventureManager(PlayerSetup initial_hero, int max_hp,
                                   unsigned seed, MapMode map_mode,
                                   Difficulty difficulty)
    : map_(seed, map_mode),
      hero_(std::move(initial_hero)),
      max_hp_(max_hp),
      seed_(seed),
      difficulty_(difficulty) {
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
  if (node.type == NodeType::Camp) {
    out_setup = {};
    step_ = AdventureStep::Camp;
    return true;
  }
  if (node.type == NodeType::Event) {
    out_setup = {};
    active_event_ =
        event_factory::CreateSnapshotForNode(seed_, node.id, hero_, max_hp_);
    step_ = AdventureStep::Event;
    return true;
  }
  if (node.type == NodeType::Battle || node.type == NodeType::Boss) {
    BattleSetup setup;
    setup.mode = GameMode::SinglePlayer;
    setup.difficulty = difficulty_;
    setup.players = {hero_};
    setup.enemy_kinds = node.enemy_kinds;
    setup.node_title = node.title;
    // 每节点使用由战役种子派生的确定性战斗种子，支持同种子完整复盘。
    setup.seed = seed_ ^ (static_cast<unsigned>(node.id + 1) * 1103515245u);
    setup.enemy_hp_penalty_percent = pending_enemy_hp_penalty_percent_;
    pending_enemy_hp_penalty_percent_ = 0;  // 一次性事件削弱仅对本次战斗生效。
    out_setup = std::move(setup);
    step_ = AdventureStep::Battle;
    return true;
  }
  return false;
}

bool AdventureManager::ChooseCampHeal(int heal_amount) {
  const int expected_heal = CampHealAmount();
  if (step_ != AdventureStep::Camp || heal_amount != expected_heal) {
    return false;
  }
  // 与营地按钮一致。满血且遗物已领完时，允许用“继续冒险”离开。
  if (hero_.hp == max_hp_ && !AvailableCampRelics().empty()) {
    return false;
  }
  hero_.hp += std::min(expected_heal, max_hp_ - hero_.hp);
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

bool AdventureManager::ChooseEventOption(std::size_t option_index,
                                         std::string* out_feedback) {
  if (step_ != AdventureStep::Event || !active_event_.has_value()) {
    return false;
  }
  const auto strategy = event_factory::Create(active_event_->event_id);
  if (!strategy) {
    return false;
  }
  const EventResolution res =
      strategy->ResolveOption(option_index, *active_event_, hero_, max_hp_);
  if (out_feedback != nullptr) {
    *out_feedback = res.feedback;
  }
  if (!res.applied) {
    return false;
  }
  if (res.next_battle_enemy_hp_penalty > 0) {
    pending_enemy_hp_penalty_percent_ =
        std::max(pending_enemy_hp_penalty_percent_,
                 res.next_battle_enemy_hp_penalty);
  }
  active_event_.reset();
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
  // 完整回写战斗后的药水库存（包含空槽），保持槽位下标不移位。
  hero_.potions = result.players[0].potions;
  if (result.phase == BattlePhase::Defeat || hero_.hp <= 0) {
    current_offers_.clear();
    current_potion_offer_ = 0;
    step_ = AdventureStep::Lost;
    return;
  }
  if (map_.CurrentNode().type == NodeType::Boss) {
    current_offers_.clear();
    current_potion_offer_ = 0;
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
  FinishCardReward();
  return true;
}

bool AdventureManager::SkipReward() {
  if (step_ != AdventureStep::Reward) {
    return false;
  }
  FinishCardReward();
  return true;
}

bool AdventureManager::TakePotion(int slot_index) {
  if (step_ != AdventureStep::PotionReward || current_potion_offer_ <= 0) {
    return false;
  }
  if (slot_index < 0 || slot_index >= config::kPotionSlotCount) {
    return false;
  }
  const auto slot = static_cast<std::size_t>(slot_index);
  const bool has_empty =
      std::any_of(hero_.potions.begin(), hero_.potions.end(),
                  [](PotionId id) { return id == 0; });
  // 契约约定：有空槽时仅允许放入空槽，满槽时才允许替换指定槽位。
  if (has_empty && hero_.potions[slot] != 0) {
    return false;
  }
  hero_.potions[slot] = current_potion_offer_;
  current_potion_offer_ = 0;
  step_ = AdventureStep::Camp;
  return true;
}

bool AdventureManager::SkipPotion() {
  if (step_ != AdventureStep::PotionReward || current_potion_offer_ <= 0) {
    return false;
  }
  current_potion_offer_ = 0;
  step_ = AdventureStep::Camp;
  return true;
}

void AdventureManager::FinishCardReward() {
  current_offers_.clear();
  if (map_.CurrentNode().elite) {
    current_potion_offer_ =
        reward_manager::GetPotionOffer(seed_, map_.CurrentNode().id);
    step_ = AdventureStep::PotionReward;
    return;
  }
  step_ = AdventureStep::Map;
}
