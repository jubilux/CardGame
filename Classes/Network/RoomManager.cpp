#include "Network/RoomManager.h"
RoomManager::RoomManager() { seats_[0].present = true; }
const std::array<Seat, 2>& RoomManager::Seats() const { return seats_; }
bool RoomManager::SetPeerPresent(bool present) {
  seats_[1] = Seat{present, 1, false};
  seats_[0].ready = false;
  return true;
}
bool RoomManager::UpdateSeat(PlayerId id, int role, bool ready) {
  if (id < 1 || id > 2 || role < 1 || role > 2 || !seats_[id - 1].present) return false;
  auto& s = seats_[id - 1];
  s.role_id = role;
  s.ready = ready;
  return true;
}
bool RoomManager::CanStart() const {
  return seats_[0].present && seats_[1].present && seats_[0].ready && seats_[1].ready;
}
std::string RoomManager::Encode() const {
  std::string s;
  for (auto seat : seats_) {
    s += seat.present ? '1' : '0';
    s += static_cast<char>('0' + seat.role_id);
    s += seat.ready ? '1' : '0';
  }
  return s;
}
bool RoomManager::Decode(const std::string& text) {
  if (text.size() != 6) return false;
  auto copy = seats_;
  for (int i = 0; i < 2; ++i) {
    int p = i * 3;
    if ((text[p] != '0' && text[p] != '1') || (text[p + 1] != '1' && text[p + 1] != '2') ||
        (text[p + 2] != '0' && text[p + 2] != '1'))
      return false;
    copy[i] = {text[p] == '1', text[p + 1] - '0', text[p + 2] == '1'};
    if (!copy[i].present && copy[i].ready) return false;
  }
  if (!copy[0].present) return false;
  seats_ = copy;
  return true;
}
