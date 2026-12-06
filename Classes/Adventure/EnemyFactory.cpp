#include "Adventure/EnemyFactory.h"

namespace enemy_factory {

namespace {
constexpr int kMaxEnemyKind = 4;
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
    default:
      return nullptr;
  }
}

bool Exists(int kind) { return kind >= 1 && kind <= kMaxEnemyKind; }

int MaxEnemyKind() { return kMaxEnemyKind; }

}  // namespace enemy_factory
