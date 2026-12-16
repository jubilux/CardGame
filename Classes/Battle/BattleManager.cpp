#include "BattleManager.h"
#include "Adventure/EnemyFactory.h"
#include "Cards/CardFactory.h"
#include "EffectResolver.h"
#include "TurnManager.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

using std::to_string;

bool BattleSnapshot::IsFinished() const {
    return phase == BattlePhase::Victory || phase == BattlePhase::Defeat;
}

bool BattleManager::IsFinished() const {
    return state_.IsFinished();
}

ActionResult BattleManager::StartBattle(const BattleSetup& setup) {
    const ActionResult invalid{ ActionCode::InvalidState, "Invalid battle setup" };
    const auto expected = setup.mode == GameMode::Cooperative ? 2u : 1u;
    if (setup.players.size() != expected || setup.enemy_kinds.empty()) {
        return invalid;
    }

    // 配置全部有效后再替换当前战斗，避免初始化失败破坏已有进度。
    BattleManager next;
    next.rng_.seed(setup.seed);
    next.state_.seed = setup.seed;
    CardInstanceId instance = 1;

    for (const auto& input : setup.players) {
        auto& gear = next.gear_.emplace_back();
        try {
            gear.role = Character::Create(input.character_id);
        }
        catch (const std::invalid_argument&) {
            return invalid;
        }
        if (input.hp <= 0) return invalid;

        auto& player = next.state_.players.emplace_back();
        player.id = static_cast<int>(next.gear_.size());
        player.character_id = input.character_id;
        player.max_hp = gear.role->MaxHp();
        player.hp = std::min(input.hp, player.max_hp);

        for (auto relic : input.relics) {
            if (!gear.relics.Add(relic)) return invalid;
        }
        player.relics = gear.relics.Ids();

        const auto deck = input.deck.empty() ? gear.role->StarterDeck() : input.deck;
        std::vector<CardSnapshot> batch;
        for (auto card : deck) {
            if (!card_factory::Exists(card)) return invalid;
            batch.push_back({ instance++, card });
        }
        gear.deck.Reset(std::move(batch), next.rng_);
    }

    for (auto kind : setup.enemy_kinds) {
        auto enemy = enemy_factory::Create(kind);
        if (!enemy) return invalid;

        auto& snapshot = next.state_.enemies.emplace_back();
        snapshot.id = 101 + static_cast<int>(next.strategies_.size());
        snapshot.kind = kind;
        snapshot.hp = snapshot.max_hp = enemy->MaxHp();
        next.strategies_.push_back(std::move(enemy));
    }

    *this = std::move(next);
    log_.Add("Battle starts");
    for (const auto& player : state_.players) {
        gear_[player.id - 1].relics.OnBattleStart(*this, player.id);
    }
    BeginRound();
    Advance(0);
    return {};
}

void BattleManager::BeginRound() {
    ++state_.round;
    log_.Add("Round " + to_string(state_.round));

    for (std::size_t i = 0; i < strategies_.size(); ++i) {
        auto& enemy = state_.enemies[i];
        if (enemy.hp > 0) {
            enemy.intent = strategies_[i]->ChooseIntent(
                enemy, state_.round, state_.players);
        }
    }
}

void BattleManager::Advance(PlayerId after) {
    while (!IsFinished()) {
        const auto id = turn_manager::NextAlivePlayer(state_.players, after);
        if (id == 0) {
            EnemyTurn();
            if (IsFinished()) return;
            BeginRound();
            after = 0;
            continue;
        }

        auto& player = state_.players[id - 1];
        auto& gear = gear_[id - 1];
        state_.phase = BattlePhase::PlayerTurn;
        state_.active_player_id = id;
        log_.Add("Turn P" + to_string(id));

        EmitEvent(
            BattleEventType::PlayerTurnStart,
            id,
            0,
            state_.round);

        if (state_.round > 1) {
            player.block = std::min(player.block, gear.role->MaxRetainedBlock());
        }
        if (player.poison > 0) {
            log_.Add("Poison P" + to_string(id) + ": " + to_string(player.poison));
        }
        TickPoisonWithEvent(id, player);

        if (player.hp == 0) {
            CheckOutcome();
            after = id;
            continue;
        }

        player.energy = config::kDefaultEnergy;
        gear.relics.OnTurnStart();
        DrawCards(id, config::kDefaultDrawCount);
        return;
    }
}

void BattleManager::EnemyTurn()
{
    state_.phase = BattlePhase::EnemyTurn;
    state_.active_player_id = 0;

    log_.Add("Enemy turn");

    EmitEvent(
        BattleEventType::EnemyTurnStart,
        0,
        0,
        state_.round);

    // 敌人清除护盾并结算中毒
    for (std::size_t i = 0;
        i < strategies_.size();
        ++i)
    {
        auto& enemy = state_.enemies[i];

        if (enemy.hp == 0)
        {
            continue;
        }

        enemy.block = 0;

        if (enemy.poison > 0)
        {
            log_.Add(
                "Poison E" +
                to_string(enemy.id) +
                ": " +
                to_string(enemy.poison));
        }

        TickPoisonWithEvent(
            enemy.id,
            enemy);

        RefreshIntent(i);
    }

    CheckOutcome();

    // 存活敌人依次执行行动
    for (std::size_t i = 0;
        i < strategies_.size() &&
        !IsFinished();
        ++i)
    {
        auto& enemy = state_.enemies[i];

        if (enemy.hp == 0)
        {
            continue;
        }

        EmitEvent(
            BattleEventType::EnemyAction,
            enemy.id,
            enemy.intent.target_player_id,
            enemy.intent.value);

        log_.Add(
            "E" +
            to_string(enemy.id) +
            " " +
            enemy.intent.description);

        strategies_[i]->ExecuteIntent(
            enemy,
            *this);

        CheckOutcome();
    }
}

void BattleManager::RefreshIntent(
    std::size_t i)
{
    auto& enemy = state_.enemies[i];

    if (enemy.hp == 0)
    {
        return;
    }

    const bool was_enraged = enemy.enraged;

    auto intent =
        strategies_[i]->OnStatusChanged(
            enemy,
            state_.round,
            state_.players);

    if (intent)
    {
        enemy.intent = *intent;

        log_.Add(
            "E" +
            to_string(enemy.id) +
            " " +
            intent->description);
    }

    // 仅首次进入狂暴状态时产生事件
    if (!was_enraged && enemy.enraged)
    {
        EmitEvent(
            BattleEventType::BossEnrage,
            enemy.id,
            enemy.id);
    }
}

void BattleManager::CheckOutcome()
{
    if (IsFinished())
    {
        return;
    }

    const auto alive = [](const Vitals& v)
        {
            return v.hp > 0;
        };

    if (std::none_of(
        state_.enemies.begin(),
        state_.enemies.end(),
        alive))
    {
        state_.phase = BattlePhase::Victory;

        log_.Add("Victory");

        EmitEvent(
            BattleEventType::Victory);
    }
    else if (std::none_of(
        state_.players.begin(),
        state_.players.end(),
        alive))
    {
        state_.phase = BattlePhase::Defeat;

        log_.Add("Defeat");

        EmitEvent(
            BattleEventType::Defeat);
    }
    else
    {
        return;
    }

    state_.active_player_id = 0;
}

ActionResult BattleManager::CheckActor(PlayerId id) const {
    if (IsFinished())
        return { ActionCode::BattleFinished, "Battle finished" };
    if (state_.phase != BattlePhase::PlayerTurn)
        return { ActionCode::InvalidState, "No player turn" };
    if (id < 1 || static_cast<std::size_t>(id) > gear_.size())
        return { ActionCode::InvalidPlayer, "Unknown player" };
    if (id != state_.active_player_id)
        return { ActionCode::NotYourTurn, "Not your turn" };
    return {};
}

ActionResult BattleManager::SubmitPlayCard(const PlayCardCommand& cmd) {
    const auto id = cmd.player_id;
    const auto result = CheckActor(id);
    if (!result.IsOk()) return result;

    auto& gear = gear_[id - 1];
    auto& player = state_.players[id - 1];
    const auto* found = gear.hand.Find(cmd.card_instance_id);
    if (!found) return { ActionCode::CardNotInHand, "Card not in hand" };

    // Erase 或抽牌会使手牌中的指针失效，先保存实例值。
    const CardSnapshot instance = *found;
    auto card = card_factory::Create(instance.card_id);
    const auto& info = card->Info();
    if (player.energy < info.cost)
        return { ActionCode::NotEnoughEnergy, "Not enough energy" };

    const auto target = cmd.target_id;
    bool valid = false;
    switch (info.target) {
        case TargetType::SingleEnemy:
            valid = target >= 101 && IsAlive(target);
            break;
        case TargetType::AllyOrSelf:
            valid = target > 0 && target < 101 && IsAlive(target);
            break;
        case TargetType::Self:
            valid = target == id;
            break;
        case TargetType::AllEnemies:
        case TargetType::NoTarget:
            valid = target == 0;
            break;
    }
    if (!valid) return { ActionCode::InvalidTarget, "Invalid target" };

    // 校验全部完成，此后才扣费、移动卡牌、触发效果和写日志。
    log_.Add("P" + to_string(id) + " plays " + info.name);
    EmitEvent(
        BattleEventType::CardPlayed,
        id,
        target,
        info.cost,
        instance.card_id);
    player.energy -= info.cost;
    gear.hand.Erase(instance.instance_id);
    card->Resolve(*this, id, target);
    gear.discard.Add(instance);
    gear.role->OnCardPlayed(*this, id, *card, target);
    gear.relics.OnCardPlayed(*this, id, *card, target);

    for (std::size_t i = 0; i < strategies_.size(); ++i) {
        RefreshIntent(i);
    }
    CheckOutcome();
    return {};
}

ActionResult BattleManager::SubmitEndTurn(
    PlayerId id)
{
    const auto result = CheckActor(id);

    if (!result.IsOk())
    {
        return result;
    }

    auto& gear = gear_[id - 1];

    EmitEvent(
        BattleEventType::PlayerTurnEnd,
        id,
        0,
        state_.round);

    gear.relics.OnTurnEnd(*this, id);

    for (auto card : gear.hand.View())
    {
        gear.discard.Add(card);

        EmitEvent(
            BattleEventType::DiscardCard,
            id,
            id,
            1,
            card.card_id);
    }

    gear.hand = Hand{};

    log_.Add("End P" + to_string(id));

    Advance(id);

    return {};
}

BattleSnapshot BattleManager::GetSnapshot() const {
    auto snapshot = state_;
    for (auto& player : snapshot.players) {
        const auto& gear = gear_[player.id - 1];
        player.hand = gear.hand.View();
        player.draw_count = gear.deck.Size();
        player.discard_count = gear.discard.Size();
    }
    snapshot.log = log_.View();
    return snapshot;
}

const Vitals* BattleManager::FindVitals(EntityId id) const {
    for (const auto& p : state_.players) if (p.id == id) return &p;
    for (const auto& e : state_.enemies) if (e.id == id) return &e;
    return nullptr;
}

Vitals* BattleManager::FindVitals(EntityId id) {
    return const_cast<Vitals*>(std::as_const(*this).FindVitals(id));
}

bool BattleManager::IsAlive(EntityId id) const {
    const auto* v = FindVitals(id);
    return v && v->hp > 0;
}

void BattleManager::DealDamage(
    EntityId id,
    int amount,
    EntityId source)
{
    if (!IsAlive(id) || amount <= 0)
    {
        return;
    }

    auto* target = FindVitals(id);

    const int old_hp = target->hp;
    const int old_block = target->block;

    // 保留原有伤害结算逻辑
    effect_resolver::ApplyDamage(
        *target,
        amount);

    const int absorbed =
        old_block - target->block;

    const int damage =
        old_hp - target->hp;

    // 护盾抵消伤害
    if (absorbed > 0)
    {
        EmitEvent(
            BattleEventType::BlockAbsorbed,
            source,
            id,
            absorbed);
    }

    // 实际受到的生命伤害
    if (damage > 0)
    {
        EmitEvent(
            BattleEventType::Damage,
            source,
            id,
            damage);
    }

    // 死亡事件
    if (old_hp > 0 && target->hp == 0)
    {
        EmitEvent(
            BattleEventType::EntityDeath,
            source,
            id);
    }

    log_.Add(
        to_string(source) +
        " attacks " +
        to_string(id) +
        ": " +
        to_string(amount));
}

void BattleManager::DealDamageAllEnemies(int amount, EntityId source) {
    for (const auto& enemy : state_.enemies) DealDamage(enemy.id, amount, source);
}

void BattleManager::DealDamageAllPlayers(int amount, EntityId source) {
    for (const auto& player : state_.players) DealDamage(player.id, amount, source);
}

void BattleManager::GainBlock(
    EntityId id,
    int amount)
{
    if (!IsAlive(id) || amount <= 0)
    {
        return;
    }

    FindVitals(id)->block += amount;

    EmitEvent(
        BattleEventType::GainBlock,
        0,
        id,
        amount);

    log_.Add(
        to_string(id) +
        " gains block " +
        to_string(amount));
}

void BattleManager::ApplyPoison(
    EntityId id,
    int stacks)
{
    if (!IsAlive(id) || stacks <= 0)
    {
        return;
    }

    FindVitals(id)->poison += stacks;

    EmitEvent(
        BattleEventType::ApplyPoison,
        0,
        id,
        stacks);

    log_.Add(
        to_string(id) +
        " gains poison " +
        to_string(stacks));
}

int BattleManager::GetPoison(EntityId id) const {
    const auto* v = FindVitals(id);
    return v ? v->poison : 0;
}

void BattleManager::ConsumePoison(
    EntityId id,
    int stacks)
{
    auto* target = FindVitals(id);

    if (!target || stacks <= 0)
    {
        return;
    }

    const int consumed =
        std::min(target->poison, stacks);

    target->poison -= consumed;

    if (consumed > 0)
    {
        EmitEvent(
            BattleEventType::ConsumePoison,
            0,
            id,
            consumed);
    }

    log_.Add(
        to_string(id) +
        " consumes poison " +
        to_string(consumed));
}

int BattleManager::GetBlock(EntityId id) const {
    const auto* v = FindVitals(id);
    return v ? v->block : 0;
}

void BattleManager::DrawCards(
    PlayerId id,
    int count)
{
    auto& gear = gear_.at(id - 1);

    CardSnapshot card;

    while (count-- > 0 &&
        gear.deck.Draw(
            gear.discard,
            rng_,
            card))
    {
        gear.hand.Add(card);

        EmitEvent(
            BattleEventType::DrawCard,
            id,
            id,
            1,
            card.card_id);

        log_.Add(
            "P" +
            to_string(id) +
            " draws " +
            to_string(card.card_id));
    }
}

void BattleManager::GainEnergy(
    PlayerId id,
    int amount)
{
    if (amount <= 0 || !IsAlive(id))
    {
        return;
    }

    state_.players.at(id - 1).energy += amount;

    EmitEvent(
        BattleEventType::GainEnergy,
        0,
        id,
        amount);

    log_.Add(
        "P" +
        to_string(id) +
        " gains energy " +
        to_string(amount));
}

void BattleManager::EmitEvent(
    BattleEventType type,
    EntityId source,
    EntityId target,
    int value,
    CardId card_id)
{
    events_.push_back({
        type,
        source,
        target,
        value,
        card_id
        });
}

std::vector<BattleEvent> BattleManager::TakeEvents()
{
    std::vector<BattleEvent> result;

    result.swap(events_);

    return result;
}

void BattleManager::TickPoisonWithEvent(
    EntityId id,
    Vitals& target)
{
    const int old_hp = target.hp;

    effect_resolver::TickPoison(target);

    const int damage = old_hp - target.hp;

    if (damage > 0)
    {
        EmitEvent(
            BattleEventType::PoisonDamage,
            0,
            id,
            damage);
    }

    if (old_hp > 0 && target.hp == 0)
    {
        EmitEvent(
            BattleEventType::EntityDeath,
            0,
            id);
    }
}