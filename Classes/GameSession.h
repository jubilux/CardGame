#pragma once
#include <memory>

#include "Adventure/AdventureManager.h"
#include "Network/LanDiscovery.h"
#include "Network/NetworkBattleSync.h"
class GameSession {
 public:
  static GameSession& Instance();
  void StartSoloRun(int role_id, unsigned seed = 0);
  void RestartCurrentMode();
  void ReturnToMenu();
  void OpenHostRoom(unsigned seed = 0);
  void JoinRoom(const std::string& ip);
  bool EnterMapNode(NodeId id);
  bool ChooseCampHeal();
  bool ChooseCampRelic(RelicId id);
  bool TakeReward(CardId id);
  bool SkipReward();
  void PlayCard(CardInstanceId id, EntityId target);
  void EndTurn();
  void Tick();
  bool IsCoop() const;
  PlayerId LocalPlayerId() const;
  unsigned CurrentSeed() const;
  BattleSnapshot GetSnapshot() const;
  const std::string& LastNotice() const;
  AdventureManager* Adventure();
  NetworkBattleSync* Network();
  LanDiscovery& Discovery();
  void ShowAdventure();

 private:
  std::unique_ptr<AdventureManager> adventure_;
  std::unique_ptr<NetworkBattleSync> network_;
  LanDiscovery discovery_;
  BattleSnapshot final_;
  int role_ = 1;
  unsigned seed_ = 1;
  std::string notice_;
};
