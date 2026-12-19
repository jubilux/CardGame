#include "Adventure/EnemyFactory.h"

namespace enemy_factory {

namespace {
constexpr int kMaxEnemyKind = TideSpawnEnemy::kKind;
}  // namespace

std::unique_ptr<Enemy> Create(int kind) {
  switch (kind) {
    case 1:
      return std::make_unique<SlimeEnemy>();
    case 2:
      return std::make_unique<CultistEnemy>();
    case 3:
      return std::make_unique<WraithEnemy>();
    case 4:
      return std::make_unique<BossEnemy>();
    case LurkerEnemy::kKind:
      return std::make_unique<LurkerEnemy>();
    case MirrorKnightEnemy::kKind:
      return std::make_unique<MirrorKnightEnemy>();
    case TidePriestEnemy::kKind:
      return std::make_unique<TidePriestEnemy>();
    case TideSpawnEnemy::kKind:
      return std::make_unique<TideSpawnEnemy>();
    default:
      return nullptr;
  }
}

bool Exists(int kind) { return kind >= 1 && kind <= kMaxEnemyKind; }

int MaxEnemyKind() { return kMaxEnemyKind; }

}  // namespace enemy_factory
