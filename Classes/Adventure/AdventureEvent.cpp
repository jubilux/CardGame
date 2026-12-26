#include "Adventure/AdventureEvent.h"

#include <algorithm>
#include <stdexcept>

#include "Adventure/RewardManager.h"
#include "Cards/CardFactory.h"
#include "Cards/PotionFactory.h"
#include "Cards/Relic.h"

namespace {

unsigned EventSeedForNode(unsigned adventure_seed, NodeId node_id) {
  return adventure_seed ^ (static_cast<unsigned>(node_id + 1) * 0x85EBCA6Bu);
}

CardId FindRemovableBasicCard(const std::vector<CardId>& deck) {
  for (CardId id : deck) {
    if (id == 1 || id == 3) {
      return id;
    }
  }
  return 0;
}

// 仅删除单份匹配副本，避免 std::remove 误删全部同名基础牌。
bool RemoveSingleCardCopy(std::vector<CardId>& deck, CardId card_id) {
  auto it = std::find(deck.begin(), deck.end(), card_id);
  if (it == deck.end()) {
    return false;
  }
  deck.erase(it);
  return true;
}

std::string SafeCardName(CardId id) {
  if (!card_factory::Exists(id)) {
    return "未知卡牌";
  }
  const auto card = card_factory::Create(id);
  return card ? card->Info().name : "未知卡牌";
}

std::string SafeRelicName(RelicId id) {
  try {
    const auto relic = Relic::Create(id);
    return relic ? relic->Name() : "未知遗物";
  } catch (const std::invalid_argument&) {
    return "未知遗物";
  }
}

int FindEmptyPotionSlot(const PotionSlots& potions) {
  for (int i = 0; i < config::kPotionSlotCount; ++i) {
    if (potions[static_cast<std::size_t>(i)] == 0) {
      return i;
    }
  }
  return -1;
}

std::string SafePotionName(PotionId id) {
  if (!potion_factory::Exists(id)) {
    return "未知药水";
  }
  const auto potion = potion_factory::Create(id);
  return potion ? potion->Info().name : "未知药水";
}

}  // namespace

EventSnapshot ShipwreckEvent::BuildSnapshot(unsigned event_seed,
                                            const PlayerSetup& hero,
                                            int /*max_hp*/) const {
  EventSnapshot snap;
  snap.event_id = kId;
  snap.title = "沉船遗宝";
  snap.narrative =
      "退潮后的礁石间露出一艘倾覆的雾港补给船，锈蚀铁箱中隐约透出遗物微光。";

  const auto relics = reward_manager::GetAvailableCampRelics(hero.relics);
  if (!relics.empty()) {
    snap.offered_relic_id = relics[event_seed % relics.size()];
  }

  EventOptionSnapshot opt_loot;
  opt_loot.title = "强行撬开沉箱（失去 6 点生命）";
  if (snap.offered_relic_id == 0) {
    opt_loot.detail = "已持有全部营地遗物";
    opt_loot.enabled = false;
    opt_loot.disabled_reason = "已集齐全部可获取遗物";
  } else {
    opt_loot.detail = "获得遗物「" + SafeRelicName(snap.offered_relic_id) + "」";
    if (hero.hp <= kHpCost) {
      opt_loot.enabled = false;
      opt_loot.disabled_reason = "生命不足（至少需要 7 点生命才可强开）";
    }
  }

  // 复用 RewardManager 药水掉落池确定性锁存 1 瓶药水；有空槽则赠送药水，满槽安全降级为回血。
  const PotionId candidate_potion =
      reward_manager::GetPotionOffer(event_seed, kId);
  if (potion_factory::Exists(candidate_potion)) {
    snap.offered_potion_id = candidate_potion;
  }
  const bool can_gain_potion =
      (snap.offered_potion_id > 0) && (FindEmptyPotionSlot(hero.potions) >= 0);

  EventOptionSnapshot opt_supply;
  if (can_gain_potion) {
    opt_supply.title = "搜寻沉船药箱";
    opt_supply.detail =
        "获得「" + SafePotionName(snap.offered_potion_id) + "」（放入空槽位）";
  } else {
    opt_supply.title = "搜寻干燥补给";
    opt_supply.detail = "药水槽已满，安全回复 6 点生命（不超过上限）";
  }

  snap.options = {
      opt_loot,
      opt_supply,
      {"保持警惕离开", "不冒任何风险，直接返回航线地图", true, ""},
  };
  return snap;
}

EventResolution ShipwreckEvent::ResolveOption(std::size_t option_index,
                                              const EventSnapshot& locked,
                                              PlayerSetup& hero,
                                              int max_hp) const {
  if (option_index >= locked.options.size() ||
      !locked.options[option_index].enabled) {
    return {false, "该选项当前不可用", 0};
  }
  if (option_index == 0) {
    const auto relics = reward_manager::GetAvailableCampRelics(hero.relics);
    const bool valid =
        std::find(relics.begin(), relics.end(), locked.offered_relic_id) !=
        relics.end();
    if (hero.hp <= kHpCost || !valid) {
      return {false, "生命不足或遗物已被持有", 0};
    }
    hero.hp -= kHpCost;
    hero.relics.push_back(locked.offered_relic_id);
    return {true,
            "失去 6 点生命，获得遗物「" +
                SafeRelicName(locked.offered_relic_id) + "」",
            0};
  }
  if (option_index == 1) {
    const int empty_slot = FindEmptyPotionSlot(hero.potions);
    if (empty_slot >= 0 && locked.offered_potion_id > 0 &&
        potion_factory::Exists(locked.offered_potion_id)) {
      hero.potions[static_cast<std::size_t>(empty_slot)] =
          locked.offered_potion_id;
      return {true,
              "在沉船药箱中获得「" +
                  SafePotionName(locked.offered_potion_id) +
                  "」（已放入槽位 " + std::to_string(empty_slot + 1) + "）",
              0};
    }
    const int healed = std::max(0, std::min(kSafeHeal, max_hp - hero.hp));
    hero.hp += healed;
    return {true,
            healed > 0
                ? ("药水槽已满，改取干粮与绷带回复 " +
                   std::to_string(healed) + " 点生命")
                : "药水槽与生命均已满，整顿补给后继续沿航线出发",
            0};
  }
  return {true, "你绕开沉船残骸，继续沿航线前进", 0};
}

EventSnapshot MistMerchantEvent::BuildSnapshot(unsigned event_seed,
                                               const PlayerSetup& hero,
                                               int /*max_hp*/) const {
  EventSnapshot snap;
  snap.event_id = kId;
  snap.title = "迷雾商人";
  snap.narrative =
      "提灯的摆渡人在浓雾中摆开货箱：他愿收走基础招式，为你置换精良战技或精简牌组。";

  snap.target_basic_card_id = FindRemovableBasicCard(hero.deck);
  // 复用 RewardManager 进阶牌池作为单一事实来源，避免多处硬编码卡牌 ID 列表。
  const auto offers = reward_manager::GetCardOffers(event_seed, 0);
  snap.offered_card_id = offers.empty() ? 2 : offers.front();

  const bool has_basic = (snap.target_basic_card_id != 0);
  const std::string basic_name =
      has_basic ? SafeCardName(snap.target_basic_card_id) : "基础牌";
  const std::string adv_name = SafeCardName(snap.offered_card_id);

  EventOptionSnapshot opt_trade{
      "以旧换新（" + basic_name + " → " + adv_name + "）",
      "交出 1 张「" + basic_name + "」，永久获得「" + adv_name + "」",
      has_basic,
      has_basic ? "" : "牌组中已无基础牌（打击/格挡）可供交换",
  };

  EventOptionSnapshot opt_purge{
      "精简行囊（移除 1 张" + basic_name + "）",
      "永久移除 1 张基础牌，提升关键牌抽牌效率",
      has_basic && hero.deck.size() > kMinDeckSize,
      !has_basic ? "牌组中已无基础牌可供移除"
                 : (hero.deck.size() <= kMinDeckSize
                        ? "牌组至少保留 5 张牌，无法继续精简"
                        : ""),
  };

  snap.options = {
      opt_trade,
      opt_purge,
      {"挥手道别", "保留当前牌组，无代价离开", true, ""},
  };
  return snap;
}

EventResolution MistMerchantEvent::ResolveOption(std::size_t option_index,
                                                 const EventSnapshot& locked,
                                                 PlayerSetup& hero,
                                                 int /*max_hp*/) const {
  if (option_index >= locked.options.size() ||
      !locked.options[option_index].enabled) {
    return {false, "该交易当前不可执行", 0};
  }
  if (option_index == 0) {
    if (!card_factory::Exists(locked.offered_card_id) ||
        !RemoveSingleCardCopy(hero.deck, locked.target_basic_card_id)) {
      return {false, "缺少指定基础牌，交易取消", 0};
    }
    hero.deck.push_back(locked.offered_card_id);
    return {true,
            "以 1 张「" + SafeCardName(locked.target_basic_card_id) +
                "」换得「" + SafeCardName(locked.offered_card_id) + "」",
            0};
  }
  if (option_index == 1) {
    if (hero.deck.size() <= kMinDeckSize ||
        !RemoveSingleCardCopy(hero.deck, locked.target_basic_card_id)) {
      return {false, "无法移除卡牌，牌组未变动", 0};
    }
    return {true,
            "已从永久牌组移除 1 张「" +
                SafeCardName(locked.target_basic_card_id) + "」",
            0};
  }
  return {true, "商人隐入浓雾，你的牌组未发生变化", 0};
}

EventSnapshot CursedLighthouseEvent::BuildSnapshot(unsigned /*event_seed*/,
                                                   const PlayerSetup& hero,
                                                   int max_hp) const {
  EventSnapshot snap;
  snap.event_id = kId;
  snap.title = "被诅咒的灯塔";
  snap.narrative =
      "废弃灯塔顶层的雾井闪烁着幽蓝寒光，一旁的镇雾古钟仍残留着震慑深海魔物的余韵。";

  EventOptionSnapshot opt_well{
      "饮下雾井之水（回复 15 点生命）",
      "大幅回复生命，但海雾稀释记忆：永久牌组混入 1 张基础「打击」",
      hero.hp < max_hp,
      hero.hp < max_hp ? "" : "当前已是满血状态",
  };

  snap.options = {
      opt_well,
      {"敲响镇雾古钟", "下一次战斗中，所有敌人的初始生命降低 20%（仅生效一次）",
       true, ""},
      {"熄灯离开", "不触碰灯塔机关，直接返回地图", true, ""},
  };
  return snap;
}

EventResolution CursedLighthouseEvent::ResolveOption(
    std::size_t option_index, const EventSnapshot& locked, PlayerSetup& hero,
    int max_hp) const {
  if (option_index >= locked.options.size() ||
      !locked.options[option_index].enabled) {
    return {false, "该选项当前不可用", 0};
  }
  if (option_index == 0) {
    if (hero.hp >= max_hp) {
      return {false, "当前已是满血状态", 0};
    }
    const int healed = std::min(kHealAmount, max_hp - hero.hp);
    hero.hp += healed;
    hero.deck.push_back(1);
    return {true,
            "回复 " + std::to_string(healed) + " 点生命，牌组混入 1 张基础「打击」",
            0};
  }
  if (option_index == 1) {
    return {true, "古钟轰鸣驱散浓雾：下一场战斗敌人初始生命降低 20%",
            kEnemyHpPenaltyPercent};
  }
  return {true, "你转身离开灯塔，未触发任何效果", 0};
}

namespace event_factory {

std::unique_ptr<AdventureEvent> Create(int event_id) {
  switch (event_id) {
    case ShipwreckEvent::kId:
      return std::make_unique<ShipwreckEvent>();
    case MistMerchantEvent::kId:
      return std::make_unique<MistMerchantEvent>();
    case CursedLighthouseEvent::kId:
      return std::make_unique<CursedLighthouseEvent>();
    default:
      return nullptr;
  }
}

EventSnapshot CreateSnapshotForNode(unsigned adventure_seed, NodeId node_id,
                                    const PlayerSetup& hero, int max_hp) {
  const unsigned eseed = EventSeedForNode(adventure_seed, node_id);
  const int event_id = static_cast<int>(eseed % 3u) + 1;
  return Create(event_id)->BuildSnapshot(eseed, hero, max_hp);
}

}  // namespace event_factory
