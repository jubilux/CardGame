#include "BattleManager.h"
#include "Adventure/EnemyFactory.h"
#include "Cards/CardFactory.h"
#include "Cards/PotionFactory.h"
#include "EffectResolver.h"
#include "TurnManager.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

using std::to_string;

namespace {

    // 容器为只读时返回常量迭代器，允许修改时返回普通迭代器。
    template <typename Container>
    auto FindById(Container& entities, EntityId id) {
        return std::find_if(entities.begin(), entities.end(),
            [id](const auto& entity) { return entity.id == id; });
    }


    EnemyTier ClassifyEnemyTier(int kind) {
        if (kind == BossEnemy::kKind) {
            return EnemyTier::Boss;
        }
        if (enemy_factory::IsElite(kind) || kind == TideSpawnEnemy::kKind) {
            return EnemyTier::Elite;
        }
        return EnemyTier::Mob;
    }

}  // namespace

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
    next.mode_ = setup.mode;
    next.difficulty_ = setup.difficulty;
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
        for (PotionId potion : input.potions) {
            if (potion != 0 && !potion_factory::Exists(potion))
                return { ActionCode::InvalidState, "开战配置包含未注册药水" };
        }
        player.potions = input.potions;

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
        const int scaled_hp = difficulty_config::ScaleEnemyHp(
            enemy->MaxHp(), ClassifyEnemyTier(kind), setup.difficulty,
            setup.mode, setup.enemy_hp_penalty_percent);
        snapshot.hp = snapshot.max_hp = scaled_hp;
        next.strategies_.push_back(std::move(enemy));
    }

    *this = std::move(next);
    log_ << "战斗开始";
    for (const auto& player : state_.players) {
        gear_[player.id - 1].relics.OnBattleStart(*this, player.id);
    }
    BeginRound();
    Advance(0);
    return {};
}

void BattleManager::ApplyDifficultyToIntent(int enemy_kind,
    IntentSnapshot& intent) const {
    if (intent.skip_action) {
        return;
    }
    const auto& profile = difficulty_config::GetProfile(difficulty_);
    const EnemyTier tier = ClassifyEnemyTier(enemy_kind);
    const auto& scale = profile.ScaleFor(tier);
    if (intent.type == IntentType::Defend) {
        if (intent.value > 0) {
            intent.value =
                difficulty_config::ScalePercent(intent.value, scale.block_percent);
        }
        return;
    }
    if (intent.value > 0) {
        intent.value =
            difficulty_config::ScalePercent(intent.value, scale.damage_percent);
    }
    if (intent.type == IntentType::AoeAttack && intent.secondary_value > 0) {
        intent.secondary_value = difficulty_config::ScalePercent(
            intent.secondary_value, scale.block_percent);
    }
    if (intent.opening_block > 0) {
        intent.opening_block = difficulty_config::ScalePercent(
            intent.opening_block, scale.block_percent);
    }
    if (intent.reflect_damage > 0) {
        intent.reflect_damage = difficulty_config::ScalePercent(
            intent.reflect_damage, scale.damage_percent);
    }
    if (intent.value > 0 && intent.interrupt.threshold > 0 &&
        intent.interrupt.progress == 0) {
        intent.interrupt.threshold = difficulty_config::ScalePercent(
            intent.interrupt.threshold, profile.elite_interrupt_percent);
    }
}

void BattleManager::BeginRound() {
    ++state_.round;
    log_ << "━━ 第 " + to_string(state_.round) + " 回合 ━━";

    for (std::size_t i = 0; i < strategies_.size(); ++i) {
        auto& enemy = state_.enemies[i];
        if (enemy.hp > 0) {
            enemy.intent = strategies_[i]->ChooseIntent(
                enemy, state_.round, state_.players);
            ApplyDifficultyToIntent(enemy.kind, enemy.intent);
            GainBlock(enemy.id, enemy.intent.opening_block);
        }
    }
    // 所有单位的轮初状态都就绪后，再计算依赖同伴存活情况的意图。
    for (std::size_t i = 0; i < strategies_.size(); ++i) {
        RefreshIntent(i);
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

        EmitEvent(
            BattleEventType::PlayerTurnStart,
            id,
            0,
            state_.round);

        if (state_.round > 1) {
            player.block = std::min(player.block, gear.role->MaxRetainedBlock());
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

        TickPoisonWithEvent(
            enemy.id,
            enemy);
    }
    // 先结清全部毒伤，防止队列靠前的单位仍然引用已毒死的同伴。
    for (std::size_t i = 0; i < strategies_.size(); ++i) {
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

        // 同伴可能已被更早的行动消耗。跳过失衡、被打断及等待献祭的单位。
        if (!enemy.intent.sacrifices.empty()) {
            RefreshIntent(i);
        }
        if (enemy.hp == 0 || enemy.intent.interrupt.IsBroken() || enemy.intent.skip_action)
        {
            continue;
        }

        EmitEvent(
            BattleEventType::EnemyAction,
            enemy.id,
            enemy.intent.target_player_id,
            enemy.intent.value);

        log_ << (
            "E" +
            to_string(enemy.id) +
            " " +
            enemy.intent.description);

        // 献祭只移除已锁定的单位，保留实体编号与视图索引，不触发受击或反伤。
        for (EnemyId offering : enemy.intent.sacrifices) {
            for (auto& ally : state_.enemies) {
                if (ally.id == offering && ally.hp > 0 && ally.id != enemy.id) {
                    ally.hp = 0;
                    log_ << "E" + to_string(enemy.id) + " 献祭 E" + to_string(ally.id);
                    EmitEvent(BattleEventType::EntityDeath, enemy.id, ally.id);
                    break;
                }
            }
        }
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

    if (!intent) {
        intent = strategies_[i]->OnFormationChanged(enemy, state_);
    }
    if (intent)
    {
        const bool same_action =
            intent->type == enemy.intent.type &&
            intent->value == enemy.intent.value &&
            intent->secondary_value == enemy.intent.secondary_value &&
            intent->opening_block == enemy.intent.opening_block &&
            intent->reflect_damage == enemy.intent.reflect_damage &&
            intent->interrupt.threshold == enemy.intent.interrupt.threshold;
        enemy.intent = *intent;
        if (!same_action)
        {
            ApplyDifficultyToIntent(enemy.kind, enemy.intent);
        }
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

    // 同一击击杀最后的敌人并被反伤击倒时，与战役的零生命判负规则一致。
    const bool party_alive = std::any_of(state_.players.begin(), state_.players.end(), alive);
    if (party_alive && std::none_of(state_.enemies.begin(), state_.enemies.end(), alive))
    {
        state_.phase = BattlePhase::Victory;

        EmitEvent(
            BattleEventType::Victory);
    }
    else if (!party_alive)
    {
        state_.phase = BattlePhase::Defeat;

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

ActionResult BattleManager::CheckPotionSlot(PlayerId id, int index, PotionId expected) const {
    const auto actor = CheckActor(id);
    if (!actor.IsOk()) return actor;
    if (mode_ != GameMode::SinglePlayer)
        return { ActionCode::InvalidState, "合作模式暂不支持使用药水" };
    const auto& player = state_.players[id - 1];
    if (player.hp <= 0)
        return { ActionCode::InvalidState, "已阵亡，无法使用药水" };
    if (index < 0 || index >= config::kPotionSlotCount)
        return { ActionCode::InvalidState, "药水槽位越界" };

    const auto& slot = player.potions[index];
    if (slot == 0) return { ActionCode::InvalidState, "药水槽为空" };
    if (slot != expected)
        return { ActionCode::InvalidState, "药水已变化，请重新选择" };
    if (!potion_factory::Exists(slot))
        return { ActionCode::InvalidState, "药水未注册" };
    return {};
}

ActionResult BattleManager::SubmitDiscardPotion(PlayerId id, int index, PotionId expected) {
    const auto check = CheckPotionSlot(id, index, expected);
    if (!check.IsOk()) return check;
    auto bottle = potion_factory::Create(expected);
    if (!bottle) return { ActionCode::InvalidState, "药水未注册" };
    state_.players[id - 1].potions[index] = 0;
    log_ << "丢弃了" + bottle->Info().name;
    return {};
}

ActionResult BattleManager::SubmitUsePotion(const UsePotionCommand& cmd) {
    const auto check = CheckPotionSlot(cmd.player_id, cmd.slot_index, cmd.potion_id);
    if (!check.IsOk()) return check;
    auto& player = state_.players[cmd.player_id - 1];
    auto& slot = player.potions[cmd.slot_index];
    auto potion = potion_factory::Create(slot);
    if (!potion || potion->Info().id != slot)
        return { ActionCode::InvalidState, "药水未注册" };

    const auto& info = potion->Info();
    if (info.target == TargetType::Self) {
        if (cmd.target_id != player.id)
            return { ActionCode::InvalidTarget, "该药水只能对自己使用" };
    }
    else if (info.target == TargetType::SingleEnemy) {
        const auto valid = std::any_of(state_.enemies.begin(), state_.enemies.end(),
            [&cmd](const EnemySnapshot& e) { return e.id == cmd.target_id && e.hp > 0; });
        if (!valid) return { ActionCode::InvalidTarget, "请选择存活的敌人" };
    }
    else {
        return { ActionCode::InvalidState, "尚不支持该药水的目标类型" };
    }

    // 新药水需要先在这里补齐生效条件，避免空效果也扣瓶。
    if (slot != 1 && slot != 2 && slot != 3)
        return { ActionCode::InvalidState, "该药水暂未开放" };

    // 仅复用效果事件，不经过出牌、耗能和被动触发流程。
    potion->Resolve(*this, player.id, cmd.target_id);
    slot = 0;
    log_ << "使用了" + info.name;
    for (std::size_t i = 0; i < strategies_.size(); ++i) RefreshIntent(i);
    CheckOutcome();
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
    if (player.hp > 0) {
        gear.role->OnCardPlayed(*this, id, *card, target);
        gear.relics.OnCardPlayed(*this, id, *card, target);
    }

    for (std::size_t i = 0; i < strategies_.size(); ++i) {
        RefreshIntent(i);
    }
    CheckOutcome();
    // 反伤可能在出牌中途击倒行动者。合作战仍须把操作权交给下一存活玩家。
    if (player.hp == 0 && !IsFinished()) {
        for (const auto& card_in_hand : gear.hand.View()) {
            gear.discard.Add(card_in_hand);
        }
        gear.hand = Hand{};
        Advance(id);
    }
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

std::optional<std::vector<CardId>> BattleManager::GetPileCards(
    PlayerId id, PileType type) const
{
    // 仅允许单机模式下当前存活的行动玩家查看牌堆
    if (gear_.size() != 1 ||
        !CheckActor(id).IsOk() ||
        !IsAlive(id))
    {
        return std::nullopt;
    }

    const auto& gear = gear_.front();

    // 通过基类指针调用虚函数，由实际牌堆决定展示顺序。
    const CardPile* pile = nullptr;
    switch (type)
    {
    case PileType::Draw:
        pile = &gear.deck;
        break;
    case PileType::Discard:
        pile = &gear.discard;
        break;
    default:
        return std::nullopt;
    }
    return pile->GetDisplayCards();
}

const Vitals* BattleManager::FindVitals(EntityId id) const {
    auto player = FindById(state_.players, id);
    if (player != state_.players.end()) return &*player;

    auto enemy = FindById(state_.enemies, id);
    return enemy == state_.enemies.end() ? nullptr : &*enemy;
}

Vitals* BattleManager::FindVitals(EntityId id) {
    auto player = FindById(state_.players, id);
    if (player != state_.players.end()) return &*player;

    auto enemy = FindById(state_.enemies, id);
    return enemy == state_.enemies.end() ? nullptr : &*enemy;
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
        // 只统计玩家直接造成的实际失血。护盾已扣除，回合毒伤走独立结算。
        if (target->hp > 0 && state_.phase == BattlePhase::PlayerTurn &&
            source == state_.active_player_id) {
            for (auto& enemy : state_.enemies) {
                if (enemy.id == id) {
                    enemy.intent.interrupt.AddDamage(damage);
                    break;
                }
            }
        }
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

    log_ << (
        to_string(source) +
        " attacks " +
        to_string(id) +
        ": " +
        to_string(amount));

    // 只对主动玩家命中护盾的这一击反伤，破盾一击也算。反伤来自敌人，
    // 不满足来源条件，且回合毒伤走独立路径，不会递归触发。
    if (absorbed > 0 && state_.phase == BattlePhase::PlayerTurn &&
        source == state_.active_player_id && IsAlive(source)) {
        for (const auto& enemy : state_.enemies) {
            if (enemy.id == id && enemy.intent.reflect_damage > 0) {
                log_ << "镜甲反伤 " + to_string(enemy.intent.reflect_damage);
                DealDamage(source, enemy.intent.reflect_damage, enemy.id);
                break;
            }
        }
    }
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

    // 只格式化日志，不消耗或改写动画事件。
    auto name = [this](EntityId id) -> std::string {
        for (std::size_t i = 0; i < state_.players.size(); ++i) {
            if (state_.players[i].id != id) continue;
            std::string role = "冒险者";
            if (i < gear_.size() && gear_[i].role && gear_[i].role->Name())
                role = gear_[i].role->Name();
            if (state_.players.size() > 1) return "P" + to_string(id) + " " + role;
            return role;
        }
        for (const auto& enemy : state_.enemies) {
            if (enemy.id != id) continue;
            std::string label;
            switch (enemy.kind) {
                case 1: label = "凝胶史莱姆"; break;
                case 2: label = "灰袍祭司"; break;
                case 3: label = "雾港幽影"; break;
                case 4: label = "断钟守卫"; break;
                default: label = "敌人"; break;
            }
            int count = 0, index = 0;
            for (const auto& other : state_.enemies) {
                if (other.kind != enemy.kind) continue;
                ++count;
                if (other.id == id) index = count;
            }
            if (count > 1) label += " " + to_string(index);
            return label;
        }
        return "未知目标";
        };

    switch (type) {
        case BattleEventType::CardPlayed: {
            std::string card_name = "未知卡牌";
            for (const auto& spec : card_factory::AllSpecs()) {
                if (spec.id == card_id) {
                    card_name = spec.name;
                    break;
                }
            }
            std::string line = name(source) + "使用了【" + card_name + "】";
            if (value > 0) line += "，消耗 " + to_string(value) + " 能量";
            log_ << std::move(line);
            break;
        }
        case BattleEventType::Damage:
            log_ << name(target) + "受到 " + to_string(value) + " 点伤害";
            break;
        case BattleEventType::BlockAbsorbed:
            log_ << name(target) + "抵挡了 " + to_string(value) + " 点伤害";
            break;
        case BattleEventType::GainBlock:
            log_ << name(target) + "获得 " + to_string(value) + " 点护盾";
            break;
        case BattleEventType::ApplyPoison:
            log_ << name(target) + "增加 " + to_string(value) + " 层中毒";
            break;
        case BattleEventType::PoisonDamage:
            log_ << name(target) + "因中毒失去 " + to_string(value) + " 点生命";
            break;
        case BattleEventType::ConsumePoison:
            log_ << name(target) + "消耗 " + to_string(value) + " 层中毒";
            break;
        case BattleEventType::GainEnergy:
            log_ << name(target) + "恢复 " + to_string(value) + " 点能量";
            break;
        case BattleEventType::EnemyAction:
            for (const auto& enemy : state_.enemies) {
                if (enemy.id != source) continue;
                std::string line = name(source);
                switch (enemy.intent.type) {
                    case IntentType::Attack: line += "发动攻击"; break;
                    case IntentType::Defend: line += "进入防御姿态"; break;
                    case IntentType::PoisonAttack: line += "发动毒素攻击"; break;
                    case IntentType::AoeAttack: line += "发动群体攻击"; break;
                    case IntentType::BuffAttack: line += "发动狂暴重击"; break;
                }
                if (target > 0 && enemy.intent.type != IntentType::Defend &&
                    enemy.intent.type != IntentType::AoeAttack)
                    line += "，目标：" + name(target);
                log_ << std::move(line);
                break;
            }
            break;
        case BattleEventType::EntityDeath: {
            const bool player = std::any_of(state_.players.begin(), state_.players.end(),
                [target](const PlayerSnapshot& p) { return p.id == target; });
            log_ << name(target) + (player ? "已阵亡" : "已被击败");
            break;
        }
        case BattleEventType::BossEnrage:
            log_ << name(target) + "进入狂暴状态！";
            break;
        case BattleEventType::PlayerTurnStart:
            log_ << name(source) + "的回合";
            break;
        case BattleEventType::PlayerTurnEnd:
            log_ << name(source) + "结束回合";
            break;
        case BattleEventType::EnemyTurnStart:
            log_ << "━━ 敌方回合 ━━";
            break;
        case BattleEventType::Victory:
            log_ << "战斗胜利！";
            break;
        case BattleEventType::Defeat:
            log_ << "战斗失败";
            break;
        case BattleEventType::DrawCard:
        case BattleEventType::DiscardCard:
            break; // 保留动画事件，不逐张刷屏。
    }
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

