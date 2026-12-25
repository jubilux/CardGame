#pragma once
#include "Battle/BattleManager.h"
#include "Network/NetworkManager.h"
#include "Network/NetworkMessage.h"
#include "Network/RoomManager.h"
enum class NetStage { Idle, Waiting, Room, Fight, Finished, Failed };
class NetworkBattleSync {
 public:
  void OpenHost(unsigned seed = 0);
  void OpenGuest(const std::string& host_ip);
  void Tick();
  void SetReady(int role_id, bool ready);
  void StartBattle();
  void SubmitAction(CardInstanceId card_id, EntityId target_id, bool end_turn);
  PlayerId LocalPlayerId() const;
  unsigned Revision() const;
  unsigned ResponseSerial() const { return response_serial_; }
  NetStage Stage() const;
  const RoomManager& Lobby() const;
  const std::string& Notice() const;
  const BattleSnapshot& Snapshot() const;

 private:
  void Send(MessageType type, std::uint32_t seq, const std::string& payload);
  void Handle(const NetworkMessage& m);
  void Publish();
  void Act(PlayerId actor, CardInstanceId card, EntityId target, bool end, std::uint32_t seq);
  NetworkManager net_;
  RoomManager room_;
  BattleManager battle_;
  BattleSnapshot snapshot_;
  NetStage stage_ = NetStage::Idle;
  bool host_ = false, joined_ = false;
  unsigned seed_ = 1, revision_ = 0, response_serial_ = 0;
  std::uint32_t outgoing_ = 0, last_peer_ = 0;
  std::string notice_;
};
