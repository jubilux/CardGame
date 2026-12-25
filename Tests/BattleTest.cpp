#ifdef NDEBUG
#undef NDEBUG
#endif

#include "Battle/BattleManager.h"
#include "Battle/EffectResolver.h"

#include <cassert>
#include <iostream>
#include <sstream>
#include <string>

namespace {

    // 比较非法命令执行前后的完整公开快照，包含日志与手牌顺序。
    std::string SnapshotKey(const BattleSnapshot& s) {
        std::ostringstream out;
        out << s.round << ' ' << int(s.phase) << ' ' << s.active_player_id << ' ' << s.seed;

        auto vitals = [&](const Vitals& v) {
            out << ' ' << v.hp << ' ' << v.max_hp << ' ' << v.block << ' ' << v.poison;
            };

        for (const auto& p : s.players) {
            out << " P" << p.id << ' ' << p.character_id << ' ' << p.energy
                << ' ' << p.draw_count << ' ' << p.discard_count;
            vitals(p);
            for (auto c : p.hand) out << " C" << c.instance_id << '/' << c.card_id;
            for (auto r : p.relics) out << " R" << r;
        }
        for (const auto& e : s.enemies) {
            out << " E" << e.id << ' ' << e.kind << ' ' << e.enraged;
            vitals(e);
            const auto& i = e.intent;
            out << ' ' << int(i.type) << ' ' << i.value << ' ' << i.secondary_value
                << ' ' << i.target_player_id << ' ' << i.description;
        }
        for (const auto& line : s.log) out << '\n' << line;
        return out.str();
    }

    void TestPilesAndEffects() {
        Vitals v{ 10, 10, 4, 2 };
        effect_resolver::TickPoison(v);
        assert(v.hp == 8 && v.block == 4 && v.poison == 1);

        effect_resolver::ApplyDamage(v, 6);
        assert(v.hp == 6 && v.block == 0);

        std::mt19937 rng(7);
        Deck deck;
        DiscardPile discard;
        deck.Reset({ {1, 1} }, rng);

        CardSnapshot card;
        assert(deck.Draw(discard, rng, card) && card.instance_id == 1);
        discard.Add(card);
        assert(deck.Draw(discard, rng, card) && card.instance_id == 1);
        assert(discard.Size() == 0);
        assert(!deck.Draw(discard, rng, card));

        BattleLog log;
        for (int i = 0; i < 70; ++i) log.Add(std::to_string(i));
        assert(log.View().size() == 64 && log.View().front() == "6");
    }

    void TestPlayPipeline() {
        BattleSetup setup;
        setup.mode = GameMode::Cooperative;
        setup.players.resize(2);
        setup.players[0].deck = { 2, 2, 2, 2, 2 };
        setup.enemy_kinds = { 4 };

        BattleManager battle;
        assert(battle.StartBattle(setup).IsOk());
        const auto hand = battle.GetSnapshot().players[0].hand;
        assert(hand.size() == 5);

        auto reject = [&](PlayCardCommand cmd, ActionCode expected) {
            const auto before = SnapshotKey(battle.GetSnapshot());
            assert(battle.SubmitPlayCard(cmd).code == expected);
            assert(SnapshotKey(battle.GetSnapshot()) == before);
            };

        reject({ 2, hand[0].instance_id, 101 }, ActionCode::NotYourTurn);
        reject({ 1, -1, 101 }, ActionCode::CardNotInHand);
        reject({ 1, hand[0].instance_id, 2 }, ActionCode::InvalidTarget);

        // 首次重击消耗 2 能量，引火石返还 1 点，剩余 2 点。
        assert(battle.SubmitPlayCard({ 1, hand[0].instance_id, 101 }).IsOk());
        assert(battle.GetSnapshot().players[0].energy == 2);
        assert(battle.SubmitPlayCard({ 1, hand[1].instance_id, 101 }).IsOk());

        const auto s = battle.GetSnapshot();
        assert(s.enemies[0].hp == 20);
        assert(s.enemies[0].enraged && s.enemies[0].intent.value == 10);
        reject({ 1, hand[2].instance_id, 101 }, ActionCode::NotEnoughEnergy);

        assert(battle.SubmitEndTurn(1).IsOk());
        assert(battle.GetSnapshot().active_player_id == 2);
        assert(battle.SubmitEndTurn(2).IsOk());
        assert(battle.GetSnapshot().round == 2);
        assert(battle.GetSnapshot().active_player_id == 1);
    }

    void TestPoisonDeath() {
        BattleSetup setup;
        setup.mode = GameMode::Cooperative;
        setup.players.resize(2);
        setup.players[0].hp = 6;
        setup.players[0].relics.clear();
        setup.players[1].hp = 5;
        setup.enemy_kinds = { 2 };

        BattleManager battle;
        assert(battle.StartBattle(setup).IsOk());
        assert(battle.SubmitEndTurn(1).IsOk());
        assert(battle.SubmitEndTurn(2).IsOk());

        // 祭司锁定生命较高的 P1。P1 先受到 4 点伤害，再于轮初中毒身亡。
        const auto s = battle.GetSnapshot();
        assert(s.round == 2 && s.active_player_id == 2);
        assert(s.players[0].hp == 0 && s.players[0].hand.empty());
        assert(s.players[1].hand.size() == 5);
    }

} // namespace

/*int main() {
    TestPilesAndEffects();
    TestPlayPipeline();
    TestPoisonDeath();
    std::cout << "BattleTest passed\n";
}*/