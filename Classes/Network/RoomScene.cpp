#include "Network/RoomScene.h"

#include <algorithm>

#include "Adventure/EnemyView.h"
#include "Adventure/ResultScene.h"
#include "Cards/CardFactory.h"
#include "Cards/CardView.h"
#include "GameSession.h"
#include "UI/UIHelper.h"
#include "ui/CocosGUI.h"
using namespace cocos2d;
namespace {
class Room final : public Scene {
  GameSession* s_;
  Node* body_ = nullptr;
  Label* notice_ = nullptr;
  std::string key_;
  int role_ = 1;
  bool ready_ = false, pending_ = false;
  CardInstanceId selected_ = 0;
  unsigned sent_revision_ = 0, sent_response_ = 0;
  std::string sent_notice_;
  void LabelAt(const std::string& text, Vec2 at, float size = 23) {
    auto* l = ui_helper::CreateLabel(text, size, Color4B::WHITE);
    l->setPosition(at);
    body_->addChild(l);
  }
  void Button(const std::string& title, Vec2 at, std::function<void()> callback,
              bool enabled = true) {
    auto* b = ui_helper::CreateButton(title, {210, 44}, callback);
    b->setPosition(at);
    b->setEnabled(enabled);
    body_->addChild(b);
  }
  void Submit(EntityId target) {
    if (!selected_ || pending_) return;
    auto* net = s_->Network();
    sent_revision_ = net->Revision();
    sent_response_ = net->ResponseSerial();
    sent_notice_ = net->Notice();
    s_->PlayCard(selected_, target);
    pending_ = net->LocalPlayerId() == 2 && net->Revision() == sent_revision_ &&
               net->Notice() == sent_notice_;
    selected_ = 0;
    key_.clear();
  }
  void Choose(CardSnapshot c) {
    if (pending_) return;
    selected_ = c.instance_id;
    auto card = card_factory::Create(c.card_id);
    if (!card) return;
    switch (card->Info().target) {
      case TargetType::Self:
        Submit(s_->LocalPlayerId());
        break;
      case TargetType::NoTarget:
      case TargetType::AllEnemies:
        Submit(0);
        break;
      default:
        key_.clear();
        break;
    }
  }
  void Draw() {
    auto* net = s_->Network();
    body_->removeAllChildren();
    auto stage = net->Stage();
    if (stage == NetStage::Failed) {
      LabelAt("连接已断开或失败，请返回大厅重试", {640, 450}, 28);
      return;
    }
    if (stage == NetStage::Waiting) {
      LabelAt("等待连接 / 等待另一位玩家加入…", {640, 450}, 28);
      return;
    }
    if (stage == NetStage::Room) {
      LabelAt("合作准备室 · 本机 P" + std::to_string(s_->LocalPlayerId()),
              {640, 615}, 32);
      int i = 0;
      for (auto seat : net->Lobby().Seats()) {
        LabelAt(
            "P" + std::to_string(++i) + "  " +
                (seat.present ? (seat.role_id == 1 ? "铁壁战士" : "雾港毒术师")
                              : "等待加入") +
                "  " + (seat.ready ? "已准备" : "未准备"),
            {640, float(510 - i * 65)}, 26);
      }
      Button("选择战士", {380, 260}, [this] {
        role_ = 1;
        ready_ = false;
        s_->Network()->SetReady(role_, false);
        key_.clear();
      });
      Button("选择毒术师", {640, 260}, [this] {
        role_ = 2;
        ready_ = false;
        s_->Network()->SetReady(role_, false);
        key_.clear();
      });
      Button(ready_ ? "取消准备" : "准备", {900, 260}, [this] {
        ready_ = !ready_;
        s_->Network()->SetReady(role_, ready_);
        key_.clear();
      });
      Button(
          "房主开始战斗", {640, 180},
          [this] {
            s_->Discovery().StopAdvertising();
            s_->Network()->StartBattle();
          },
          s_->LocalPlayerId() == 1 && net->Lobby().CanStart());
      return;
    }
    if (stage != NetStage::Fight) return;
    const auto& snap = net->Snapshot();
    bool mine = snap.active_player_id == s_->LocalPlayerId() && !pending_;
    LabelAt("第 " + std::to_string(snap.round) + " 轮 · 当前 P" +
                std::to_string(snap.active_player_id) + " · 种子 " +
                std::to_string(snap.seed),
            {640, 665}, 24);
    int i = 0;
    for (auto player : snap.players) {
      float x = 220 + 330 * i++;
      LabelAt("P" + std::to_string(player.id) + " HP " +
                  std::to_string(player.hp) + " / " +
                  std::to_string(player.max_hp) + " 盾 " +
                  std::to_string(player.block) + " 毒 " +
                  std::to_string(player.poison),
              {x, 560}, 20);
      Button(
          "援护 P" + std::to_string(player.id), {x, 510},
          [this, player] { Submit(player.id); },
          mine && selected_ && player.hp > 0);
    }
    i = 0;
    for (auto enemy : snap.enemies) {
      auto* view = EnemyView::Create(enemy, mine && selected_ && enemy.hp > 0,
                                     [this](EnemyId id) { Submit(id); });
      if (view) {
        view->setPosition(820 + 240 * i++, 365);
        view->setScale(.62f);
        body_->addChild(view);
      }
    }
    const auto& me = snap.players[s_->LocalPlayerId() - 1];
    LabelAt("你的能量：" + std::to_string(me.energy) + "  抽牌堆：" +
                std::to_string(me.draw_count) + "  弃牌堆：" +
                std::to_string(me.discard_count),
            {470, 345}, 22);
    LabelAt(selected_ ? "请选择敌人或援护目标（可取消）"
                      : (mine ? "点击卡牌出牌" : "等待队友行动 / 服务器响应"),
            {470, 305}, 21);
    auto* scroll = ui::ScrollView::create();
    scroll->setDirection(ui::ScrollView::Direction::HORIZONTAL);
    scroll->setContentSize({900, 260});
    scroll->setInnerContainerSize(
        {std::max(900.f, 105.f * me.hand.size()), 260});
    scroll->setPosition({30, 70});
    body_->addChild(scroll);
    i = 0;
    for (auto c : me.hand) {
      auto* card = CardView::Create(c.card_id, c.instance_id == selected_,
                                    [this, c](CardId) { Choose(c); });
      if (card) {
        card->setScale(.46f);
        card->setPosition(70 + 105 * i++, 120);
        scroll->addChild(card);
      }
    }
    Button(
        "结束回合", {1100, 160},
        [this] {
          auto* n = s_->Network();
          sent_revision_ = n->Revision();
          sent_response_ = n->ResponseSerial();
          sent_notice_ = n->Notice();
          s_->EndTurn();
          pending_ = n->LocalPlayerId() == 2 &&
                     n->Revision() == sent_revision_ &&
                     n->Notice() == sent_notice_;
          key_.clear();
        },
        mine);
    Button(
        "取消选牌", {1100, 220},
        [this] {
          selected_ = 0;
          key_.clear();
        },
        selected_ != 0);
    if (!snap.log.empty()) LabelAt(snap.log.back(), {640, 100}, 18);
  }

 public:
  bool Build(GameSession* s) {
    if (!Scene::init()) return false;
    s_ = s;
    addChild(LayerColor::create({12, 25, 38, 255}));
    body_ = Node::create();
    addChild(body_);
    notice_ = ui_helper::CreateLabel("", 18, {255, 190, 150, 255});
    notice_->setPosition(640, 45);
    addChild(notice_);
    auto* back = ui_helper::CreateButton("离开 / 主菜单", {200, 40}, [this] {
      ui_helper::ShowConfirmDialog(this, "离开合作",
                                   "离开将断开连接，是否继续？",
                                   [this] { s_->ReturnToMenu(); });
    });
    back->setPosition(Vec2(1120, 680));
    addChild(back, 5);
    scheduleUpdate();
    return true;
  }
  void update(float) override {
    s_->Tick();
    s_->Discovery().PollDiscoveredRooms();
    auto* n = s_->Network();
    if (!n) return;
    if (n->Stage() == NetStage::Finished) {
      unscheduleUpdate();
      s_->Discovery().StopAdvertising();
      auto data = ResultScene::BuildDataFromCoopSnapshot(n->Snapshot());
      auto* session = s_;
      auto* page = ResultScene::CreateWithData(
          data, {[session] { session->ReturnToMenu(); },
                 [session] { session->ReturnToMenu(); }});
      if (page) {
        // Keep pumping queued terminal frames after the host reaches the result page.
        page->schedule([session](float) { session->Tick(); }, "coop-network-pump");
        Director::getInstance()->replaceScene(page);
      }
      return;
    }
    if (pending_ &&
        (n->Revision() != sent_revision_ ||
         n->ResponseSerial() != sent_response_ || n->Notice() != sent_notice_ ||
         n->Stage() == NetStage::Failed))
      pending_ = false;
    std::string key = std::to_string(int(n->Stage())) + n->Lobby().Encode() +
                      std::to_string(n->Revision()) +
                      std::to_string(selected_) + (pending_ ? "p" : "");
    if (key != key_) {
      key_ = key;
      Draw();
    }
    notice_->setString(n->Notice());
  }
};
}  // namespace
Scene* RoomScene::CreateScene(GameSession* s) {
  if (!s) return nullptr;
  auto* p = new Room;
  if (!p->Build(s)) {
    delete p;
    return nullptr;
  }
  p->autorelease();
  return p;
}
