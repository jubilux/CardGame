#include "Network/LanDiscovery.h"

#include <chrono>
#include <map>

#include "Network/SocketPlatform.h"
using namespace net_detail;
struct LanDiscovery::Impl {
  Runtime runtime;
  Socket advert = invalid, scan = invalid;
  std::string packet;
  std::chrono::steady_clock::time_point next{};
  std::map<std::string, std::pair<RoomAdvert, std::chrono::steady_clock::time_point>> rooms;
};
LanDiscovery::LanDiscovery() : impl_(std::make_unique<Impl>()) {}
LanDiscovery::~LanDiscovery() {
  StopAdvertising();
  StopScanning();
}
void LanDiscovery::StopAdvertising() {
  auto& i = *impl_;
  if (i.advert != invalid) net_detail::Close(i.advert);
  i.advert = invalid;
  i.packet.clear();
}
void LanDiscovery::StopScanning() {
  auto& i = *impl_;
  if (i.scan != invalid) net_detail::Close(i.scan);
  i.scan = invalid;
  i.rooms.clear();
}
bool LanDiscovery::StartAdvertising(const std::string& name, unsigned short port) {
  StopAdvertising();
  auto& i = *impl_;
  if (!i.runtime.ok || name.empty() || name.size() > 96 || port == 0) return false;
  i.advert = socket(AF_INET, SOCK_DGRAM, 0);
  if (i.advert == invalid) return false;
  if (!Nonblock(i.advert) || !Option(i.advert, SO_BROADCAST)) {
    StopAdvertising();
    return false;
  }
  i.packet = "FH01";
  i.packet.push_back(static_cast<char>(port >> 8));
  i.packet.push_back(static_cast<char>(port & 255));
  i.packet += name;
  i.next = {};
  return true;
}
bool LanDiscovery::StartScanning() {
  StopScanning();
  auto& i = *impl_;
  if (!i.runtime.ok) return false;
  i.scan = socket(AF_INET, SOCK_DGRAM, 0);
  if (i.scan == invalid) return false;
  Option(i.scan, SO_REUSEADDR);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  a.sin_port = htons(config::kUdpDiscoveryPort);
  if (!Nonblock(i.scan) || bind(i.scan, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) {
    StopScanning();
    return false;
  }
  return true;
}
std::vector<RoomAdvert> LanDiscovery::PollDiscoveredRooms() {
  auto& i = *impl_;
  auto now = std::chrono::steady_clock::now();
  if (i.advert != invalid && now >= i.next) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(config::kUdpDiscoveryPort);
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    sendto(i.advert, i.packet.data(), static_cast<int>(i.packet.size()), 0,
           reinterpret_cast<sockaddr*>(&a), sizeof(a));
    i.next = now + std::chrono::seconds(1);
  }
  if (i.scan != invalid) {
    for (int budget = 0; budget < 64; ++budget) {
      char b[256];
      sockaddr_in a{};
#ifdef _WIN32
      int len = sizeof(a);
#else
      socklen_t len = sizeof(a);
#endif
      int n = recvfrom(i.scan, b, sizeof(b), 0, reinterpret_cast<sockaddr*>(&a), &len);
      if (n < 0) break;
      if (n < 7 || n > 102 || std::string(b, 4) != "FH01") continue;
      unsigned short port = static_cast<unsigned short>((static_cast<unsigned char>(b[4]) << 8) |
                                                        static_cast<unsigned char>(b[5]));
      if (!port) continue;
      char ip[INET_ADDRSTRLEN]{};
      if (!inet_ntop(AF_INET, &a.sin_addr, ip, sizeof(ip))) continue;
      RoomAdvert room{std::string(b + 6, n - 6), ip, port};
      i.rooms[room.host_ip + ":" + std::to_string(port)] = {room, now};
    }
  }
  std::vector<RoomAdvert> result;
  for (auto it = i.rooms.begin(); it != i.rooms.end();) {
    if (now - it->second.second > std::chrono::seconds(3))
      it = i.rooms.erase(it);
    else {
      result.push_back(it->second.first);
      ++it;
    }
  }
  return result;
}
