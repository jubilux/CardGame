#include "GameSession.h"

#include <random>

#include "Adventure/MapScene.h"
#include "Adventure/ResultScene.h"
#include "Adventure/RewardScene.h"
#include "Battle/BattleScene.h"
#include "MainMenuScene.h"
#include "Network/RoomScene.h"
namespace {
void Go(cocos2d::Scene* page) {
  if (page) cocos2d::Director::getInstance()->replaceScene(page);
}
}  // namespace
GameSession& GameSession::Instance() {
  static GameSession session;
  return session;
}
void GameSession::StartSoloRun(int role, unsigned seed) {
  ReturnToMenu();
  role_ = role;
  seed_ = seed ? seed : std::random_device{}();
  adventure_ = std::make_unique<AdventureManager>(role_, seed_);
  ShowAdventure();
}
void GameSession::ReturnToMenu() {
  discovery_.StopAdvertising();
  discovery_.StopScanning();
  network_.reset();
  adventure_.reset();
  notice_.clear();
  Go(MainMenuScene::CreateScene(this));
}
void GameSession::RestartCurrentMode() {
  if (IsCoop()) {
    ReturnToMenu();
    return;
  }
  StartSoloRun(role_, seed_);
}
void GameSession::OpenHostRoom(unsigned seed) {
  network_ = std::make_unique<NetworkBattleSync>();
  network_->OpenHost(seed);
  if (network_->Stage() != NetStage::Failed)
    discovery_.StartAdvertising("雾港合作房间", config::kTcpPort);
  Go(RoomScene::CreateScene(this));
}
void GameSession::JoinRoom(const std::string& ip) {
  discovery_.StopScanning();
  network_ = std::make_unique<NetworkBattleSync>();
  network_->OpenGuest(ip);
  Go(RoomScene::CreateScene(this));
}
void GameSession::Tick() {
  if (network_) network_->Tick();
}
bool GameSession::IsCoop() const { return !!network_; }
PlayerId GameSession::LocalPlayerId() const {
  return network_ ? network_->LocalPlayerId() : 1;
}
unsigned GameSession::CurrentSeed() const {
  return network_ && network_->Snapshot().seed ? network_->Snapshot().seed
                                               : seed_;
}
BattleSnapshot GameSession::GetSnapshot() const {
  return network_ ? network_->Snapshot() : final_;
}
const std::string& GameSession::LastNotice() const {
  return network_ ? network_->Notice() : notice_;
}
AdventureManager* GameSession::Adventure() { return adventure_.get(); }
NetworkBattleSync* GameSession::Network() { return network_.get(); }
LanDiscovery& GameSession::Discovery() { return discovery_; }
void GameSession::PlayCard(CardInstanceId id, EntityId target) {
  if (network_) network_->SubmitAction(id, target, false);
}
void GameSession::EndTurn() {
  if (network_) network_->SubmitAction(0, 0, true);
}
bool GameSession::EnterMapNode(NodeId id) {
  if (!adventure_) return false;
  BattleSetup setup;
  if (!adventure_->EnterNode(id, setup)) return false;
  if (adventure_->Step() == AdventureStep::Battle) {
    auto* page = BattleScene::CreateScene(setup);
    if (!page) return false;
    page->SetSoloCallbacks(
        [this](const BattleSnapshot& s) {
          final_ = s;
          adventure_->FinishBattle(s);
          ShowAdventure();
        },
        [this] { ReturnToMenu(); });
    Go(page);
  } else
    ShowAdventure();
  return true;
}
bool GameSession::ChooseCampHeal() {
  if (!adventure_ || !adventure_->ChooseCampHeal()) return false;
  ShowAdventure();
  return true;
}
bool GameSession::ChooseCampRelic(RelicId id) {
  if (!adventure_ || !adventure_->ChooseCampRelic(id)) return false;
  ShowAdventure();
  return true;
}
bool GameSession::TakeReward(CardId id) {
  if (!adventure_ || !adventure_->TakeRewardCard(id)) return false;
  ShowAdventure();
  return true;
}
bool GameSession::SkipReward() {
  if (!adventure_ || !adventure_->SkipReward()) return false;
  ShowAdventure();
  return true;
}
void GameSession::ShowAdventure() {
  if (!adventure_) return;
  switch (adventure_->Step()) {
    case AdventureStep::Map:
      Go(MapScene::CreateWithData(
          MapScene::BuildDataFromAdventure(*adventure_),
          {[this](NodeId id) { EnterMapNode(id); },
           [this] { RestartCurrentMode(); }, [this] { ReturnToMenu(); }}));
      break;
    case AdventureStep::Reward:
    case AdventureStep::Camp:
      Go(RewardScene::CreateWithData(
          RewardScene::BuildDataFromAdventure(*adventure_),
          {[this](CardId id) { TakeReward(id); }, [this] { SkipReward(); },
           [this] { ChooseCampHeal(); },
           [this](RelicId id) { ChooseCampRelic(id); },
           [this] { ReturnToMenu(); }}));
      break;
    case AdventureStep::Won:
    case AdventureStep::Lost:
      Go(ResultScene::CreateWithData(
          ResultScene::BuildDataFromAdventure(*adventure_),
          {[this] { RestartCurrentMode(); }, [this] { ReturnToMenu(); }}));
      break;
    default:
      break;
  }
}
