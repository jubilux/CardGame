#include <chrono>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <thread>

#include "Cards/CardFactory.h"
#include "Network/LanDiscovery.h"
#include "Network/NetworkBattleSync.h"
#include "Network/SocketPlatform.h"
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error("Check failed at line " +                       \
                               std::to_string(__LINE__) + ": " #x);            \
  } while (false)
void Until(const std::function<bool()> &condition,
           const std::function<void()> &tick) {
  auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!condition()) {
    CHECK(std::chrono::steady_clock::now() < until);
    tick();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}
std::string Framed(const std::string &f) {
  auto n = static_cast<unsigned>(f.size());
  std::string s;
  for (int b = 24; b >= 0; b -= 8)
    s.push_back(static_cast<char>((n >> b) & 255));
  return s + f;
}
void Codec() {
  NetworkMessage m{MessageType::ActionRejected, 123,
                   std::string("abc\0xyz", 7)},
      out;
  auto bytes = wire::Pack(m);
  CHECK(wire::Unpack(bytes, out));
  CHECK(out.payload == m.payload && out.sequence_no == 123);
  for (std::size_t n = 0; n < bytes.size(); ++n)
    CHECK(!wire::Unpack(bytes.substr(0, n), out));
  CHECK(!wire::Unpack(bytes + "x", out));
  bytes[0] = '1';
  CHECK(!wire::Unpack(bytes, out));
  BattleSnapshot s;
  s.round = 3;
  s.seed = 987;
  s.phase = BattlePhase::PlayerTurn;
  s.active_player_id = 1;
  PlayerSnapshot p;
  p.id = 1;
  p.character_id = 1;
  p.hp = 40;
  p.max_hp = 48;
  p.energy = 2;
  p.block = 7;
  p.poison = 3;
  p.draw_count = 8;
  p.discard_count = 2;
  p.hand = {{99, 5}, {100, 6}};
  p.relics = {1, 2, 4};
  s.players = {p};
  EnemySnapshot e;
  e.id = 101;
  e.kind = 4;
  e.hp = 20;
  e.max_hp = 44;
  e.enraged = true;
  e.intent.type = IntentType::BuffAttack;
  e.intent.value = 10;
  e.intent.secondary_value = 4;
  e.intent.target_player_id = 1;
  e.intent.description = "enraged";
  e.intent.interrupt.threshold = 12;
  e.intent.interrupt.progress = 7;
  e.intent.opening_block = 9;
  e.intent.reflect_damage = 2;
  e.intent.sacrifices = {102, 103};
  e.intent.skip_action = true;
  e.intent.warning = "sacrifice warning";
  s.enemies = {e};
  s.log = {"poison", std::string("a\0b", 3)};
  auto enc = wire::Encode(s);
  BattleSnapshot decoded;
  CHECK(wire::Decode(enc, decoded));
  CHECK(wire::Encode(decoded) == enc);
  CHECK(decoded.enemies[0].intent.interrupt.threshold == 12);
  CHECK(decoded.enemies[0].intent.interrupt.progress == 7);
  CHECK(decoded.enemies[0].intent.opening_block == 9);
  CHECK(decoded.enemies[0].intent.reflect_damage == 2);
  CHECK(decoded.enemies[0].intent.sacrifices ==
        std::vector<EnemyId>({102, 103}));
  CHECK(decoded.enemies[0].intent.skip_action);
  CHECK(decoded.enemies[0].intent.warning == "sacrifice warning");
  for (std::size_t n = 0; n < enc.size(); ++n) {
    CHECK(!wire::Decode(enc.substr(0, n), decoded));
    CHECK(wire::Encode(decoded) == enc);
  }
  CHECK(!wire::Decode(enc + "x", decoded));
  std::cout << "codec: roundtrip, truncation, unchanged-on-failure passed\n";
}
void Rooms() {
  RoomManager r;
  CHECK(!r.CanStart());
  CHECK(!r.UpdateSeat(2, 1, true));
  r.SetPeerPresent(true);
  CHECK(r.UpdateSeat(1, 1, true));
  CHECK(r.UpdateSeat(2, 2, true));
  CHECK(r.CanStart());
  RoomManager copy;
  CHECK(copy.Decode(r.Encode()));
  auto before = copy.Encode();
  CHECK(!copy.Decode("11109x"));
  CHECK(copy.Encode() == before);
  r.SetPeerPresent(false);
  CHECK(!r.CanStart());
  std::cout << "rooms: ready, role bounds, atomic decode passed\n";
}
void Tcp() {
  NetworkManager host, guest;
  CHECK(host.Host(0));
  CHECK(guest.Join("127.0.0.1", host.BoundPort()));
  std::vector<std::string> h, g;
  Until([&] { return host.IsConnected() && guest.IsConnected(); },
        [&] {
          CHECK(host.Poll(h));
          CHECK(guest.Poll(g));
        });
  CHECK(guest.SendFrame("one"));
  CHECK(guest.SendFrame("two"));
  CHECK(guest.SendFrame(std::string(50000, 'z')));
  Until([&] { return h.size() == 3; },
        [&] {
          CHECK(host.Poll(h));
          CHECK(guest.Poll(g));
        });
  CHECK(h[0] == "one" && h[1] == "two" && h[2] == std::string(50000, 'z'));
  guest.Close();
  Until([&] { return !host.IsConnected(); }, [&] { host.Poll(h); });
  CHECK(!guest.Join("invalid", 123));
  CHECK(!guest.SendFrame("x"));
  std::cout << "TCP: loopback, ordered large frames, disconnect passed\n";
}
void RawFrames() {
  using namespace net_detail;
  Runtime runtime;
  NetworkManager host;
  CHECK(host.Host(0));
  Socket raw = socket(AF_INET, SOCK_STREAM, 0);
  CHECK(raw != invalid);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(host.BoundPort());
  inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
  CHECK(connect(raw, reinterpret_cast<sockaddr *>(&a), sizeof(a)) == 0);
  std::vector<std::string> frames;
  CHECK(host.Poll(frames));
  auto f = Framed("split");
  CHECK(net_detail::Send(raw, f.data(), 2) == 2);
  CHECK(host.Poll(frames));
  CHECK(frames.empty());
  auto rest = f.substr(2) + Framed("glued");
  CHECK(net_detail::Send(raw, rest.data(), static_cast<int>(rest.size())) ==
        static_cast<int>(rest.size()));
  Until([&] { return frames.size() == 2; }, [&] { CHECK(host.Poll(frames)); });
  CHECK(frames[0] == "split" && frames[1] == "glued");
  std::string bad(4, '\0');
  CHECK(net_detail::Send(raw, bad.data(), 4) == 4);
  Until([&] { return !host.IsConnected(); }, [&] { host.Poll(frames); });
  net_detail::Close(raw);
  std::cout << "TCP: explicit partial header, coalesced frames, zero length "
               "rejected\n";
}
void Sync() {
  NetworkBattleSync h, g;
  h.OpenHost(12345);
  CHECK(h.Stage() != NetStage::Failed);
  g.OpenGuest("127.0.0.1");
  auto tick = [&] {
    h.Tick();
    g.Tick();
  };
  Until(
      [&] {
        return h.Stage() == NetStage::Room && g.Stage() == NetStage::Room;
      },
      tick);
  h.StartBattle();
  CHECK(h.Stage() == NetStage::Room);
  h.SetReady(1, true);
  g.SetReady(2, true);
  Until([&] { return h.Lobby().CanStart(); }, tick);
  h.StartBattle();
  Until([&] { return g.Revision() == h.Revision() && g.Revision() > 0; }, tick);
  CHECK(wire::Encode(h.Snapshot()) == wire::Encode(g.Snapshot()));
  auto unchanged = wire::Encode(h.Snapshot());
  g.SubmitAction(2, 101, false);
  Until([&] { return !g.Notice().empty(); }, tick);
  CHECK(wire::Encode(h.Snapshot()) == unchanged);

  const auto response_serial = g.ResponseSerial();
  g.SubmitAction(2, 101, false);
  Until([&] { return g.ResponseSerial() > response_serial; }, tick);
  CHECK(wire::Encode(h.Snapshot()) == unchanged);

  // An independent real BattleManager is the oracle for every accepted
  // operation.
  BattleSetup setup;
  setup.mode = GameMode::Cooperative;
  setup.seed = 12345;
  setup.enemy_kinds = {1, 2};
  PlayerSetup warrior, alchemist;
  warrior.character_id = 1;
  warrior.hp = 48;
  warrior.deck = {1, 1, 1, 2, 3, 3, 3, 4, 9, 8};
  warrior.relics = {1, 2, 4};
  alchemist.character_id = 2;
  alchemist.hp = 40;
  alchemist.deck = {1, 1, 3, 3, 5, 5, 5, 6, 7, 8};
  alchemist.relics = {1, 2, 3};
  setup.players = {warrior, alchemist};
  BattleManager oracle;
  CHECK(oracle.StartBattle(setup).IsOk());
  CHECK(wire::Encode(oracle.GetSnapshot()) == wire::Encode(h.Snapshot()));
  unsigned steps = 0, host_plays = 0, guest_plays = 0;
  while (!h.Snapshot().IsFinished()) {
    CHECK(++steps < 1000);
    auto before = h.Snapshot();
    auto actor = before.active_player_id;
    auto &sender = actor == 1 ? h : g;
    auto revision = h.Revision();
    bool played = false;
    for (const auto &card : before.players[actor - 1].hand) {
      std::vector<int> targets = {0, actor, actor == 1 ? 2 : 1};
      for (const auto &enemy : before.enemies)
        if (enemy.hp > 0)
          targets.push_back(enemy.id);
      for (int target : targets) {
        if (oracle.SubmitPlayCard({actor, card.instance_id, target, 0})
                .IsOk()) {
          sender.SubmitAction(card.instance_id, target, false);
          played = true;
          if (actor == 1)
            ++host_plays;
          else
            ++guest_plays;
          break;
        }
      }
      if (played)
        break;
    }
    if (!played) {
      CHECK(oracle.SubmitEndTurn(actor).IsOk());
      sender.SubmitAction(0, 0, true);
    }
    Until(
        [&] { return h.Revision() > revision && g.Revision() == h.Revision(); },
        tick);
    CHECK(wire::Encode(h.Snapshot()) == wire::Encode(g.Snapshot()));
    CHECK(wire::Encode(h.Snapshot()) == wire::Encode(oracle.GetSnapshot()));
  }
  CHECK(host_plays > 0 && guest_plays > 0);
  CHECK(h.Stage() == NetStage::Finished && g.Stage() == NetStage::Finished);
  CHECK(h.Snapshot().phase == BattlePhase::Victory);
  std::cout << "sync: real BattleManager, both players, " << steps
            << " operations, per-step oracle equality and victory passed\n";
}
void Duplicates() {
  NetworkBattleSync h;
  NetworkManager peer;
  h.OpenHost(8);
  CHECK(peer.Join("127.0.0.1", config::kTcpPort));
  std::vector<std::string> frames;
  auto tick = [&] {
    h.Tick();
    CHECK(peer.Poll(frames));
  };
  Until([&] { return peer.IsConnected(); }, tick);
  CHECK(peer.SendFrame(wire::Pack({MessageType::JoinRoom, 0, ""})));
  Until([&] { return h.Stage() == NetStage::Room; }, tick);
  h.SetReady(1, true);
  CHECK(peer.SendFrame(wire::Pack({MessageType::PlayerReady, 0, "2 1"})));
  Until([&] { return h.Lobby().CanStart(); }, tick);
  h.StartBattle();
  h.SubmitAction(0, 0, true);
  auto request = wire::Pack({MessageType::EndTurnRequest, 1, ""});
  CHECK(peer.SendFrame(request));
  Until([&] { return h.Snapshot().active_player_id == 1; }, tick);
  auto rev = h.Revision();
  CHECK(peer.SendFrame(request));
  Until(
      [&] {
        for (const auto &f : frames) {
          NetworkMessage m;
          if (wire::Unpack(f, m) && m.type == MessageType::ActionRejected)
            return true;
        }
        return false;
      },
      tick);
  CHECK(h.Revision() == rev);
  peer.Close();
  Until([&] { return h.Stage() == NetStage::Failed; }, [&] { h.Tick(); });
  std::cout
      << "sync: duplicate sequence rejected, disconnect surfaced passed\n";
}
int main() {
  try {
    Codec();
    Rooms();
    Tcp();
    RawFrames();
    Sync();
    Duplicates();
    LanDiscovery d;
    CHECK(!d.StartAdvertising("", 27940));
    CHECK(!d.StartAdvertising("room", 0));
    CHECK(d.StartScanning());
    CHECK(d.StartAdvertising("test-room", 27940));
    d.PollDiscoveredRooms();
    net_detail::Socket udp = socket(AF_INET, SOCK_DGRAM, 0);
    CHECK(udp != net_detail::invalid);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(config::kUdpDiscoveryPort);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
    std::string packet = "FH01";
    packet.push_back(static_cast<char>(27940 >> 8));
    packet.push_back(static_cast<char>(27940 & 255));
    packet += "loopback-room";
    CHECK(sendto(udp, packet.data(), static_cast<int>(packet.size()), 0,
                 reinterpret_cast<sockaddr *>(&address), sizeof(address)) > 0);
    bool found = false;
    Until([&] { return found; },
          [&] {
            for (const auto &room : d.PollDiscoveredRooms())
              if (room.room_name == "loopback-room" &&
                  room.host_ip == "127.0.0.1" && room.port == 27940)
                found = true;
          });
    net_detail::Close(udp);
    d.StopScanning();
    d.StopAdvertising();
    std::cout << "UDP lifecycle and real loopback datagram discovery passed "
                 "(physical LAN "
                 "discovery pending)\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
