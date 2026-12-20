#pragma once
#include <array>
#include <string>

#include "Common/GameConfig.h"
struct Seat {
  bool present = false;
  int role_id = 1;
  bool ready = false;
};
class RoomManager {
 public:
  RoomManager();
  const std::array<Seat, 2>& Seats() const;
  bool SetPeerPresent(bool present);
  bool UpdateSeat(PlayerId player_id, int role_id, bool ready);
  bool CanStart() const;
  std::string Encode() const;
  bool Decode(const std::string& text);

 private:
  std::array<Seat, 2> seats_{};
};
