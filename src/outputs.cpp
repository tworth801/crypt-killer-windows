#include <winsock2.h>
#include <ws2tcpip.h>
#include "outputs.h"
#include <string>
#include <vector>
static SOCKET server = INVALID_SOCKET; static std::vector<SOCKET> clients; static bool wanted, ready, blocked; static DWORD tried; static int left_[3];
constexpr int KICK = 2;                                   // frames that the signal stays 1, about 33 ms
static void send_all(const std::string &s) { for (size_t i = 0; i < clients.size();) if (send(clients[i], s.data(), (int)s.size(), 0) != (int)s.size()) { closesocket(clients[i]); clients.erase(clients.begin() + i); } else i++; }
static std::string line(int p, int v) { return "P" + std::to_string(p + 1) + "_CtmRecoil = " + std::to_string(v) + "\r"; }
static void open_server() {
    tried = GetTickCount(); if (!ready) { WSADATA d; if (WSAStartup(MAKEWORD(2, 2), &d)) return; ready = true; } server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (server == INVALID_SOCKET) return;
    BOOL yes = TRUE; setsockopt(server, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&yes, sizeof yes); u_long nb = 1; ioctlsocket(server, FIONBIO, &nb);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(8000); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);      // only for programs on this PC
    blocked = bind(server, (sockaddr *)&a, sizeof a) || listen(server, 8); if (blocked) { closesocket(server); server = INVALID_SOCKET; } }
static void close_server() {
    std::string s; for (int p = 0; p < 3; p++) { if (left_[p]) s += line(p, 0); left_[p] = 0; } send_all(s + "mame_stop = 1\r"); for (SOCKET c : clients) { shutdown(c, SD_SEND); closesocket(c); } clients.clear();
    if (server != INVALID_SOCKET) closesocket(server); server = INVALID_SOCKET; blocked = false; }
void outputs_set(bool on) { if (on == wanted) return; wanted = on; if (on) open_server(); else { close_server(); if (ready) WSACleanup(); ready = false; } }
bool outputs_blocked() { return wanted && blocked; }
int outputs_clients() { return (int)clients.size(); }
void outputs_poll(unsigned shots) {
    if (!wanted) return; if (server == INVALID_SOCKET) { if (GetTickCount() - tried > 5000) open_server(); return; }
    for (SOCKET c; (c = accept(server, nullptr, nullptr)) != INVALID_SOCKET;) { u_long nb = 1; ioctlsocket(c, FIONBIO, &nb); BOOL yes = TRUE; setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char *)&yes, sizeof yes);
        std::string s = "mame_start = cryptklr\r"; for (int p = 0; p < 3; p++) s += line(p, left_[p] > 0); if (clients.size() < 16 && send(c, s.data(), (int)s.size(), 0) == (int)s.size()) clients.push_back(c); else closesocket(c); }
    for (size_t i = 0; i < clients.size();) { char b[256]; int n = recv(clients[i], b, sizeof b, 0); if (!n || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) { closesocket(clients[i]); clients.erase(clients.begin() + i); } else i++; }      // what they send is not used
    std::string s; for (int p = 0; p < 3; p++) { const bool shot = shots >> p & 1; if (left_[p] && (shot || !--left_[p])) { s += line(p, 0); left_[p] = 0; } if (shot) { s += line(p, 1); left_[p] = KICK; } } if (!s.empty()) send_all(s);
}
