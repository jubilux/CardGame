#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#endif
namespace net_detail {
#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket invalid = INVALID_SOCKET;
inline int Error() { return WSAGetLastError(); }
inline bool Pending() {
  int e = Error();
  return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY;
}
inline void Close(Socket s) { closesocket(s); }
inline bool Nonblock(Socket s) {
  u_long v = 1;
  return ioctlsocket(s, FIONBIO, &v) == 0;
}
struct Runtime {
  bool ok;
  Runtime() {
    WSADATA w;
    ok = WSAStartup(MAKEWORD(2, 2), &w) == 0;
  }
  ~Runtime() {
    if (ok) WSACleanup();
  }
};
#else
using Socket = int;
constexpr Socket invalid = -1;
inline int Error() { return errno; }
inline bool Pending() {
  return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS || errno == EALREADY;
}
inline void Close(Socket s) { close(s); }
inline bool Nonblock(Socket s) {
  int f = fcntl(s, F_GETFL, 0);
  return f >= 0 && fcntl(s, F_SETFL, f | O_NONBLOCK) == 0;
}
struct Runtime {
  bool ok = true;
};
#endif
inline int Send(Socket s, const char* p, int n) {
#ifdef MSG_NOSIGNAL
  return static_cast<int>(send(s, p, n, MSG_NOSIGNAL));
#else
  return send(s, p, n, 0);
#endif
}
inline bool Option(Socket s, int option) {
  int one = 1;
  return setsockopt(s, SOL_SOCKET, option, reinterpret_cast<const char*>(&one), sizeof(one)) == 0;
}
}  // namespace net_detail
