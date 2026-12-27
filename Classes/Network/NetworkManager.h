#pragma once
#include <memory>
#include <string>
#include <vector>
class NetworkManager {
 public:
  NetworkManager();
  ~NetworkManager();
  NetworkManager(const NetworkManager&) = delete;
  NetworkManager& operator=(const NetworkManager&) = delete;
  bool Host(unsigned short port);
  bool Join(const std::string& ip, unsigned short port);
  bool IsConnected() const;
  bool SendFrame(const std::string& frame);
  bool Poll(std::vector<std::string>& out_frames);
  void Close();
  unsigned short BoundPort() const;  // permits isolated loopback tests using port 0
 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
