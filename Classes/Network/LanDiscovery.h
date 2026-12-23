#pragma once
#include <memory>
#include <string>
#include <vector>

#include "Common/GameConfig.h"
struct RoomAdvert {
  std::string room_name, host_ip;
  unsigned short port = config::kTcpPort;
};
class LanDiscovery {
 public:
  LanDiscovery();
  ~LanDiscovery();
  bool StartAdvertising(const std::string& name, unsigned short port);
  void StopAdvertising();
  bool StartScanning();
  void StopScanning();
  std::vector<RoomAdvert> PollDiscoveredRooms();

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
