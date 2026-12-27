#include "Network/NetworkMessage.h"

#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
namespace {
struct Writer {
  std::string s;
  void U(std::uint32_t v) {
    for (int i = 24; i >= 0; i -= 8)
      s.push_back(static_cast<char>((v >> i) & 255));
  }
  void I(int v) { U(static_cast<std::uint32_t>(v)); }
  void S(const std::string &v) {
    if (v.size() > wire::kMaxFrame)
      throw std::length_error("string too large");
    U(static_cast<std::uint32_t>(v.size()));
    s += v;
  }
};
struct Reader {
  const std::string &s;
  std::size_t p = 0;
  std::uint32_t U() {
    if (s.size() - p < 4)
      throw std::runtime_error("truncated integer");
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i)
      v = (v << 8) | static_cast<unsigned char>(s[p++]);
    return v;
  }
  int I() {
    auto v = U();
    return v <= 2147483647u ? static_cast<int>(v) : -1 - static_cast<int>(~v);
  }
  int Count(int max) {
    int n = I();
    if (n < 0 || n > max)
      throw std::runtime_error("count limit");
    return n;
  }
  int Nonnegative() {
    int n = I();
    if (n < 0)
      throw std::runtime_error("negative value");
    return n;
  }
  std::string S() {
    auto n = U();
    if (n > s.size() - p)
      throw std::runtime_error("truncated string");
    auto v = s.substr(p, n);
    p += n;
    return v;
  }
  bool Done() const { return p == s.size(); }
};
void WriteVitals(Writer &w, const Vitals &v) {
  w.I(v.hp);
  w.I(v.max_hp);
  w.I(v.block);
  w.I(v.poison);
}
void ReadVitals(Reader &r, Vitals &v) {
  v.hp = r.Nonnegative();
  v.max_hp = r.Nonnegative();
  v.block = r.Nonnegative();
  v.poison = r.Nonnegative();
  if (v.hp > v.max_hp)
    throw std::runtime_error("hp limit");
}
} // namespace
namespace wire {
std::string Pack(const NetworkMessage &m) {
  if (static_cast<unsigned>(m.type) > 8)
    throw std::invalid_argument("message type");
  std::ostringstream out;
  out << 3 << ' ' << static_cast<int>(m.type) << ' ' << m.sequence_no << ' '
      << std::quoted(m.payload);
  auto result = out.str();
  if (result.size() > kMaxFrame)
    throw std::length_error("frame too large");
  return result;
}
bool Unpack(const std::string &s, NetworkMessage &out) {
  if (s.size() > kMaxFrame)
    return false;
  std::istringstream in(s);
  int version, type;
  unsigned long long seq;
  NetworkMessage m;
  if (!(in >> version >> type) || version != 3 || type < 0 || type > 8)
    return false;
  in >> std::ws;
  if (in.peek() < '0' || in.peek() > '9')
    return false;
  if (!(in >> seq) || seq > 4294967295ULL)
    return false;
  in >> std::ws;
  if (in.peek() != '"')
    return false;
  if (!(in >> std::quoted(m.payload)))
    return false;
  in >> std::ws;
  if (!in.eof())
    return false;
  m.type = static_cast<MessageType>(type);
  m.sequence_no = static_cast<std::uint32_t>(seq);
  out = std::move(m);
  return true;
}
std::string Encode(const BattleSnapshot &s) {
  Writer w;
  w.U(3);
  w.I(s.round);
  w.I(static_cast<int>(s.phase));
  w.I(s.active_player_id);
  w.U(s.seed);
  w.U(static_cast<unsigned>(s.players.size()));
  for (const auto &p : s.players) {
    WriteVitals(w, p);
    w.I(p.id);
    w.I(p.character_id);
    w.I(p.energy);
    w.I(p.draw_count);
    w.I(p.discard_count);
    w.U(static_cast<unsigned>(p.hand.size()));
    for (auto c : p.hand) {
      w.I(c.instance_id);
      w.I(c.card_id);
    }
    w.U(static_cast<unsigned>(p.relics.size()));
    for (auto id : p.relics)
      w.I(id);
    for (auto potion : p.potions) w.I(potion);
  }
  w.U(static_cast<unsigned>(s.enemies.size()));
  for (const auto &e : s.enemies) {
    WriteVitals(w, e);
    w.I(e.id);
    w.I(e.kind);
    w.I(e.enraged ? 1 : 0);
    w.I(static_cast<int>(e.intent.type));
    w.I(e.intent.value);
    w.I(e.intent.secondary_value);
    w.I(e.intent.target_player_id);
    w.S(e.intent.description);
    w.I(e.intent.interrupt.threshold);
    w.I(e.intent.interrupt.progress);
    w.I(e.intent.opening_block);
    w.I(e.intent.reflect_damage);
    w.U(static_cast<unsigned>(e.intent.sacrifices.size()));
    for (auto id : e.intent.sacrifices)
      w.I(id);
    w.I(e.intent.skip_action ? 1 : 0);
    w.S(e.intent.warning);
  }
  w.U(static_cast<unsigned>(s.log.size()));
  for (const auto &line : s.log)
    w.S(line);
  if (w.s.size() > kMaxFrame)
    throw std::length_error("snapshot too large");
  std::string hex;
  constexpr char digits[] = "0123456789abcdef";
  for (unsigned char c : w.s) {
    hex += digits[c >> 4];
    hex += digits[c & 15];
  }
  if (hex.size() > kMaxFrame - 128)
    throw std::length_error("encoded snapshot too large");
  return hex;
}
bool Decode(const std::string &data, BattleSnapshot &out) {
  try {
    if (data.size() > kMaxFrame)
      return false;
    if (data.size() % 2)
      return false;
    std::string raw;
    auto digit = [](char c) {
      return c >= '0' && c <= '9'   ? c - '0'
             : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                    : -1;
    };
    for (std::size_t j = 0; j < data.size(); j += 2) {
      int a = digit(data[j]), b = digit(data[j + 1]);
      if (a < 0 || b < 0)
        return false;
      raw.push_back(static_cast<char>((a << 4) | b));
    }
    Reader r{raw};
    if (r.U() != 3)
      return false;
    BattleSnapshot s;
    s.round = r.Nonnegative();
    s.phase = static_cast<BattlePhase>(r.Count(4));
    s.active_player_id = r.Count(2);
    s.seed = r.U();
    int n = r.Count(2);
    for (int i = 0; i < n; ++i) {
      PlayerSnapshot p;
      ReadVitals(r, p);
      p.id = r.I();
      if (p.id != i + 1)
        return false;
      p.character_id = r.I();
      if (p.character_id < 1 || p.character_id > 2)
        return false;
      p.energy = r.Nonnegative();
      p.draw_count = r.Nonnegative();
      p.discard_count = r.Nonnegative();
      int k = r.Count(4096);
      for (int j = 0; j < k; ++j) {
        CardSnapshot c;
        c.instance_id = r.I();
        c.card_id = r.I();
        if (c.instance_id <= 0 || c.card_id <= 0)
          return false;
        for (const auto &old : p.hand)
          if (old.instance_id == c.instance_id)
            return false;
        p.hand.push_back(c);
      }
      k = r.Count(256);
      for (int j = 0; j < k; ++j) {
        int id = r.I();
        if (id <= 0)
          return false;
        p.relics.push_back(id);
      }
      for (auto& potion : p.potions) {
        potion = r.Count(3); // Currently registered items 1..3, zero is empty.
      }
      s.players.push_back(p);
    }
    n = r.Count(128);
    for (int i = 0; i < n; ++i) {
      EnemySnapshot e;
      ReadVitals(r, e);
      e.id = r.I();
      e.kind = r.I();
      if (e.id < 101 || e.kind <= 0)
        return false;
      for (const auto &old : s.enemies)
        if (old.id == e.id)
          return false;
      e.enraged = r.Count(1) != 0;
      e.intent.type = static_cast<IntentType>(r.Count(4));
      e.intent.value = r.Nonnegative();
      e.intent.secondary_value = r.Nonnegative();
      e.intent.target_player_id = r.Count(2);
      e.intent.description = r.S();
      e.intent.interrupt.threshold = r.Nonnegative();
      e.intent.interrupt.progress = r.Nonnegative();
      if (e.intent.interrupt.progress > e.intent.interrupt.threshold)
        return false;
      e.intent.opening_block = r.Nonnegative();
      e.intent.reflect_damage = r.Nonnegative();
      int sacrifice_count = r.Count(128);
      for (int j = 0; j < sacrifice_count; ++j) {
        int id = r.I();
        if (id < 101)
          return false;
        e.intent.sacrifices.push_back(id);
      }
      e.intent.skip_action = r.Count(1) != 0;
      e.intent.warning = r.S();
      s.enemies.push_back(e);
    }
    n = r.Count(256);
    for (int i = 0; i < n; ++i)
      s.log.push_back(r.S());
    if (!r.Done())
      return false;
    out = std::move(s);
    return true;
  } catch (const std::exception &) {
    return false;
  }
}
} // namespace wire
