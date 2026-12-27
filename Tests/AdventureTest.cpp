#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

#include "Adventure/AdventureEvent.h"
#include "Adventure/AdventureManager.h"
#include "Adventure/Enemy.h"
#include "Adventure/EnemyFactory.h"
#include "Adventure/Intent.h"
#include "Adventure/MapManager.h"
#include "Adventure/RewardManager.h"
#include "Battle/BattleManager.h"
#include "Cards/CardFactory.h"

namespace {

// 轻量级战斗效果记录桩，用于脱离 BattleManager 独立验证敌人意图执行。
class FakeBattleEffects final : public IBattleEffects {
 public:
  struct DamageEvent {
    EntityId target;
    int amount;
    EntityId source;
  };
  struct BlockEvent {
    EntityId target;
    int amount;
  };
  struct PoisonEvent {
    EntityId target;
    int stacks;
  };

  std::vector<DamageEvent> single_damages;
  std::vector<int> aoe_player_damages;
  std::vector<BlockEvent> blocks;
  std::vector<PoisonEvent> poisons;
  std::unordered_set<EntityId> alive_entities = {1, 2, 101, 102};

  void DealDamage(EntityId target, int amount, EntityId source) override {
    single_damages.push_back({target, amount, source});
  }
  void DealDamageAllEnemies(int /*amount*/, EntityId /*source*/) override {}
  void DealDamageAllPlayers(int amount, EntityId /*source*/) override {
    aoe_player_damages.push_back(amount);
  }
  void GainBlock(EntityId target, int amount) override {
    blocks.push_back({target, amount});
  }
  void ApplyPoison(EntityId target, int stacks) override {
    poisons.push_back({target, stacks});
  }
  int GetPoison(EntityId /*target*/) const override { return 0; }
  void ConsumePoison(EntityId /*target*/, int /*stacks*/) override {}
  int GetBlock(EntityId /*target*/) const override { return 0; }
  bool IsAlive(EntityId target) const override {
    return alive_entities.count(target) > 0;
  }
  void DrawCards(PlayerId /*owner*/, int /*count*/) override {}
  void GainEnergy(PlayerId /*owner*/, int /*amount*/) override {}
};

PlayerSnapshot MakePlayer(PlayerId id, int hp, int max_hp = 48) {
  PlayerSnapshot p;
  p.id = id;
  p.character_id = id;
  p.hp = hp;
  p.max_hp = max_hp;
  return p;
}

EnemySnapshot MakeEnemy(EnemyId id, int kind, int hp, int max_hp) {
  EnemySnapshot e;
  e.id = id;
  e.kind = kind;
  e.hp = hp;
  e.max_hp = max_hp;
  e.enraged = false;
  return e;
}

void TestEnemyFactoryAndIntents() {
  assert(enemy_factory::MaxEnemyKind() == 8);
  for (int k = 1; k <= enemy_factory::MaxEnemyKind(); ++k) {
    assert(enemy_factory::Exists(k));
    auto enemy = enemy_factory::Create(k);
    assert(enemy != nullptr);
    assert(enemy->Kind() == k);
    assert(enemy->MaxHp() > 0);
    assert(!enemy->Name().empty());
    assert(std::string(enemy_factory::DisplayName(k)) != "未知敌人");
    assert(enemy_factory::IsElite(k) == (k == 5 || k == 6 || k == 7));
  }
  assert(!enemy_factory::Exists(0));
  assert(!enemy_factory::Exists(9));
  assert(!enemy_factory::IsElite(0) && !enemy_factory::IsElite(9));
  assert(std::string(enemy_factory::DisplayName(9)) == "未知敌人");
  assert(std::string(enemy_factory::DisplayName(TideSpawnEnemy::kKind)) == "潮汐幼体");
  assert(enemy_factory::Create(0) == nullptr);
  assert(enemy_factory::Create(99) == nullptr);

  const auto atk = enemy_ai::MakeAttack(6, 1);
  assert(atk.type == IntentType::Attack && atk.value == 6 &&
         atk.target_player_id == 1);
  const auto def = enemy_ai::MakeDefend(7);
  assert(def.type == IntentType::Defend && def.value == 7 &&
         def.target_player_id == 0);
  const auto pa = enemy_ai::MakePoisonAttack(4, 2, 2);
  assert(pa.type == IntentType::PoisonAttack && pa.value == 4 &&
         pa.secondary_value == 2 && pa.target_player_id == 2);
  const auto aoe = enemy_ai::MakeAoeAttack(4, 4);
  assert(aoe.type == IntentType::AoeAttack && aoe.value == 4 &&
         aoe.secondary_value == 4 && aoe.target_player_id == 0);
}

void TestSlimeCultistWraithBehaviors() {
  const std::vector<PlayerSnapshot> coop_players = {MakePlayer(1, 35, 48),
                                                    MakePlayer(2, 40, 40)};

  // 1. 史莱姆：22 HP，攻击 5，双人按回合奇偶轮换目标，P1 死亡时自动切向存活 P2
  auto slime = enemy_factory::Create(1);
  assert(slime->MaxHp() == 22);
  auto e_slime = MakeEnemy(101, 1, 22, 22);
  auto i1 = slime->ChooseIntent(e_slime, 1, coop_players);
  auto i2 = slime->ChooseIntent(e_slime, 2, coop_players);
  assert(i1.type == IntentType::Attack && i1.value == 5 &&
         i1.target_player_id == 1);
  assert(i2.type == IntentType::Attack && i2.value == 5 &&
         i2.target_player_id == 2);

  const std::vector<PlayerSnapshot> p1_dead = {MakePlayer(1, 0, 48),
                                               MakePlayer(2, 25, 40)};
  auto i3 = slime->ChooseIntent(e_slime, 3, p1_dead);
  assert(i3.target_player_id == 2);

  FakeBattleEffects fx;
  e_slime.intent = i1;
  slime->ExecuteIntent(e_slime, fx);
  assert(fx.single_damages.size() == 1 && fx.single_damages[0].target == 1 &&
         fx.single_damages[0].amount == 5 &&
         fx.single_damages[0].source == 101);

  // 预告目标 P1 阵亡时，执行阶段自动重定向至存活队友 P2
  FakeBattleEffects fx_redirect;
  fx_redirect.alive_entities.erase(1);
  slime->ExecuteIntent(e_slime, fx_redirect);
  assert(fx_redirect.single_damages.size() == 1 &&
         fx_redirect.single_damages[0].target == 2 &&
         fx_redirect.single_damages[0].amount == 5);

  // 2. 灰袍祭司：26 HP，第 1/2 轮瞄准高血量玩家攻击 4 + 施毒 2，第 3 轮护盾 7
  auto cultist = enemy_factory::Create(2);
  assert(cultist->MaxHp() == 26);
  auto e_cultist = MakeEnemy(102, 2, 26, 26);
  auto c1 = cultist->ChooseIntent(e_cultist, 1, coop_players);
  assert(c1.type == IntentType::PoisonAttack && c1.value == 4 &&
         c1.secondary_value == 2 && c1.target_player_id == 2);
  auto c3 = cultist->ChooseIntent(e_cultist, 3, coop_players);
  assert(c3.type == IntentType::Defend && c3.value == 7);

  FakeBattleEffects fx_cultist;
  e_cultist.intent = c1;
  cultist->ExecuteIntent(e_cultist, fx_cultist);
  assert(fx_cultist.single_damages.size() == 1 &&
         fx_cultist.single_damages[0].target == 2 &&
         fx_cultist.single_damages[0].amount == 4);
  assert(fx_cultist.poisons.size() == 1 && fx_cultist.poisons[0].target == 2 &&
         fx_cultist.poisons[0].stacks == 2);

  e_cultist.intent = c3;
  cultist->ExecuteIntent(e_cultist, fx_cultist);
  assert(fx_cultist.blocks.size() == 1 && fx_cultist.blocks[0].target == 102 &&
         fx_cultist.blocks[0].amount == 7);

  // 3. 雾港幽影：30 HP，奇数轮群体 AOE 4，偶数轮重击 7
  auto wraith = enemy_factory::Create(3);
  assert(wraith->MaxHp() == 30);
  auto e_wraith = MakeEnemy(103, 3, 30, 30);
  auto w1 = wraith->ChooseIntent(e_wraith, 1, coop_players);
  auto w2 = wraith->ChooseIntent(e_wraith, 2, coop_players);
  assert(w1.type == IntentType::AoeAttack && w1.value == 4);
  assert(w2.type == IntentType::Attack && w2.value == 7);

  FakeBattleEffects fx_wraith;
  e_wraith.intent = w1;
  wraith->ExecuteIntent(e_wraith, fx_wraith);
  assert(fx_wraith.aoe_player_damages.size() == 1 &&
         fx_wraith.aoe_player_damages[0] == 4);
}

void TestBossMidTurnEnrageAndIdempotency() {
  const std::vector<PlayerSnapshot> players = {MakePlayer(1, 48, 48)};
  auto boss = enemy_factory::Create(4);
  assert(boss->MaxHp() == 44);
  auto e = MakeEnemy(101, 4, 44, 44);

  // 常规阶段：奇数轮攻击 6，偶数轮群体 4 + 护盾 4
  auto r1 = boss->ChooseIntent(e, 1, players);
  assert(r1.type == IntentType::Attack && r1.value == 6 &&
         r1.target_player_id == 1);
  auto r2 = boss->ChooseIntent(e, 2, players);
  assert(r2.type == IntentType::AoeAttack && r2.value == 4 &&
         r2.secondary_value == 4);

  // 执行群体 4 + 护盾 4
  FakeBattleEffects fx_aoe;
  e.intent = r2;
  boss->ExecuteIntent(e, fx_aoe);
  assert(fx_aoe.aoe_player_damages.size() == 1 &&
         fx_aoe.aoe_player_damages[0] == 4);
  assert(fx_aoe.blocks.size() == 1 && fx_aoe.blocks[0].target == 101 &&
         fx_aoe.blocks[0].amount == 4);

  // 血量 23 (> 50%)：不触发狂暴
  e.hp = 23;
  e.intent = r1;
  assert(!boss->OnStatusChanged(e, 1, players).has_value());
  assert(!e.enraged);

  // 本回合血量跌至 22 (<= 50%)：立即触发狂暴重击 10 并置 enraged = true
  e.hp = 22;
  auto changed = boss->OnStatusChanged(e, 1, players);
  assert(changed.has_value());
  assert(e.enraged);
  assert(changed->type == IntentType::BuffAttack && changed->value == 10 &&
         changed->target_player_id == 1);

  // 幂等验证：同一回合继续受击降到 15 HP，不再重复触发变招
  e.hp = 15;
  e.intent = *changed;
  assert(!boss->OnStatusChanged(e, 1, players).has_value());

  // 刷新后的狂暴重击实际造成 10 点伤害
  FakeBattleEffects fx_enraged;
  boss->ExecuteIntent(e, fx_enraged);
  assert(fx_enraged.single_damages.size() == 1 &&
         fx_enraged.single_damages[0].amount == 10);

  // 狂暴后下一轮依然选择狂暴重击 10
  auto next_round = boss->ChooseIntent(e, 2, players);
  assert(next_round.type == IntentType::BuffAttack && next_round.value == 10);

  // 已死亡首领不触发变招
  auto dead_boss = MakeEnemy(101, 4, 0, 44);
  assert(!boss->OnStatusChanged(dead_boss, 1, players).has_value());
  assert(!dead_boss.enraged);
}

void TestEliteIntentBoundaries() {
  auto enemy = enemy_factory::Create(LurkerEnemy::kKind);
  const std::vector<PlayerSnapshot> players = {MakePlayer(1, 48)};
  for (int damage : {11, 12, 13}) {
    auto e = MakeEnemy(101, enemy->Kind(), 42, 42);
    e.intent = enemy->ChooseIntent(e, 2, players);
    assert(e.intent.value == 24 && e.intent.interrupt.threshold == 12);
    e.intent.interrupt.AddDamage(damage);
    const auto changed = enemy->OnStatusChanged(e, 2, players);
    assert(changed.has_value() == (damage >= 12));
    if (changed) {
      e.intent = *changed;
      assert(e.intent.value == 0 && e.intent.target_player_id == 0);
      assert(!enemy->OnStatusChanged(e, 2, players));
    }
    FakeBattleEffects fx;
    enemy->ExecuteIntent(e, fx);
    assert(fx.single_damages.size() == (damage < 12 ? 1u : 0u));
    e.hp = 0;
    e.intent.interrupt.AddDamage(12);
    assert(!enemy->OnStatusChanged(e, 2, players));
  }
}

// 固定五张牌，重洗只改变顺序，不影响每轮可用的牌型。
void PlayAt(BattleManager& battle, CardId id, EnemyId target) {
  const auto snapshot = battle.GetSnapshot();
  for (const auto& card : snapshot.players.front().hand) {
    if (card.card_id == id) {
      assert(battle.SubmitPlayCard({1, card.instance_id, target, 0}).IsOk());
      return;
    }
  }
  assert(false && "Expected a playable card");
}

void TestEliteBattle() {
  BattleManager battle;
  BattleSetup setup;
  setup.players = {{1, 48, {1, 1, 1, 1, 1}, {}}};
  setup.enemy_kinds = {LurkerEnemy::kKind, LurkerEnemy::kKind};
  assert(battle.StartBattle(setup).IsOk());
  assert(battle.GetSnapshot().enemies[0].intent.value == 6);
  PlayAt(battle, 1, 101);
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.GetSnapshot().enemies[0].intent.interrupt.progress == 0);
  PlayAt(battle, 1, 101);
  auto s = battle.GetSnapshot();
  assert(s.enemies[0].intent.interrupt.progress == 6);
  assert(s.enemies[1].intent.interrupt.progress == 0);
  assert(!battle.SubmitPlayCard({1, s.players[0].hand[0].instance_id, 1, 0}).IsOk());
  assert(battle.GetSnapshot().enemies[0].intent.interrupt.progress == 6);
  PlayAt(battle, 1, 101);
  assert(battle.GetSnapshot().enemies[0].intent.interrupt.IsBroken());
  PlayAt(battle, 1, 101);
  s = battle.GetSnapshot();
  assert(s.enemies[0].intent.interrupt.progress == 12);
  assert(s.enemies[0].intent.interrupt.IsBroken());
  assert(s.enemies[0].intent.description == "蓄力被打断");
  battle.TakeEvents();
  assert(battle.SubmitEndTurn(1).IsOk());
  s = battle.GetSnapshot();
  const auto events = battle.TakeEvents();
  assert(std::none_of(events.begin(), events.end(), [](const BattleEvent& event) {
    return event.type == BattleEventType::EnemyAction && event.source_id == 101;
  }));
  assert(s.players[0].hp == 11);  // 47 - 36（两次普通攻击，仅一只成功重击）。
  assert(s.enemies[0].intent.value == 6 && s.enemies[0].intent.interrupt.threshold == 0);

  // 击杀优先。首轮 24 点直伤后，次轮直接击杀不会再产生打断日志。
  setup.players = {{1, 48, {1, 2, 2, 2, 2}, {2}}};
  setup.enemy_kinds = {LurkerEnemy::kKind};
  assert(battle.StartBattle(setup).IsOk());
  PlayAt(battle, 2, 101);
  PlayAt(battle, 2, 101);
  assert(battle.SubmitEndTurn(1).IsOk());
  PlayAt(battle, 1, 101);
  PlayAt(battle, 2, 101);
  s = battle.GetSnapshot();
  assert(s.phase == BattlePhase::Victory);
  assert(!s.enemies[0].intent.interrupt.IsBroken());
  assert(std::none_of(s.log.begin(), s.log.end(), [](const std::string& line) {
    return line.find("蓄力被打断") != std::string::npos;
  }));

  // 两次毒针后，次轮引爆造成 11 点直伤，剩余 4 层毒绝不能补足打断。
  // 装备淬毒吊坠后，额外的 2 点直接伤害则可以打断。
  for (bool pendant : {false, true}) {
    setup.players = {{2, 40, {5, 5, 6, 1, 1}, {}}};
    if (pendant) {
      setup.players[0].relics = {3};
    }
    setup.enemy_kinds = {LurkerEnemy::kKind};
    assert(battle.StartBattle(setup).IsOk());
    PlayAt(battle, 5, 101);
    PlayAt(battle, 5, 101);
    assert(battle.SubmitEndTurn(1).IsOk());
    PlayAt(battle, 6, 101);
    s = battle.GetSnapshot();
    assert(s.enemies[0].intent.interrupt.progress == (pendant ? 12 : 11));
    assert(s.enemies[0].poison == (pendant ? 5 : 4));
    assert(battle.SubmitEndTurn(1).IsOk());
    s = battle.GetSnapshot();
    assert(s.players[0].hp == (pendant ? 34 : 10));
    assert(battle.SubmitEndTurn(1).IsOk());
    s = battle.GetSnapshot();
    assert(s.round == 4 && s.enemies[0].intent.value == 24);
    assert(s.enemies[0].intent.interrupt.progress == 0);
  }
}

void TestMirrorKnight() {
  BattleSetup setup;
  setup.enemy_kinds = {MirrorKnightEnemy::kKind};
  setup.players = {{1, 48, {1, 1, 2, 3, 5}, {}}};
  BattleManager battle;
  const auto start = [&]() {
    assert(battle.StartBattle(setup).IsOk());
    assert(battle.GetSnapshot().enemies.front().intent.value == 8);
    assert(battle.SubmitEndTurn(1).IsOk());
    const auto snap = battle.GetSnapshot();
    assert(snap.enemies[0].block == 8 && snap.enemies[0].intent.value == 14);
    assert(snap.enemies[0].intent.reflect_damage == 3);
  };

  start();
  PlayAt(battle, 1, 101);
  auto s = battle.GetSnapshot();
  assert(s.enemies[0].block == 2 && s.players[0].hp == 36);
  PlayAt(battle, 1, 101);
  s = battle.GetSnapshot();
  assert(s.enemies[0].intent.skip_action && s.enemies[0].block == 0);
  assert(s.enemies[0].hp == 42 && s.players[0].hp == 33);
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.GetSnapshot().players[0].hp == 33);
  assert(battle.GetSnapshot().enemies[0].intent.value == 8);

  // 先格挡再重击，只触发一次反伤，护盾吸收后剩 3（战士防御被动 +1 → 6 盾 - 3 反伤 = 3）。
  start();
  PlayAt(battle, 3, 1);
  PlayAt(battle, 2, 101);
  s = battle.GetSnapshot();
  assert(s.players[0].hp == 39 && s.players[0].block == 3);
  assert(s.enemies[0].intent.skip_action);

  // 毒伤既不反弹也不能破盾，清盾步骤不能被误判为主动破盾。
  start();
  PlayAt(battle, 5, 101);
  assert(battle.SubmitEndTurn(1).IsOk());
  s = battle.GetSnapshot();
  assert(s.players[0].hp == 25 && s.enemies[0].hp == 43);

  setup.players[0].hp = 11;
  start();
  PlayAt(battle, 1, 101);
  assert(battle.GetSnapshot().phase == BattlePhase::Defeat);
  setup.mode = GameMode::Cooperative;
  setup.players.push_back({1, 48, {1, 1, 1, 1, 1}, {}});
  assert(battle.StartBattle(setup).IsOk());
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(2).IsOk());
  PlayAt(battle, 1, 101);
  s = battle.GetSnapshot();
  assert(s.players[0].hp == 0 && s.players[0].hand.empty());
  assert(s.active_player_id == 2 && s.players[1].hand.size() == 5);

  // 第四轮镜甲只余 4 HP，重击穿透 8 盾，双方同时倒下。
  setup.mode = GameMode::SinglePlayer;
  setup.players = {{1, 25, {6, 2, 2, 2, 1}, {2}}};
  assert(battle.StartBattle(setup).IsOk());
  PlayAt(battle, 2, 101);
  PlayAt(battle, 2, 101);  // 46 - 24 = 22
  assert(battle.SubmitEndTurn(1).IsOk());
  PlayAt(battle, 6, 101);
  PlayAt(battle, 2, 101);  // 22 - (2 + 12 - 8) = 16，反伤 6
  assert(battle.SubmitEndTurn(1).IsOk());
  PlayAt(battle, 2, 101);
  assert(battle.SubmitEndTurn(1).IsOk());
  s = battle.GetSnapshot();
  assert(s.players[0].hp == 3 && s.enemies[0].hp == 4 && s.enemies[0].block == 8);
  PlayAt(battle, 2, 101);
  s = battle.GetSnapshot();
  assert(s.phase == BattlePhase::Defeat && s.players[0].hp == 0 && s.enemies[0].hp == 0);
}

void TestRitualAndSpawn() {
  BattleSetup setup;
  setup.enemy_kinds = {TidePriestEnemy::kKind, TideSpawnEnemy::kKind,
                       TideSpawnEnemy::kKind};
  setup.players = {{1, 48, {2, 2, 2, 2, 2}, {2}}};
  BattleManager battle;
  const auto start = [&]() {
    assert(battle.StartBattle(setup).IsOk());
    assert(battle.SubmitEndTurn(1).IsOk());
    assert(battle.SubmitEndTurn(1).IsOk());
    const auto s = battle.GetSnapshot();
    assert(s.round == 3 && s.players[0].hp == 27);
    assert(s.enemies[0].intent.value == 18 && s.enemies[0].intent.sacrifices.size() == 2);
    assert(s.enemies[1].intent.skip_action && s.enemies[2].intent.skip_action);
  };
  for (int kills : {0, 1, 2}) {
    start();
    for (int i = 0; i < kills; ++i) {
      PlayAt(battle, 2, 102 + i);
    }
    const int damage = kills == 0 ? 18 : (kills == 1 ? 11 : 0);
    const auto preview = battle.GetSnapshot().enemies[0].intent;
    assert(preview.value == damage && preview.skip_action == (kills == 2));
    assert(battle.SubmitEndTurn(1).IsOk());
    const auto s = battle.GetSnapshot();
    assert(s.players[0].hp == 27 - damage);
    assert(s.enemies[1].hp == 0 && s.enemies[2].hp == 0);
    assert(s.round == 4 && s.enemies[0].intent.value == 4);
    const auto events = battle.TakeEvents();
    assert(std::count_if(events.begin(), events.end(), [](const BattleEvent& event) {
      return event.type == BattleEventType::EntityDeath;
    }) == 2);
  }

  // 祭司先死，幼体当轮立刻恢复正常攻击。
  assert(battle.StartBattle(setup).IsOk());
  PlayAt(battle, 2, 101);
  PlayAt(battle, 2, 101);
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(1).IsOk());
  PlayAt(battle, 2, 101);
  auto s = battle.GetSnapshot();
  assert(s.enemies[0].hp == 0 && !s.enemies[1].intent.skip_action);
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.GetSnapshot().players[0].hp == 21);

  // 祭司排在幼体之前，对比献祭轮 9 层毒未致死和 12 层毒致死。
  setup.players = {{1, 47, {5, 5, 5, 5, 5}, {}}};
  start();
  for (int i = 0; i < 3; ++i) {
    PlayAt(battle, 5, 102);
  }
  // 9 层毒后还剩 1 HP，仍可献祭。
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.GetSnapshot().players[0].hp == 9);
  setup.players[0].character_id = 2;
  setup.players[0].hp = 46;
  assert(battle.StartBattle(setup).IsOk());
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(1).IsOk());
  for (int i = 0; i < 3; ++i) {
    PlayAt(battle, 5, 102);
  }
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.GetSnapshot().players[0].hp == 15);  // 46 - 20 - 11
}

void TestRitualWarning() {
  BattleSetup setup;
  setup.enemy_kinds = {TidePriestEnemy::kKind, TideSpawnEnemy::kKind, TideSpawnEnemy::kKind};
  setup.players = {{1, 48, {2, 2, 2, 2, 2}, {2}}};
  for (int clear_round : {1, 2}) {
    BattleManager battle;
    assert(battle.StartBattle(setup).IsOk());
    if (clear_round == 2) {
      assert(battle.SubmitEndTurn(1).IsOk());
      assert(battle.GetSnapshot().enemies[0].intent.warning == "下轮献祭");
    }
    PlayAt(battle, 2, 102);
    if (clear_round == 2) {
      assert(battle.GetSnapshot().enemies[0].intent.warning == "下轮献祭");
    }
    PlayAt(battle, 2, 103);
    if (clear_round == 1) {
      assert(battle.SubmitEndTurn(1).IsOk());
    }
    const auto s = battle.GetSnapshot();
    const auto& intent = s.enemies[0].intent;
    assert(s.round == 2 && intent.warning.empty());
    assert(intent.value == 4 && intent.target_player_id == 1 && !intent.skip_action);
    TidePriestEnemy priest;
    assert(!priest.OnFormationChanged(s.enemies[0], s));
    assert(battle.SubmitEndTurn(1).IsOk());
    const auto next = battle.GetSnapshot();
    assert(next.players[0].hp == s.players[0].hp - 4);
    assert(next.enemies[0].intent.skip_action && next.enemies[0].intent.sacrifices.empty());
  }
}

void TestEliteSelection() {
  const std::vector<std::vector<int>> lineups = {{5}, {6}, {7, 8, 8}};
  for (unsigned seed = 12345; seed < 12375; ++seed) {
    AdventureManager run(1, seed);
    AdventureManager replay(2, seed);
    const auto& node = run.Route().NodeAt(6);
    assert(node.elite && node.enemy_kinds == lineups[seed % 3]);
    assert(node.enemy_kinds == replay.Route().NodeAt(6).enemy_kinds);
    assert(!run.Route().NodeAt(5).elite);
  }
}

void TestMapAndRewards() {
  MapManager map;
  assert(map.AllNodes().size() == 8);
  assert(map.CurrentNode().title == "雾港码头");
  assert(map.NodeAt(6).title == "守望哨站");
  assert(map.NodeAt(7).title == "断钟尖塔");
  assert(map.CurrentNode().id == 0 &&
      map.CurrentNode().type == NodeType::Start);
  assert(map.CanEnter(1) && map.CanEnter(2));
  assert(!map.CanEnter(3) && !map.CanEnter(4) && !map.CanEnter(7));
  assert(!map.CanEnter(-1) && !map.CanEnter(99));
  assert(!map.Enter(3));
  assert(map.CurrentNode().id == 0);

  bool threw = false;
  try {
    static_cast<void>(map.NodeAt(99));
  } catch (const std::out_of_range&) {
    threw = true;
  }
  assert(threw);

  // 种子确定性发牌测试
  const auto offers_a = reward_manager::GetCardOffers(42, 1);
  const auto offers_b = reward_manager::GetCardOffers(42, 1);
  assert(offers_a.size() == 3);
  assert(offers_a == offers_b);
  assert(offers_a[0] != offers_a[1] && offers_a[1] != offers_a[2] &&
         offers_a[0] != offers_a[2]);

  std::vector<CardId> deck = {1, 3};
  assert(!reward_manager::TakeCard(999, offers_a, deck));
  assert(deck.size() == 2);
  assert(reward_manager::TakeCard(offers_a[1], offers_a, deck));
  assert(deck.size() == 3 && deck.back() == offers_a[1]);

  // 营地遗物去重过滤
  const auto camp_all = reward_manager::GetAvailableCampRelics({1, 2});
  assert(camp_all.size() == 2);
  const auto camp_one = reward_manager::GetAvailableCampRelics({1, 2, 3});
  assert(camp_one.size() == 1 && camp_one[0] == 4);
}

void TestAdventureAllFourRoutesAndEdgeCases() {
  // 非法角色与非法依赖注入配置抛出 std::invalid_argument
  bool threw_bad_role = false;
  try {
    AdventureManager bad_run(99, 1);
    static_cast<void>(bad_run);
  } catch (const std::invalid_argument&) {
    threw_bad_role = true;
  }
  assert(threw_bad_role);

  bool threw_bad_setup = false;
  try {
    PlayerSetup bad_hero{1, 60, {1}, {1}};
    AdventureManager bad_di(bad_hero, 48, 1);
    static_cast<void>(bad_di);
  } catch (const std::invalid_argument&) {
    threw_bad_setup = true;
  }
  assert(threw_bad_setup);

  // 营地回血上限截断 + 未结束快照忽略验证
  {
    PlayerSetup injected_hero{1, 44, {1, 3, 3}, {1, 2}};
    AdventureManager cap_run(injected_hero, 48, 5);
    BattleSetup s;
    assert(cap_run.EnterNode(1, s));
    BattleSnapshot unfinished;
    unfinished.phase = BattlePhase::PlayerTurn;
    unfinished.players.push_back(MakePlayer(1, 10, 48));
    cap_run.FinishBattle(unfinished);
    assert(cap_run.Step() == AdventureStep::Battle && cap_run.Hero().hp == 44);
    unfinished.phase = BattlePhase::Victory;
    unfinished.players[0].hp = 44;
    cap_run.FinishBattle(unfinished);
    assert(cap_run.SkipReward());
    assert(cap_run.EnterNode(3, s));
    cap_run.FinishBattle(unfinished);
    assert(cap_run.SkipReward());
    assert(cap_run.EnterNode(4, s));
    for (int amount : {-1, 0, 1, 11, 13, 99}) {
      assert(!cap_run.ChooseCampHeal(amount));
      assert(cap_run.Step() == AdventureStep::Camp && cap_run.Hero().hp == 44);
    }
    assert(cap_run.ChooseCampHeal(12));
    assert(cap_run.Hero().hp == 48);  // 44 + 12 截断至最大生命 48
  }

  // 遍历全部 4 条分支路线：{1, 2} × {5, 6}
  int route_index = 0;
  for (NodeId branch1 : {1, 2}) {
    for (NodeId branch2 : {5, 6}) {
      const int role_id = (route_index % 2 == 0) ? 1 : 2;
      const unsigned seed = 100u + static_cast<unsigned>(route_index);
      AdventureManager run(role_id, seed);
      assert(run.Step() == AdventureStep::Map);
      assert(run.Seed() == seed);
      assert(run.Hero().deck.size() == 10);
      assert(run.Hero().relics == (std::vector<RelicId>{1, 2}));
      assert(run.MaxHp() == (role_id == 1 ? 47 : 46));

      BattleSetup setup;
      // 拒绝跳关与非法营地/奖励调用
      assert(!run.EnterNode(3, setup));
      assert(!run.ChooseCampHeal());
      assert(!run.TakeRewardCard(2));
      assert(!run.SkipReward());

      // 第 1 战（分支一）
      assert(run.EnterNode(branch1, setup));
      assert(run.Step() == AdventureStep::Battle);
      assert(setup.mode == GameMode::SinglePlayer);
      assert(setup.players.size() == 1 &&
             setup.players[0].deck == run.Hero().deck);
      assert(setup.enemy_kinds == run.Route().NodeAt(branch1).enemy_kinds);

      auto expected_deck = run.Hero().deck;
      BattleSnapshot win_snap;
      win_snap.phase = BattlePhase::Victory;
      win_snap.players.push_back(MakePlayer(1, 30, run.MaxHp()));

      run.FinishBattle(win_snap);
      assert(run.Step() == AdventureStep::Reward);
      assert(run.Hero().hp == 30);
      const auto offers1 = run.CurrentRewardOffers();
      assert(offers1.size() == 3);
      assert(!run.TakeRewardCard(999));
      assert(run.TakeRewardCard(offers1[0]));
      assert(!run.TakeRewardCard(offers1[0]));  // 防止重复领奖
      expected_deck.push_back(offers1[0]);
      assert(run.Hero().deck == expected_deck);
      assert(run.Step() == AdventureStep::Map);

      // 第 2 战（节点 3：潮汐码头双敌战）
      assert(!run.EnterNode(4, setup));
      assert(run.EnterNode(3, setup));
      assert(setup.players[0].hp == 30);
      assert(setup.players[0].deck == expected_deck);
      assert(setup.enemy_kinds == (std::vector<int>{1, 2}));

      win_snap.players[0].hp = 24;
      run.FinishBattle(win_snap);
      assert(run.Step() == AdventureStep::Reward);
      if (route_index % 2 == 0) {
        const auto offers2 = run.CurrentRewardOffers();
        assert(run.TakeRewardCard(offers2[1]));
        expected_deck.push_back(offers2[1]);
      } else {
        assert(run.SkipReward());
      }
      assert(run.Step() == AdventureStep::Map);

      // 节点 4：灯塔营地（偶数路线测试回血上限，奇数路线测试领取遗物）
      assert(run.EnterNode(4, setup));
      assert(run.Step() == AdventureStep::Camp);
      if (route_index % 2 == 0) {
        assert(run.ChooseCampHeal(12));
        assert(run.Hero().hp == 36);
        assert(!run.ChooseCampHeal(12));  // 离开营地后不能再回血
      } else {
        const auto relics = run.AvailableCampRelics();
        assert(relics.size() == 2);
        assert(!run.ChooseCampRelic(1));  // 已拥有遗物拒绝
        assert(run.ChooseCampRelic(3));
        assert(run.Hero().relics == (std::vector<RelicId>{1, 2, 3}));
      }
      assert(run.Step() == AdventureStep::Map);

      // 第 3 战（分支二）
      assert(!run.EnterNode(7, setup));
      assert(run.EnterNode(branch2, setup));
      assert(setup.players[0].deck == expected_deck);
      assert(run.Route().CurrentNode().elite == (branch2 == 6));
      if (branch2 == 6) {
        assert(setup.enemy_kinds == run.Route().NodeAt(branch2).enemy_kinds);
        auto lost = run;
        auto defeat = win_snap;
        defeat.phase = BattlePhase::Defeat;
        lost.FinishBattle(defeat);
        assert(lost.Step() == AdventureStep::Lost && !lost.ChooseCampHeal());
      }
      win_snap.players[0].hp = 28;
      run.FinishBattle(win_snap);
      assert(run.Step() == AdventureStep::Reward);
      if (branch2 == 6 && branch1 == 2) {
        const auto chosen = run.CurrentRewardOffers().front();
        assert(run.TakeRewardCard(chosen));
        expected_deck.push_back(chosen);
      } else {
        assert(run.SkipReward());
      }
      assert(run.CurrentRewardOffers().empty() && !run.SkipReward());
      if (branch2 == 6) {
        assert(run.Step() == AdventureStep::PotionReward &&
               run.CurrentPotionOffer() >= 1 && run.CurrentPotionOffer() <= 3);
        assert(!run.EnterNode(7, setup) && !run.ChooseCampHeal());
        if (branch1 == 1) {
          assert(run.TakePotion(0));
          assert(run.Hero().potions[0] >= 1 && run.Hero().potions[1] == 0);
        } else {
          assert(run.SkipPotion());
          assert(run.Hero().potions == (PotionSlots{0, 0, 0}));
        }
        assert(!run.SkipPotion() && run.CurrentPotionOffer() == 0);
        assert(run.Step() == AdventureStep::Camp && !run.EnterNode(7, setup));
        assert(!run.ChooseCampHeal(99) && !run.ChooseCampRelic(3));
        if (branch1 == 1) {
          assert(run.ChooseCampHeal() && run.Hero().hp == 40);
        } else {
          assert(run.ChooseCampRelic(4) && run.Hero().relics.back() == 4);
        }
      }
      assert(run.Step() == AdventureStep::Map);
      assert(!run.ChooseCampHeal() && !run.ChooseCampRelic(4));

      // 第 4 战（节点 7：首领断钟守卫）
      assert(run.EnterNode(7, setup));
      assert(setup.enemy_kinds == (std::vector<int>{4}));
      assert(setup.players[0].deck == expected_deck);
      assert(setup.players[0].hp == run.Hero().hp);
      assert(setup.players[0].relics == run.Hero().relics);
      win_snap.players[0].hp = 19;
      run.FinishBattle(win_snap);
      assert(run.Step() == AdventureStep::Won);
      assert(run.Hero().hp == 19);
      assert(!run.EnterNode(7, setup));

      ++route_index;
    }
  }

  // 战败分支验证
  AdventureManager defeat_run(2, 77);
  BattleSetup setup;
  assert(defeat_run.EnterNode(1, setup));
  BattleSnapshot lose_snap;
  lose_snap.phase = BattlePhase::Defeat;
  lose_snap.players.push_back(MakePlayer(1, 0, 40));
  defeat_run.FinishBattle(lose_snap);
  assert(defeat_run.Step() == AdventureStep::Lost);
  assert(defeat_run.Hero().hp == 0);
  assert(!defeat_run.EnterNode(3, setup));
}

// 真实三模块联调测试 A：AdventureManager × BattleManager × Cards/Character 单机跨战闭环
void TestSoloCampaignRealBattleIntegration() {
  AdventureManager run(1, 2026);
  BattleSetup setup1;
  assert(run.EnterNode(1, setup1));  // 盐井：凝胶史莱姆 (22 HP)

  BattleManager battle;
  assert(battle.StartBattle(setup1).IsOk());
  for (int guard = 0; guard < 30 && !battle.IsFinished(); ++guard) {
    bool played_any = true;
    while (played_any && !battle.IsFinished()) {
      played_any = false;
      const auto snap = battle.GetSnapshot();
      const auto& me = snap.players[0];
      for (const auto& card_snap : me.hand) {
        const auto card = card_factory::Create(card_snap.card_id);
        const auto& info = card->Info();
        if (me.energy < info.cost) {
          continue;
        }
        EntityId target = 0;
        if (info.target == TargetType::SingleEnemy) {
          target = 101;
        } else if (info.target == TargetType::Self ||
                   info.target == TargetType::AllyOrSelf) {
          target = 1;
        }
        if (battle.SubmitPlayCard({1, card_snap.instance_id, target, 0})
                .IsOk()) {
          played_any = true;
          break;
        }
      }
    }
    if (!battle.IsFinished()) {
      assert(battle.SubmitEndTurn(1).IsOk());
    }
  }

  const auto final_snap = battle.GetSnapshot();
  assert(final_snap.phase == BattlePhase::Victory);
  assert(final_snap.players[0].hp > 0);

  // 战后回传真实快照 → 继承剩余 HP → 选牌入永久牌组 → 进入第 2 场双敌真战
  run.FinishBattle(final_snap);
  assert(run.Step() == AdventureStep::Reward);
  assert(run.Hero().hp == final_snap.players[0].hp);
  const auto offers = run.CurrentRewardOffers();
  assert(offers.size() == 3);
  const CardId picked = offers[0];
  assert(run.TakeRewardCard(picked));
  assert(run.Hero().deck.size() == 11);
  assert(run.Hero().deck.back() == picked);

  BattleSetup setup2;
  assert(run.EnterNode(3, setup2));  // 潮汐码头：史莱姆 + 灰袍祭司
  assert(setup2.players[0].hp == final_snap.players[0].hp);
  assert(setup2.players[0].deck.size() == 11);
  assert(battle.StartBattle(setup2).IsOk());
  const auto snap2 = battle.GetSnapshot();
  assert(snap2.enemies.size() == 2);
  assert(snap2.players[0].hp == final_snap.players[0].hp);
  assert(snap2.players[0].hand.size() +
             static_cast<std::size_t>(snap2.players[0].draw_count) ==
         11);
}

// 真实三模块联调测试 B：真实战斗中 Boss 断钟守卫本回合跌破半血即时变招与执行
void TestRealBattleBossMidTurnEnrage() {
  BattleSetup setup;
  setup.mode = GameMode::SinglePlayer;
  setup.players.push_back({1, 48, {2, 2, 2, 2, 2}, {1, 2}});  // 全重击(12伤) + 护符/引火石
  setup.enemy_kinds = {4};  // 断钟守卫 44 HP
  setup.seed = 9;

  BattleManager battle;
  assert(battle.StartBattle(setup).IsOk());
  auto snap = battle.GetSnapshot();
  assert(snap.enemies[0].hp == 44);
  assert(!snap.enemies[0].enraged);
  assert(snap.enemies[0].intent.type == IntentType::Attack &&
         snap.enemies[0].intent.value == 6);

  // 第 1 张重击（2费，引火石返 1 费 → 剩 2 费；Boss 44 → 32 HP > 22，未狂暴）
  assert(battle.SubmitPlayCard({1, snap.players[0].hand[0].instance_id, 101, 0})
             .IsOk());
  snap = battle.GetSnapshot();
  assert(snap.enemies[0].hp == 32 && !snap.enemies[0].enraged);
  assert(snap.enemies[0].intent.type == IntentType::Attack &&
         snap.enemies[0].intent.value == 6);

  // 第 2 张重击（2费 → 剩 0 费；Boss 32 → 20 HP <= 22，当回合立即刷新为狂暴重击 10！）
  assert(battle.SubmitPlayCard({1, snap.players[0].hand[0].instance_id, 101, 0})
             .IsOk());
  snap = battle.GetSnapshot();
  assert(snap.enemies[0].hp == 20 && snap.enemies[0].enraged);
  assert(snap.enemies[0].intent.type == IntentType::BuffAttack &&
         snap.enemies[0].intent.value == 10);

  // 结束回合：Boss 实际打出刷新后的 10 点伤害（开场 4 盾抵扣后扣 6 HP → 41/47）
  assert(battle.SubmitEndTurn(1).IsOk());
  snap = battle.GetSnapshot();
  assert(snap.round == 2);
  assert(snap.players[0].hp == 41);
}

void TestCoopBossTarget() {
  for (PlayerId actor : {1, 2}) {
    BattleSetup setup;
    setup.mode = GameMode::Cooperative;
    setup.players = {{1, 48, {2, 2, 2, 2, 2}, {2}}, {2, 40, {2, 2, 2, 2, 2}, {2}}};
    setup.enemy_kinds = {BossEnemy::kKind};
    BattleManager battle;
    assert(battle.StartBattle(setup).IsOk());
    if (actor == 2) assert(battle.SubmitEndTurn(1).IsOk());
    const auto hit = [&](PlayerId id) {
      const auto s = battle.GetSnapshot();
      assert(battle.SubmitPlayCard({id, s.players[id - 1].hand[0].instance_id, 101, 0}).IsOk());
    };
    hit(actor);
    hit(actor);
    const auto boss = battle.GetSnapshot().enemies.front();
    assert(boss.hp == 20 && boss.enraged && boss.intent.value == 10);
    assert(boss.intent.target_player_id == actor);
    if (actor == 1) {
      assert(battle.SubmitEndTurn(1).IsOk());
      hit(2);
      assert(battle.GetSnapshot().enemies[0].intent.target_player_id == 1);
    }
    assert(battle.SubmitEndTurn(2).IsOk());
    const auto after = battle.GetSnapshot();
    assert(after.players[0].hp == (actor == 1 ? 37 : 47));
    assert(after.players[1].hp == (actor == 2 ? 30 : 40));
    const auto events = battle.TakeEvents();
    assert(std::count_if(events.begin(), events.end(), [](const BattleEvent& e) {
      return e.type == BattleEventType::BossEnrage;
    }) == 1);
  }
}

void TestFullHealthRest() {
  for (bool exhausted : {false, true}) {
    PlayerSetup hero{1, 48, {1, 3}, {1, 2}};
    if (exhausted) hero.relics = {1, 2, 3, 4};
    AdventureManager run(hero, 48, 12345);
    BattleSetup setup;
    BattleSnapshot win;
    win.phase = BattlePhase::Victory;
    win.players.push_back(MakePlayer(1, 48, 48));
    for (int node : {1, 3, 4, 6}) {
      assert(run.EnterNode(node, setup));
      if (node != 4) {
        run.FinishBattle(win);
        assert(run.SkipReward());
      }
      if (node == 6) {
        assert(run.Step() == AdventureStep::PotionReward);
        assert(run.SkipPotion());
      }
      if (node == 4 || node == 6) {
        assert(run.ChooseCampHeal() == exhausted);
        if (!exhausted) {
          assert(run.Step() == AdventureStep::Camp);
          assert(run.ChooseCampRelic(node == 4 ? 3 : 4));
        }
        assert(run.Step() == AdventureStep::Map && run.Hero().hp == 48);
        assert(!run.ChooseCampHeal());
      }
    }
  }
}

// 1219 版设计 1.5 的默认双人阵容，直接使用角色工厂的初始牌组。
void TestDefaultCoopEncounter() {
  BattleSetup setup;
  setup.mode = GameMode::Cooperative;
  setup.players = {{1, 48, {}, {1, 2, 4}}, {2, 40, {}, {1, 2, 3}}};
  setup.enemy_kinds = {SlimeEnemy::kKind, CultistEnemy::kKind};
  BattleManager battle;
  assert(battle.StartBattle(setup).IsOk());
  const auto first = battle.GetSnapshot();
  assert(first.enemies[0].intent.target_player_id == 1);
  assert(first.enemies[1].intent.target_player_id == 1);
  assert(first.enemies[1].intent.type == IntentType::PoisonAttack);
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(2).IsOk());
  const auto second = battle.GetSnapshot();
  // 开场 4 盾，加守夜徽章 3 盾，承受 5+4 攻击后再结算 2 点毒伤（47 - 4 = 43）。
  assert(second.players[0].hp == 43 && second.players[0].poison == 1);
  assert(second.players[1].hp == 40);
  assert(second.enemies[0].intent.target_player_id == 2);
  assert(second.enemies[1].intent.target_player_id == 1);
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(2).IsOk());
  const auto third = battle.GetSnapshot();
  assert(third.enemies[1].intent.type == IntentType::Defend);
  assert(third.enemies[1].intent.value == 7);

  // 两名敌人都锁定 P1，第一击致死后，第二击实际落到存活的 P2。
  setup.players[0].hp = 5;
  setup.players[0].relics.clear();
  setup.players[1].relics.clear();
  setup.enemy_kinds = {SlimeEnemy::kKind, SlimeEnemy::kKind};
  assert(battle.StartBattle(setup).IsOk());
  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(2).IsOk());
  const auto redirected = battle.GetSnapshot();
  assert(redirected.players[0].hp == 0 && redirected.players[1].hp == 35);
  assert(redirected.active_player_id == 2);
  assert(redirected.enemies[0].intent.target_player_id == 2);
  assert(redirected.enemies[1].intent.target_player_id == 2);
}

// 真实三模块联调测试 C：双人合作下敌人目标轮换与群体 AOE 实战验证
void TestRealCoopMultiEnemyAndAoe() {
  BattleSetup setup;
  setup.mode = GameMode::Cooperative;
  setup.players.push_back({1, 48, {3, 3, 3, 3, 3}, {1, 4}});  // P1 战士：开场4盾 + 回合末3盾
  setup.players.push_back({2, 40, {5, 5, 5, 5, 5}, {1, 3}});  // P2 毒术师：开场4盾
  setup.enemy_kinds = {1, 3};  // 史莱姆(5伤轮换) + 雾港幽影(奇数轮全体AOE 4)
  setup.seed = 15;

  BattleManager battle;
  assert(battle.StartBattle(setup).IsOk());
  auto snap = battle.GetSnapshot();
  assert(snap.enemies[0].intent.target_player_id == 1);
  assert(snap.enemies[1].intent.type == IntentType::AoeAttack &&
         snap.enemies[1].intent.value == 4);

  assert(battle.SubmitEndTurn(1).IsOk());
  assert(battle.SubmitEndTurn(2).IsOk());

  snap = battle.GetSnapshot();
  assert(snap.round == 2);
  // P1: 7 盾吃 5+4=9 伤 → 45 HP；P2: 4 盾吃 AOE 4 伤 → 40 HP
  assert(snap.players[0].hp == 45);
  assert(snap.players[1].hp == 40);
  // 第 2 轮史莱姆切换瞄准 P2，雾港幽影切换为重击 7
  assert(snap.enemies[0].intent.target_player_id == 2);
  assert(snap.enemies[1].intent.type == IntentType::Attack &&
         snap.enemies[1].intent.value == 7);
}

// 随机地图：10000 组种子不变量压测、确定性、拓扑多样性与校验器负例验证
void TestProceduralMap10000SeedsAndDeterminism() {
  // 1. 经典 8 节点图也应通过全部校验不变量
  const auto classic_report =
      map_validator::Validate(map_generator::BuildClassicChapter1(12345));
  assert(classic_report.ok);

  // 2. 负例校验：交叉边、漏营地、死路与连续精英必须被拦截
  {
    auto bad_cross = map_generator::BuildClassicChapter1(1);
    bad_cross[1].next_nodes = {5};  // 制造层间/跨轨异常
    bad_cross[2].next_nodes = {4};
    auto r = map_validator::Validate(bad_cross);
    assert(!r.ok);

    std::vector<MapNode> crossing_map = {
        {0, "S", NodeType::Start, {}, {1, 2}, false, 0, 0},
        {1, "A", NodeType::Battle, {1}, {4}, false, 1, 0},
        {2, "B", NodeType::Battle, {1}, {3}, false, 1, 1},
        {3, "C", NodeType::Camp, {}, {5}, false, 2, 0},
        {4, "D", NodeType::Camp, {}, {5}, false, 2, 1},
        {5, "E", NodeType::Boss, {4}, {}, false, 3, 0},
    };
    assert(!map_validator::Validate(crossing_map).ok);

    std::vector<MapNode> no_camp_bypass = {
        {0, "S", NodeType::Start, {}, {1, 2}, false, 0, 0},
        {1, "Camp", NodeType::Camp, {}, {3}, false, 1, 0},
        {2, "Skip", NodeType::Battle, {1}, {3}, false, 1, 1},
        {3, "Boss", NodeType::Boss, {4}, {}, false, 2, 0},
    };
    const auto r_camp = map_validator::Validate(no_camp_bypass);
    assert(!r_camp.ok && r_camp.missing_camp_path_count > 0);

    std::vector<MapNode> consecutive_elite = {
        {0, "S", NodeType::Start, {}, {1, 2}, false, 0, 0},
        {1, "Camp", NodeType::Camp, {}, {3}, false, 1, 0},
        {2, "Camp2", NodeType::Camp, {}, {3}, false, 1, 1},
        {3, "E1", NodeType::Battle, {5}, {4}, true, 2, 0},
        {4, "E2", NodeType::Battle, {6}, {5}, true, 3, 0},
        {5, "Boss", NodeType::Boss, {4}, {}, false, 4, 0},
    };
    const auto r_elite = map_validator::Validate(consecutive_elite);
    assert(!r_elite.ok && r_elite.consecutive_elite_edges > 0);
  }

  // 3. 10000 组随机种子全通过不变量 + 含奇遇/营地/精英/首领 + 拓扑多样性
  std::unordered_set<std::string> signatures;
  for (unsigned seed = 0; seed < 10000; ++seed) {
    const auto nodes = map_generator::GenerateChapter1(seed);
    const auto report = map_validator::Validate(nodes);
    assert(report.ok);

    bool has_event = false;
    bool has_camp = false;
    bool has_elite = false;
    for (const auto& node : nodes) {
      if (node.type == NodeType::Event) has_event = true;
      if (node.type == NodeType::Camp) has_camp = true;
      if (node.elite) has_elite = true;
    }
    assert(has_event && has_camp && has_elite);
    assert(nodes.front().type == NodeType::Start);
    assert(nodes.back().type == NodeType::Boss);

    if (seed < 200) {
      std::string sig = std::to_string(nodes.size()) + ":";
      for (const auto& node : nodes) {
        sig += std::to_string(static_cast<int>(node.type)) + "(" +
               std::to_string(node.next_nodes.size()) + ")";
      }
      signatures.insert(sig);
    }
  }
  assert(signatures.size() >= 10);

  // 4. 同一种子两次构造完全确定一致
  MapManager map_a(202605, MapMode::Procedural);
  MapManager map_b(202605, MapMode::Procedural);
  assert(map_a.Mode() == MapMode::Procedural);
  assert(map_a.AllNodes().size() == map_b.AllNodes().size());
  for (std::size_t i = 0; i < map_a.AllNodes().size(); ++i) {
    assert(map_a.AllNodes()[i].type == map_b.AllNodes()[i].type);
    assert(map_a.AllNodes()[i].next_nodes == map_b.AllNodes()[i].next_nodes);
    assert(map_a.AllNodes()[i].enemy_kinds == map_b.AllNodes()[i].enemy_kinds);
    assert(map_a.AllNodes()[i].layer == map_b.AllNodes()[i].layer);
    assert(map_a.AllNodes()[i].lane == map_b.AllNodes()[i].lane);
  }
}

// 原创随机事件策略边界、单份移除、状态机幂等性与真战 -20% 敌血联动验证
void TestRandomEventsAndBattleIntegration() {
  // 1. 沉船遗宝：血量 <= 6 拒绝且无副作用；血量 7 成功扣血获遗物；全遗物禁用；回血上限截断
  {
    auto ev = event_factory::Create(ShipwreckEvent::kId);
    assert(ev != nullptr);

    PlayerSetup low_hp{1, 6, {1, 1, 3, 3, 2}, {1, 2}};
    const auto snap_low = ev->BuildSnapshot(11, low_hp, 48);
    assert(!snap_low.options[0].enabled);
    const auto res_reject = ev->ResolveOption(0, snap_low, low_hp, 48);
    assert(!res_reject.applied && low_hp.hp == 6 && low_hp.relics.size() == 2);

    PlayerSetup ok_hp{1, 7, {1, 1, 3, 3, 2}, {1, 2}};
    const auto snap_ok = ev->BuildSnapshot(11, ok_hp, 48);
    assert(snap_ok.options[0].enabled && snap_ok.offered_relic_id != 0);
    const auto res_ok = ev->ResolveOption(0, snap_ok, ok_hp, 48);
    assert(res_ok.applied && ok_hp.hp == 1 && ok_hp.relics.size() == 3 &&
           ok_hp.relics.back() == snap_ok.offered_relic_id);

    // 有空药水槽（下标 1）时：选项 1 确定性赠送锁存药水至首个空槽，不改生命与其他槽位
    PlayerSetup with_empty_slot{
        1, 40, {1, 1, 3, 3, 2}, {1, 2, 3, 4}, {1, 0, 2}};
    const auto snap_potion = ev->BuildSnapshot(11, with_empty_slot, 48);
    const auto snap_potion_repeat = ev->BuildSnapshot(11, with_empty_slot, 48);
    assert(!snap_potion.options[0].enabled);
    assert(snap_potion.offered_potion_id >= 1 &&
           snap_potion.offered_potion_id <= 3);
    assert(snap_potion.offered_potion_id ==
           snap_potion_repeat.offered_potion_id);
    const auto res_potion =
        ev->ResolveOption(1, snap_potion, with_empty_slot, 48);
    assert(res_potion.applied && with_empty_slot.hp == 40);
    assert(with_empty_slot.potions ==
           (PotionSlots{1, snap_potion.offered_potion_id, 2}));

    // 3 格药水槽全满时：选项 1 优雅降级为安全回血 +6（截断至生命上限）且保留原有药水
    PlayerSetup full_potions{1, 45, {1, 1, 3, 3, 2}, {1, 2, 3, 4}, {1, 2, 3}};
    const auto snap_full = ev->BuildSnapshot(11, full_potions, 48);
    assert(!snap_full.options[0].enabled);
    const auto res_heal = ev->ResolveOption(1, snap_full, full_potions, 48);
    assert(res_heal.applied && full_potions.hp == 48);
    assert(full_potions.potions == (PotionSlots{1, 2, 3}));

    // 满槽且满血时也能安全结算，不溢出生命上限
    const auto res_full_hp = ev->ResolveOption(1, snap_full, full_potions, 48);
    assert(res_full_hp.applied && full_potions.hp == 48);
    assert(full_potions.potions == (PotionSlots{1, 2, 3}));
  }

  // 2. 迷雾商人：以旧换新仅换 1 张基础牌；精简仅删 1 张；5 张下限拒绝且无副作用
  {
    auto ev = event_factory::Create(MistMerchantEvent::kId);
    assert(ev != nullptr);

    PlayerSetup hero{1, 40, {1, 1, 1, 3, 3, 2}, {1, 2}};
    const auto snap = ev->BuildSnapshot(77, hero, 48);
    assert(snap.options[0].enabled && snap.options[1].enabled);
    const auto res_trade = ev->ResolveOption(0, snap, hero, 48);
    assert(res_trade.applied && hero.deck.size() == 6);
    assert(std::count(hero.deck.begin(), hero.deck.end(), 1) == 2);
    assert(hero.deck.back() == snap.offered_card_id);

    const auto snap_purge = ev->BuildSnapshot(77, hero, 48);
    assert(snap_purge.options[1].enabled);
    const auto res_purge = ev->ResolveOption(1, snap_purge, hero, 48);
    assert(res_purge.applied && hero.deck.size() == 5);
    assert(std::count(hero.deck.begin(), hero.deck.end(), 1) == 1);

    // 刚好 5 张牌时，精简选项禁用并拒绝，牌组不受污染
    const auto snap_min = ev->BuildSnapshot(77, hero, 48);
    assert(!snap_min.options[1].enabled);
    const auto res_min = ev->ResolveOption(1, snap_min, hero, 48);
    assert(!res_min.applied && hero.deck.size() == 5);
  }

  // 3. 被诅咒的灯塔：满血拒绝饮水；受伤饮水回血截断 + 混入 1 张打击；敲钟返回 20% 削弱
  {
    auto ev = event_factory::Create(CursedLighthouseEvent::kId);
    assert(ev != nullptr);

    PlayerSetup full_hero{1, 48, {1, 3, 3, 2, 2}, {1, 2}};
    const auto snap_full = ev->BuildSnapshot(5, full_hero, 48);
    assert(!snap_full.options[0].enabled);
    assert(!ev->ResolveOption(0, snap_full, full_hero, 48).applied);

    PlayerSetup hurt_hero{1, 40, {1, 3, 3, 2, 2}, {1, 2}};
    const auto snap_hurt = ev->BuildSnapshot(5, hurt_hero, 48);
    assert(snap_hurt.options[0].enabled);
    const auto res_well = ev->ResolveOption(0, snap_hurt, hurt_hero, 48);
    assert(res_well.applied && hurt_hero.hp == 48 &&
           hurt_hero.deck.size() == 6 && hurt_hero.deck.back() == 1);

    const auto res_bell = ev->ResolveOption(1, snap_hurt, hurt_hero, 48);
    assert(res_bell.applied && res_bell.next_battle_enemy_hp_penalty == 20);
  }

  // 4. 完整状态机 + 真战联调：寻找包含「被诅咒的灯塔」的随机图种子并验证一次性 -20% 敌血生效与清零
  bool tested_lighthouse_flow = false;
  for (unsigned seed = 1; seed < 500 && !tested_lighthouse_flow; ++seed) {
    AdventureManager run(1, seed, MapMode::Procedural);
    for (NodeId next_id : run.Route().CurrentNode().next_nodes) {
      if (run.Route().NodeAt(next_id).type != NodeType::Event) {
        continue;
      }
      BattleSetup setup;
      assert(run.EnterNode(next_id, setup));
      assert(run.Step() == AdventureStep::Event);
      assert(run.CurrentEvent().has_value());
      if (run.CurrentEvent()->event_id != CursedLighthouseEvent::kId) {
        break;
      }
      // 满血选 0 必须被拒绝且留在 Event 阶段
      std::string fb;
      assert(!run.ChooseEventOption(0, &fb));
      assert(run.Step() == AdventureStep::Event && !fb.empty());

      // 选 1 敲响古钟：返回 Map、CurrentEvent 清空、禁止重复结算
      assert(run.ChooseEventOption(1, &fb));
      assert(run.Step() == AdventureStep::Map);
      assert(!run.CurrentEvent().has_value());
      assert(run.PendingEnemyHpPenaltyPercent() == 20);
      assert(!run.ChooseEventOption(2, &fb));

      // 沿路线找到第一场战斗（若中间经过其他事件/营地，削弱应保留到真正进战斗时消耗）
      BattleSetup first_battle;
      bool entered_battle = false;
      while (!entered_battle && run.Step() == AdventureStep::Map) {
        const auto& nexts = run.Route().CurrentNode().next_nodes;
        assert(!nexts.empty());
        NodeId pick = nexts.front();
        for (NodeId cand : nexts) {
          if (run.Route().NodeAt(cand).type == NodeType::Battle ||
              run.Route().NodeAt(cand).type == NodeType::Boss) {
            pick = cand;
            break;
          }
        }
        assert(run.EnterNode(pick, first_battle));
        if (run.Step() == AdventureStep::Battle) {
          entered_battle = true;
        } else if (run.Step() == AdventureStep::Event) {
          assert(run.ChooseEventOption(2));
        } else if (run.Step() == AdventureStep::Camp) {
          assert(run.ChooseCampRelic(run.AvailableCampRelics().front()));
        }
      }
      assert(entered_battle);
      assert(first_battle.enemy_hp_penalty_percent == 20);
      assert(run.PendingEnemyHpPenaltyPercent() == 0);  // 已一次性消耗

      BattleManager battle;
      assert(battle.StartBattle(first_battle).IsOk());
      const auto snap = battle.GetSnapshot();
      assert(!snap.enemies.empty());
      const auto tier_of = [](int kind) {
        if (kind == BossEnemy::kKind) return EnemyTier::Boss;
        if (enemy_factory::IsElite(kind) || kind == TideSpawnEnemy::kKind) {
          return EnemyTier::Elite;
        }
        return EnemyTier::Mob;
      };
      for (std::size_t i = 0; i < snap.enemies.size(); ++i) {
        const int kind = first_battle.enemy_kinds[i];
        const auto base_enemy = enemy_factory::Create(kind);
        const int expected_hp = difficulty_config::ScaleEnemyHp(
            base_enemy->MaxHp(), tier_of(kind), first_battle.difficulty,
            first_battle.mode, 20);
        assert(snap.enemies[i].max_hp == expected_hp);
        assert(snap.enemies[i].hp == expected_hp);
      }

      // 默认 penalty = 0 时恢复为该难度 100% 血量
      BattleSetup normal_setup = first_battle;
      normal_setup.enemy_hp_penalty_percent = 0;
      assert(battle.StartBattle(normal_setup).IsOk());
      const auto normal_snap = battle.GetSnapshot();
      for (std::size_t i = 0; i < normal_snap.enemies.size(); ++i) {
        const int kind = normal_setup.enemy_kinds[i];
        const auto base_enemy = enemy_factory::Create(kind);
        assert(normal_snap.enemies[i].max_hp ==
               difficulty_config::ScaleEnemyHp(base_enemy->MaxHp(),
                                               tier_of(kind),
                                               normal_setup.difficulty,
                                               normal_setup.mode, 0));
      }

      tested_lighthouse_flow = true;
      break;
    }
  }
  assert(tested_lighthouse_flow);
}

// 难度分级（试玩 / 普通 / 困难）、层级梯度（首领 > 精英 > 小怪）与联机纯血量缩放验证
void TestDifficultyProfilesAndCoopHpScaling() {
  // 1. 难度梯度严格递增，且同难度内严格满足 首领 > 精英 > 小怪
  const auto& p_trial = difficulty_config::GetProfile(Difficulty::Trial);
  const auto& p_normal = difficulty_config::GetProfile(Difficulty::Normal);
  const auto& p_hard = difficulty_config::GetProfile(Difficulty::Hard);
  assert(std::string(p_trial.name) == "试玩");
  assert(std::string(p_normal.name) == "普通");
  assert(std::string(p_hard.name) == "困难");
  for (const auto& prof : difficulty_config::kProfiles) {
    assert(prof.boss.hp_percent > prof.elite.hp_percent &&
           prof.elite.hp_percent > prof.mob.hp_percent);
    assert(prof.boss.damage_percent > prof.elite.damage_percent &&
           prof.elite.damage_percent > prof.mob.damage_percent);
    assert(prof.coop_enemy_hp_percent > 100);
  }
  assert(p_normal.boss.hp_percent > p_trial.boss.hp_percent);
  assert(p_hard.boss.hp_percent > p_normal.boss.hp_percent);

  // 2. 战斗内单机缩放：Boss HP、攻击意图、蓄力打断阈值与变招不重复缩放
  BattleManager battle;
  auto make_solo_boss = [](Difficulty d) {
    BattleSetup s;
    s.mode = GameMode::SinglePlayer;
    s.difficulty = d;
    s.players = {{1, 47, {2, 2, 2, 2, 2}, {1, 2}}};
    s.enemy_kinds = {BossEnemy::kKind};
    s.seed = 42;
    return s;
  };
  assert(battle.StartBattle(make_solo_boss(Difficulty::Trial)).IsOk());
  const auto boss_trial = battle.GetSnapshot().enemies[0];
  assert(boss_trial.max_hp ==
         difficulty_config::ScaleEnemyHp(44, EnemyTier::Boss, Difficulty::Trial,
                                         GameMode::SinglePlayer));
  assert(boss_trial.intent.value ==
         difficulty_config::ScalePercent(6, p_trial.boss.damage_percent));

  assert(battle.StartBattle(make_solo_boss(Difficulty::Normal)).IsOk());
  const auto boss_normal = battle.GetSnapshot().enemies[0];
  assert(boss_normal.max_hp ==
         difficulty_config::ScaleEnemyHp(44, EnemyTier::Boss, Difficulty::Normal,
                                         GameMode::SinglePlayer));
  assert(boss_normal.max_hp > boss_trial.max_hp);
  assert(boss_normal.intent.value ==
         difficulty_config::ScalePercent(6, p_normal.boss.damage_percent));

  assert(battle.StartBattle(make_solo_boss(Difficulty::Hard)).IsOk());
  const auto boss_hard = battle.GetSnapshot().enemies[0];
  assert(boss_hard.max_hp > boss_normal.max_hp);
  assert(boss_hard.intent.value > boss_normal.intent.value);

  // 3. 引潮祭司预警轮刷新不能重复放大攻击数值
  {
    BattleSetup s;
    s.mode = GameMode::SinglePlayer;
    s.difficulty = Difficulty::Hard;
    s.players = {{1, 47, {3, 3, 3, 3, 3}, {1, 2}}};
    s.enemy_kinds = {TidePriestEnemy::kKind, TideSpawnEnemy::kKind,
                     TideSpawnEnemy::kKind};
    assert(battle.StartBattle(s).IsOk());
    assert(battle.SubmitEndTurn(1).IsOk());  // 进入第 2 轮预警轮
    const auto priest = battle.GetSnapshot().enemies[0];
    const int expected_atk =
        difficulty_config::ScalePercent(4, p_hard.elite.damage_percent);
    assert(priest.intent.warning == "下轮献祭");
    assert(priest.intent.value == expected_atk);
  }

  // 4. 联机模式仅为对应单机难度的敌人血量缩放，敌人意图伤害与单机保持一致
  for (Difficulty d : {Difficulty::Trial, Difficulty::Normal, Difficulty::Hard}) {
    BattleSetup solo;
    solo.mode = GameMode::SinglePlayer;
    solo.difficulty = d;
    solo.players = {{1, 47, {}, {1, 2}}};
    solo.enemy_kinds = {SlimeEnemy::kKind, CultistEnemy::kKind};
    solo.seed = 99;
    assert(battle.StartBattle(solo).IsOk());
    const auto solo_snap = battle.GetSnapshot();

    BattleSetup coop = solo;
    coop.mode = GameMode::Cooperative;
    coop.players.push_back({2, 45, {}, {1, 2}});
    assert(battle.StartBattle(coop).IsOk());
    const auto coop_snap = battle.GetSnapshot();

    const int coop_pct = difficulty_config::GetProfile(d).coop_enemy_hp_percent;
    for (std::size_t i = 0; i < solo_snap.enemies.size(); ++i) {
      assert(coop_snap.enemies[i].max_hp ==
             difficulty_config::ScalePercent(solo_snap.enemies[i].max_hp,
                                             coop_pct));
      assert(coop_snap.enemies[i].intent.value ==
             solo_snap.enemies[i].intent.value);
    }
  }

  // 5. AdventureManager 透传难度至 BattleSetup 且营地回血按难度生效
  {
    PlayerSetup hurt{1, 30, {1, 3, 3, 2, 2}, {1, 2}};
    AdventureManager run(hurt, 47, 12345, MapMode::Classic, Difficulty::Hard);
    assert(run.DifficultyLevel() == Difficulty::Hard);
    assert(run.CampHealAmount() == p_hard.camp_heal_amount);
    BattleSetup s;
    assert(run.EnterNode(1, s));
    assert(s.difficulty == Difficulty::Hard);
    BattleSnapshot win;
    win.phase = BattlePhase::Victory;
    win.players.push_back(MakePlayer(1, 30, 47));
    run.FinishBattle(win);
    assert(run.SkipReward());
    assert(run.EnterNode(3, s));
    run.FinishBattle(win);
    assert(run.SkipReward());
    assert(run.EnterNode(4, s));
    assert(!run.ChooseCampHeal(12));  // 困难模式下不接受试玩版 12 回血
    assert(run.ChooseCampHeal());     // 默认使用当前难度回血量 (8)
    assert(run.Hero().hp == 30 + p_hard.camp_heal_amount);
  }
}

// 药水契约（成员三验收项）：跨战槽位保持、空槽优先、满槽替换、放弃与幂等保护
void TestPotionRewardAndCrossBattleInventory() {
  // 1. 独立种子可复盘且不干扰选牌序列
  const auto cards_before = reward_manager::GetCardOffers(12345, 6);
  const PotionId p1 = reward_manager::GetPotionOffer(12345, 6);
  const PotionId p2 = reward_manager::GetPotionOffer(12345, 6);
  assert(p1 >= 1 && p1 <= 3 && p1 == p2);
  assert(reward_manager::GetCardOffers(12345, 6) == cards_before);

  // 2. 跨战斗用例：{1, 2, 2} 消耗下标 1 后回传 {1, 0, 2}，精英后空槽优先/跳过保留原槽位
  {
    PlayerSetup hero{1, 40, {1, 3, 3, 2, 2}, {1, 2}, {1, 2, 2}};
    AdventureManager run(hero, 47, 12345, MapMode::Classic);
    BattleSetup s;
    assert(run.EnterNode(1, s));
    assert(s.players[0].potions == (PotionSlots{1, 2, 2}));
    BattleSnapshot win;
    win.phase = BattlePhase::Victory;
    win.players.push_back(MakePlayer(1, 38, 47));
    win.players[0].potions = {1, 0, 2};  // 模拟战斗中消耗了 1 号槽
    run.FinishBattle(win);
    assert(run.Hero().potions == (PotionSlots{1, 0, 2}));
    assert(run.SkipReward());
    assert(run.EnterNode(3, s));
    assert(s.players[0].potions == (PotionSlots{1, 0, 2}));
    run.FinishBattle(win);
    assert(run.SkipReward());
    assert(run.EnterNode(4, s));
    assert(run.ChooseCampRelic(3));
    assert(run.EnterNode(6, s));
    run.FinishBattle(win);
    assert(run.SkipReward());
    assert(run.Step() == AdventureStep::PotionReward);
    const PotionId offer = run.CurrentPotionOffer();
    assert(offer >= 1 && offer <= 3);
    // 有空槽（下标 1）时，拒绝覆盖已有药水的 0/2 号槽及越界下标，且无副作用
    assert(!run.TakePotion(-1));
    assert(!run.TakePotion(3));
    assert(!run.TakePotion(0));
    assert(!run.TakePotion(2));
    assert(run.Step() == AdventureStep::PotionReward);
    assert(run.Hero().potions == (PotionSlots{1, 0, 2}));
    // 放弃后进入 Camp 且下一战仍保持 {1, 0, 2}
    assert(run.SkipPotion());
    assert(!run.SkipPotion() && !run.TakePotion(1));
    assert(run.Step() == AdventureStep::Camp);
    assert(run.ChooseCampHeal());
    assert(run.EnterNode(7, s));
    assert(s.players[0].potions == (PotionSlots{1, 0, 2}));
  }

  // 3. 满槽替换用例：{1, 2, 3} 满槽时允许替换指定槽位
  {
    PlayerSetup hero{1, 40, {1, 3, 3, 2, 2}, {1, 2}, {1, 2, 3}};
    AdventureManager run(hero, 47, 54321, MapMode::Classic);
    BattleSetup s;
    BattleSnapshot win;
    win.phase = BattlePhase::Victory;
    win.players.push_back(MakePlayer(1, 40, 47));
    win.players[0].potions = {1, 2, 3};
    assert(run.EnterNode(1, s));
    run.FinishBattle(win);
    assert(run.SkipReward());
    assert(run.EnterNode(3, s));
    run.FinishBattle(win);
    assert(run.SkipReward());
    assert(run.EnterNode(4, s));
    assert(run.ChooseCampRelic(3));
    assert(run.EnterNode(6, s));
    run.FinishBattle(win);
    assert(run.SkipReward());
    const PotionId offer = run.CurrentPotionOffer();
    assert(run.TakePotion(1));
    assert(run.Hero().potions == (PotionSlots{1, offer, 3}));
    assert(run.Step() == AdventureStep::Camp);
  }
}

}  // namespace

int main() {
  TestEnemyFactoryAndIntents();
  TestSlimeCultistWraithBehaviors();
  TestBossMidTurnEnrageAndIdempotency();
  TestEliteIntentBoundaries();
  TestEliteBattle();
  TestMirrorKnight();
  TestRitualAndSpawn();
  TestRitualWarning();
  TestFullHealthRest();
  TestDefaultCoopEncounter();
  TestCoopBossTarget();
  TestEliteSelection();
  TestMapAndRewards();
  TestAdventureAllFourRoutesAndEdgeCases();
  TestSoloCampaignRealBattleIntegration();
  TestRealBattleBossMidTurnEnrage();
  TestRealCoopMultiEnemyAndAoe();
  TestProceduralMap10000SeedsAndDeterminism();
  TestRandomEventsAndBattleIntegration();
  TestDifficultyProfilesAndCoopHpScaling();
  TestPotionRewardAndCrossBattleInventory();
  std::cout << "AdventureTest: all unit & 3-module integration assertions passed.\n";
  return 0;
}
