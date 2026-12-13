#include <algorithm>
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <unordered_set>
#include <vector>

#include "Adventure/AdventureManager.h"
#include "Adventure/Enemy.h"
#include "Adventure/EnemyFactory.h"
#include "Adventure/Intent.h"
#include "Adventure/MapManager.h"
#include "Adventure/RewardManager.h"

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
  assert(enemy_factory::MaxEnemyKind() == 4);
  for (int k = 1; k <= 4; ++k) {
    assert(enemy_factory::Exists(k));
    auto enemy = enemy_factory::Create(k);
    assert(enemy != nullptr);
    assert(enemy->Kind() == k);
    assert(enemy->MaxHp() > 0);
    assert(!enemy->Name().empty());
  }
  assert(!enemy_factory::Exists(0));
  assert(!enemy_factory::Exists(5));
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

void TestMapAndRewards() {
  MapManager map;
  assert(map.AllNodes().size() == 8);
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
      assert(run.MaxHp() == (role_id == 1 ? 48 : 40));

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
      win_snap.players[0].hp = 28;
      run.FinishBattle(win_snap);
      assert(run.Step() == AdventureStep::Reward);
      assert(run.SkipReward());

      // 第 4 战（节点 7：首领断钟守卫）
      assert(run.EnterNode(7, setup));
      assert(setup.enemy_kinds == (std::vector<int>{4}));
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

}  // namespace

/*int main() {
  TestEnemyFactoryAndIntents();
  TestSlimeCultistWraithBehaviors();
  TestBossMidTurnEnrageAndIdempotency();
  TestMapAndRewards();
  TestAdventureAllFourRoutesAndEdgeCases();
  std::cout << "AdventureTest: all assertions passed.\n";
  return 0;
}*/
