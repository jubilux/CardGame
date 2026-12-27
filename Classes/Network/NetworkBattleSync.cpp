#include "Network/NetworkBattleSync.h"

#include <chrono>
#include <limits>
#include <sstream>
namespace {
    bool TwoInts(const std::string& s, int& a, int& b) {
        std::istringstream in(s);
        if (!(in >> a >> b)) return false;
        in >> std::ws;
        return in.eof();
    }
}  // namespace
void NetworkBattleSync::OpenHost(unsigned seed) {
    net_.Close();
    host_ = true;
    joined_ = false;
    room_ = RoomManager{};
    snapshot_ = {};
    revision_ = outgoing_ = last_peer_ = 0;
    notice_.clear();
    seed_ = seed ? seed
        : static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count());
    stage_ = net_.Host(config::kTcpPort) ? NetStage::Waiting : NetStage::Failed;
    if (stage_ == NetStage::Failed) notice_ = "Cannot listen on TCP port";
}
void NetworkBattleSync::OpenGuest(const std::string& ip) {
    net_.Close();
    host_ = false;
    joined_ = false;
    room_ = RoomManager{};
    snapshot_ = {};
    revision_ = outgoing_ = last_peer_ = 0;
    notice_.clear();
    stage_ = net_.Join(ip, config::kTcpPort) ? NetStage::Waiting : NetStage::Failed;
    if (stage_ == NetStage::Failed) notice_ = "Invalid address or connection failed";
}
void NetworkBattleSync::Send(MessageType t, std::uint32_t seq, const std::string& p) {
    if (!net_.SendFrame(wire::Pack({ t, seq, p }))) {
        stage_ = NetStage::Failed;
        notice_ = "Network send queue unavailable";
    }
}
void NetworkBattleSync::Tick() {
    if (stage_ == NetStage::Idle || stage_ == NetStage::Failed) return;
    std::vector<std::string> frames;
    if (!net_.Poll(frames)) {
        stage_ = NetStage::Failed;
        notice_ = "Connection closed; return to lobby to reconnect";
        return;
    }
    if (!host_ && net_.IsConnected() && !joined_) {
        joined_ = true;
        Send(MessageType::JoinRoom, 0, "");
    }
    for (const auto& f : frames) {
        NetworkMessage m;
        if (!wire::Unpack(f, m)) {
            stage_ = NetStage::Failed;
            notice_ = "Invalid protocol frame";
            net_.Close();
            return;
        }
        Handle(m);
        if (stage_ == NetStage::Failed) return;
    }
}
void NetworkBattleSync::SetReady(int role, bool ready) {
    if (stage_ != NetStage::Room) return;
    if (host_) {
        if (room_.UpdateSeat(1, role, ready)) Send(MessageType::RoomInfo, 0, room_.Encode());
    }
    else if (role >= 1 && role <= 2)
        Send(MessageType::PlayerReady, 0, std::to_string(role) + " " + (ready ? "1" : "0"));
}
void NetworkBattleSync::StartBattle(Difficulty difficulty) {
    if (!host_ || stage_ != NetStage::Room || !room_.CanStart()) return;
    BattleSetup setup;
    setup.mode = GameMode::Cooperative;
    setup.difficulty = difficulty;
    setup.seed = seed_;
    setup.enemy_kinds = { 1, 2 };
    for (auto seat : room_.Seats()) {
        PlayerSetup p;
        p.character_id = seat.role_id;
        p.hp = seat.role_id == 1 ? 48 : 40;
        p.deck = seat.role_id == 1 ? std::vector<CardId>{1, 1, 1, 2, 3, 3, 3, 4, 9, 8}
        : std::vector<CardId>{ 1, 1, 3, 3, 5, 5, 5, 6, 7, 8 };
        p.relics = seat.role_id == 1 ? std::vector<RelicId>{1, 2, 4} : std::vector<RelicId>{ 1, 2, 3 };
        setup.players.push_back(p);
    }
    auto result = battle_.StartBattle(setup);
    if (!result.IsOk()) {
        notice_ = result.message;
        return;
    }
    stage_ = NetStage::Fight;
    Send(MessageType::StartBattle, 0, "");
    Publish();
}
void NetworkBattleSync::Publish() {
    snapshot_ = battle_.GetSnapshot();
    ++revision_;
    Send(snapshot_.IsFinished() ? MessageType::BattleFinished : MessageType::BattleSnapshot,
        revision_, wire::Encode(snapshot_));
    if (stage_ != NetStage::Failed && snapshot_.IsFinished()) stage_ = NetStage::Finished;
}
void NetworkBattleSync::Act(PlayerId actor, int card, int target, bool end, std::uint32_t seq) {
    auto result =
        end ? battle_.SubmitEndTurn(actor) : battle_.SubmitPlayCard({ actor, card, target, seq });
    if (result.IsOk()) {
        notice_.clear();
        Publish();
    }
    else if (actor == 2)
        Send(MessageType::ActionRejected, seq, result.message);
    else
        notice_ = result.message;
}
void NetworkBattleSync::SubmitAction(int card, int target, bool end) {
    if (stage_ != NetStage::Fight) return;
    if (outgoing_ == std::numeric_limits<std::uint32_t>::max()) {
        notice_ = "Sequence exhausted; reopen room";
        return;
    }
    notice_.clear();  // A rejection belongs to the previous request only.
    ++outgoing_;
    if (host_)
        Act(1, card, target, end, outgoing_);
    else
        Send(end ? MessageType::EndTurnRequest : MessageType::PlayCardRequest, outgoing_,
            end ? "" : std::to_string(card) + " " + std::to_string(target));
}
void NetworkBattleSync::Handle(const NetworkMessage& m) {
    if (host_) {
        if (m.type == MessageType::JoinRoom && stage_ == NetStage::Waiting && !joined_ &&
            m.payload.empty()) {
            joined_ = true;
            room_.SetPeerPresent(true);
            stage_ = NetStage::Room;
            Send(MessageType::RoomInfo, 0, room_.Encode());
            return;
        }
        if (m.type == MessageType::PlayerReady && stage_ == NetStage::Room) {
            int role, ready;
            if (TwoInts(m.payload, role, ready) && (ready == 0 || ready == 1) &&
                room_.UpdateSeat(2, role, ready != 0))
                Send(MessageType::RoomInfo, 0, room_.Encode());
            return;
        }
        if ((m.type == MessageType::PlayCardRequest || m.type == MessageType::EndTurnRequest) &&
            stage_ == NetStage::Fight) {
            if (m.sequence_no == 0 || m.sequence_no <= last_peer_) {
                Send(MessageType::ActionRejected, m.sequence_no, "Duplicate or stale sequence");
                return;
            }
            last_peer_ = m.sequence_no;
            int card = 0, target = 0;
            bool end = m.type == MessageType::EndTurnRequest;
            if ((end && !m.payload.empty()) || (!end && !TwoInts(m.payload, card, target))) {
                Send(MessageType::ActionRejected, m.sequence_no, "Malformed action");
                return;
            }
            Act(2, card, target, end, m.sequence_no);
            return;
        }
    }
    else {
        if (m.type == MessageType::RoomInfo &&
            (stage_ == NetStage::Waiting || stage_ == NetStage::Room)) {
            if (room_.Decode(m.payload))
                stage_ = NetStage::Room;
            else {
                stage_ = NetStage::Failed;
                notice_ = "Invalid room data";
            }
            return;
        }
        if (m.type == MessageType::StartBattle && stage_ == NetStage::Room && m.payload.empty()) {
            stage_ = NetStage::Fight;
            return;
        }
        if ((m.type == MessageType::BattleSnapshot || m.type == MessageType::BattleFinished) &&
            stage_ == NetStage::Fight) {
            if (m.sequence_no <= revision_) return;
            BattleSnapshot s;
            if (!wire::Decode(m.payload, s) || s.players.size() != 2 ||
                s.IsFinished() != (m.type == MessageType::BattleFinished)) {
                stage_ = NetStage::Failed;
                notice_ = "Invalid battle snapshot";
                return;
            }
            snapshot_ = std::move(s);
            revision_ = m.sequence_no;
            notice_.clear();
            if (stage_ != NetStage::Failed && snapshot_.IsFinished()) stage_ = NetStage::Finished;
            return;
        }
        if (m.type == MessageType::ActionRejected && stage_ == NetStage::Fight) {
            notice_ = m.payload;
            return;
        }
    }
    notice_ = "Unexpected message for current stage";
}
PlayerId NetworkBattleSync::LocalPlayerId() const { return host_ ? 1 : 2; }
unsigned NetworkBattleSync::Revision() const { return revision_; }
NetStage NetworkBattleSync::Stage() const { return stage_; }
const RoomManager& NetworkBattleSync::Lobby() const { return room_; }
const std::string& NetworkBattleSync::Notice() const { return notice_; }
const BattleSnapshot& NetworkBattleSync::Snapshot() const { return snapshot_; }

