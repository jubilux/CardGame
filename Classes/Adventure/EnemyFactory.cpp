#include "Adventure/EnemyFactory.h"

#include <iterator>

namespace enemy_factory {
namespace {

struct Entry {
  int kind;
  const char* display_name;
  bool elite;
  std::unique_ptr<Enemy> (*create)();
};

template <typename Strategy>
constexpr Entry Register(const char* name, bool elite = false) {
  return {Strategy::kKind, name, elite,
          []() -> std::unique_ptr<Enemy> { return std::make_unique<Strategy>(); }};
}

constexpr Entry kEnemies[] = {
    Register<SlimeEnemy>("凝胶史莱姆"),
    Register<CultistEnemy>("灰袍祭司"),
    Register<WraithEnemy>("雾港幽影"),
    Register<BossEnemy>("断钟守卫"),
    Register<LurkerEnemy>("深海潜伏者", true),
    Register<MirrorKnightEnemy>("镜甲执刑官", true),
    Register<TidePriestEnemy>("引潮祭司", true),
    Register<TideSpawnEnemy>("潮汐幼体"),
};

constexpr int kCount = static_cast<int>(std::size(kEnemies));

// 敌人编号从 1 起连续，避免注册顺序变化导致创建了错误的策略。
constexpr bool ValidKinds() {
  for (int i = 0; i < kCount; ++i) {
    if (kEnemies[i].kind != i + 1) return false;
  }
  return true;
}
static_assert(ValidKinds(), "Enemy kinds must follow registration order");

}  // namespace

std::unique_ptr<Enemy> Create(int kind) {
  return Exists(kind) ? kEnemies[kind - 1].create() : nullptr;
}

bool Exists(int kind) { return kind >= 1 && kind <= kCount; }

const char* DisplayName(int kind) {
  return Exists(kind) ? kEnemies[kind - 1].display_name : "未知敌人";
}

bool IsElite(int kind) { return Exists(kind) && kEnemies[kind - 1].elite; }

int MaxEnemyKind() { return kCount; }

}  // namespace enemy_factory
