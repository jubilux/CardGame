#pragma once
#include <cstdint>
#include <string>

#include "Common/BattleSnapshot.h"
enum class MessageType {
  JoinRoom,
  RoomInfo,
  PlayerReady,
  StartBattle,
  PlayCardRequest,
  EndTurnRequest,
  ActionRejected,
  BattleSnapshot,
  BattleFinished
};
struct NetworkMessage {
  MessageType type = MessageType::JoinRoom;
  std::uint32_t sequence_no = 0;
  std::string payload;
};
namespace wire {
constexpr std::size_t kMaxFrame = 65536;
std::string Pack(const NetworkMessage& msg);
bool Unpack(const std::string& frame, NetworkMessage& out_msg);
std::string Encode(const BattleSnapshot& snapshot);
bool Decode(const std::string& data, BattleSnapshot& out_snapshot);
}  // namespace wire
