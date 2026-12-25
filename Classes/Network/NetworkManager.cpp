#include "Network/NetworkManager.h"

#include <chrono>

#include "Network/NetworkMessage.h"
#include "Network/SocketPlatform.h"
using namespace net_detail;
struct NetworkManager::Impl {
  Runtime runtime;
  Socket listener = invalid, peer = invalid;
  bool connecting = false;
  unsigned short port = 0;
  std::string input, output;
  std::chrono::steady_clock::time_point deadline;
};
NetworkManager::NetworkManager() : impl_(std::make_unique<Impl>()) {}
NetworkManager::~NetworkManager() { Close(); }
void NetworkManager::Close() {
  auto& i = *impl_;
  if (i.peer != invalid) net_detail::Close(i.peer);
  if (i.listener != invalid) net_detail::Close(i.listener);
  i.peer = i.listener = invalid;
  i.connecting = false;
  i.port = 0;
  i.input.clear();
  i.output.clear();
}
bool NetworkManager::Host(unsigned short port) {
  Close();
  auto& i = *impl_;
  if (!i.runtime.ok) return false;
  i.listener = socket(AF_INET, SOCK_STREAM, 0);
  if (i.listener == invalid) return false;
  Option(i.listener, SO_REUSEADDR);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_ANY);
  a.sin_port = htons(port);
  if (!Nonblock(i.listener) || bind(i.listener, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 ||
      listen(i.listener, 1) != 0) {
    Close();
    return false;
  }
#ifdef _WIN32
  int len = sizeof(a);
  getsockname(i.listener, reinterpret_cast<sockaddr*>(&a), &len);
#else
  socklen_t size = sizeof(a);
  getsockname(i.listener, reinterpret_cast<sockaddr*>(&a), &size);
#endif
  i.port = ntohs(a.sin_port);
  return true;
}
bool NetworkManager::Join(const std::string& ip, unsigned short port) {
  Close();
  auto& i = *impl_;
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  if (!i.runtime.ok || port == 0 || inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1) return false;
  i.peer = socket(AF_INET, SOCK_STREAM, 0);
  if (i.peer == invalid) return false;
  if (!Nonblock(i.peer)) {
    Close();
    return false;
  }
  int result = connect(i.peer, reinterpret_cast<sockaddr*>(&a), sizeof(a));
  if (result != 0 && !Pending()) {
    Close();
    return false;
  }
  i.connecting = result != 0;
  i.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  return true;
}
bool NetworkManager::IsConnected() const { return impl_->peer != invalid && !impl_->connecting; }
unsigned short NetworkManager::BoundPort() const { return impl_->port; }
bool NetworkManager::SendFrame(const std::string& f) {
  auto& i = *impl_;
  if (!IsConnected() || f.empty() || f.size() > wire::kMaxFrame ||
      i.output.size() + f.size() + 4 > 4 * wire::kMaxFrame)
    return false;
  auto n = static_cast<std::uint32_t>(f.size());
  for (int bit = 24; bit >= 0; bit -= 8) i.output.push_back(static_cast<char>((n >> bit) & 255));
  i.output += f;
  return true;
}
bool NetworkManager::Poll(std::vector<std::string>& frames) {
  auto& i = *impl_;
  if (i.listener != invalid && i.peer == invalid) {
    i.peer = accept(i.listener, nullptr, nullptr);
    if (i.peer == invalid) {
      if (Pending()) return true;
      Close();
      return false;
    }
    if (!Nonblock(i.peer)) {
      Close();
      return false;
    }
    net_detail::Close(i.listener);
    i.listener = invalid;
  }
  if (i.peer == invalid) return false;
  if (i.connecting) {
    fd_set writes, errors;
    FD_ZERO(&writes);
    FD_ZERO(&errors);
    FD_SET(i.peer, &writes);
    FD_SET(i.peer, &errors);
    timeval tv{};
    int n = select(static_cast<int>(i.peer) + 1, nullptr, &writes, &errors, &tv);
    if (n < 0 || std::chrono::steady_clock::now() > i.deadline) {
      Close();
      return false;
    }
    if (n == 0) return true;
    int error = 0;
#ifdef _WIN32
    int len = sizeof(error);
#else
    socklen_t len = sizeof(error);
#endif
    if (getsockopt(i.peer, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &len) != 0 ||
        error || FD_ISSET(i.peer, &errors)) {
      Close();
      return false;
    }
    i.connecting = false;
  }
  if (!i.output.empty()) {
    int n = net_detail::Send(i.peer, i.output.data(), static_cast<int>(i.output.size()));
    if (n > 0)
      i.output.erase(0, n);
    else if (n == 0 || !Pending()) {
      Close();
      return false;
    }
  }
  char buf[8192];
  for (int budget = 0; budget < 128; ++budget) {
    int n = recv(i.peer, buf, sizeof(buf), 0);
    if (n == 0) {
      // Deliver complete frames received before EOF; the next Poll reports closure.
      const bool delivered = !frames.empty();
      Close();
      return delivered;
    }
    if (n < 0) {
      if (Pending()) break;
      Close();
      return false;
    }
    i.input.append(buf, n);
    while (i.input.size() >= 4) {
      std::uint32_t length = 0;
      for (int j = 0; j < 4; ++j) length = (length << 8) | static_cast<unsigned char>(i.input[j]);
      if (length == 0 || length > wire::kMaxFrame) {
        Close();
        return false;
      }
      if (i.input.size() < length + 4) break;
      frames.push_back(i.input.substr(4, length));
      i.input.erase(0, length + 4);
    }
    if (i.input.size() > wire::kMaxFrame + 4) {
      Close();
      return false;
    }
  }
  return true;
}
