#include "Network/LobbyScene.h"

#include "GameSession.h"
#include "Network/RoomScene.h"
#include "UI/UIHelper.h"
#include "ui/CocosGUI.h"
using namespace cocos2d;
namespace {
class Lobby final : public Scene {
  GameSession* session_;
  ui::TextField* ip_ = nullptr;
  Node* rooms_ = nullptr;
  std::string listed_;
  void Button(const std::string& title, Vec2 pos,
              std::function<void()> action) {
    auto* b = ui_helper::CreateButton(title, {240, 48}, action);
    b->setPosition(pos);
    addChild(b);
  }

 public:
  bool Build(GameSession* s) {
    if (!Scene::init()) return false;
    session_ = s;
    addChild(LayerColor::create({12, 25, 38, 255}));
    auto* title =
        ui_helper::CreateLabel("局域网合作大厅", 36, {240, 210, 150, 255});
    title->setPosition(640, 650);
    addChild(title);
    ip_ = ui::TextField::create("输入房主 IPv4，例如 192.168.1.5", "Arial", 26);
    ip_->setPosition({640, 535});
    ip_->setMaxLengthEnabled(true);
    ip_->setMaxLength(15);
    addChild(ip_);
    Button("创建房间", {350, 445}, [this] {
      session_->Discovery().StopScanning();
      session_->OpenHostRoom();
    });
    Button("加入房间", {640, 445},
           [this] { session_->JoinRoom(ip_->getString()); });
    Button("扫描房间", {930, 445}, [this] {
      if (!session_->Discovery().StartScanning())
        ui_helper::ShowToast(this, "无法启动 UDP 扫描", true);
    });
    Button("返回主菜单", {640, 70}, [this] { session_->ReturnToMenu(); });
    auto* hint = ui_helper::CreateLabel(
        "两台电脑连接同一局域网；防火墙允许 TCP 27940 / UDP 27941", 19,
        Color4B::WHITE);
    hint->setPosition(640, 125);
    addChild(hint);
    rooms_ = Node::create();
    addChild(rooms_);
    session_->Discovery().StartScanning();
    scheduleUpdate();
    return true;
  }
  void update(float) override {
    auto rooms = session_->Discovery().PollDiscoveredRooms();
    std::string key;
    for (auto& r : rooms)
      key += r.host_ip + r.room_name + std::to_string(r.port);
    if (key == listed_) return;
    listed_ = key;
    rooms_->removeAllChildren();
    int n = 0;
    for (auto room : rooms) {
      if (n >= 4) break;
      auto* b = ui_helper::CreateButton(
          room.room_name + "  " + room.host_ip, {700, 46},
          [this, room] { session_->JoinRoom(room.host_ip); });
      b->setPosition(Vec2(640, 350 - 55 * n++));
      rooms_->addChild(b);
    }
  }
};
}  // namespace
Scene* LobbyScene::CreateScene(GameSession* s) {
  if (!s) return nullptr;
  auto* p = new Lobby;
  if (!p->Build(s)) {
    delete p;
    return nullptr;
  }
  p->autorelease();
  return p;
}
