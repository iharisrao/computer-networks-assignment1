
#include <cctype>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "net.hpp"

struct Client {
 net::Socket sock;
 std::string name;
 std::string inbuf; // holds a partial (incomplete) line between recv() calls
 int id = 0;
};

// R5: a valid name has 1 to 16 letters, digits, or underscore.
static bool is_valid_name(const std::string& n) {
 if (n.empty() || n.size() > 16) return false;
 for (unsigned char c : n)
 if (!std::isalnum(c) && c != '_') return false;
 return true;
}

static void send_line(socket_t fd, const std::string& line) {
 std::string out = line + "\n";
 net::send_all(fd, out.data(), out.size());
}

// Send a line to every client except the one whose id is "except_id" (-1 = send to all).
static void broadcast(std::vector<Client>& clients, const std::string& line, int except_id = -1) {
 for (auto& c : clients)
 if (c.id != except_id) send_line(c.sock.get(), line);
}

// R4, R5, R6, R7: process one complete line of input from one client.
static void handle_line(std::vector<Client>& clients, size_t idx, std::string line) {
 if (!line.empty() && line.back() == '\r') line.pop_back(); // accept \r\n too
 if (line.empty()) return;

 Client& self = clients[idx];

 if (line[0] == '/') {
 std::istringstream iss(line);
 std::string cmd;
 iss >> cmd;

 if (cmd == "/nick") {
 std::string newname;
 iss >> newname;
 if (!is_valid_name(newname)) {
 send_line(self.sock.get(), "Error: invalid name (1-16 letters, digits, or _)");
 return;
 }
 for (auto& c : clients) {
 if (&c != &self && c.name == newname) {
 send_line(self.sock.get(), "Error: that name is in use");
 return;
 }
 }
 std::string old = self.name;
 self.name = newname;
 broadcast(clients, old + " is now " + newname);
 } else if (cmd == "/who") {
 std::string list = "Users:";
 for (auto& c : clients) list += " " + c.name;
 send_line(self.sock.get(), list);
 } else if (cmd == "/quit") {
 self.sock.reset(); // mark this client for removal in the cleanup pass
 } else {
 send_line(self.sock.get(), "Error: unknown command");
 }
 return;
 }

 // R4: ordinary chat text goes to everyone else, prefixed with the sender's name.
 broadcast(clients, self.name + ": " + line, self.id);
}

int main(int argc, char** argv) {
 const char* port = (argc > 1) ? argv[1] : "6000";
 try {
 net::Runtime runtime;
 net::Socket listener = net::tcp_listen(port, 64); // R1: allow a healthy backlog
 std::vector<Client> clients;
 int next_id = 1;
 int next_user_num = 1;

 std::cout << "Chat server on port " << port << "\n";

 for (;;) {
 // R2: build the fd_set for select() each time round the loop.
 fd_set readfds;
 FD_ZERO(&readfds);
 FD_SET(listener.get(), &readfds);
 socket_t maxfd = listener.get();

 for (auto& c : clients) {
 FD_SET(c.sock.get(), &readfds);
 if (c.sock.get() > maxfd) maxfd = c.sock.get();
 }

 int ready = select(static_cast<int>(maxfd) + 1, &readfds, nullptr, nullptr, nullptr);
 if (ready < 0) continue; // interrupted or error; just loop again

 // New connection?
 if (FD_ISSET(listener.get(), &readfds)) {
 net::Socket incoming(accept(listener.get(), nullptr, nullptr));
 if (incoming.valid()) {
 if (clients.size() >= 60) { // R1: cap at 60 clients
 send_line(incoming.get(), "Error: server is full, try again later");
 } else {
 std::string name = "user" + std::to_string(next_user_num++); // R3
 Client c;
 c.sock = std::move(incoming);
 c.name = name;
 c.id = next_id++;
 send_line(c.sock.get(), "Welcome, you are " + name +
 " (commands: /nick NAME, /who, /quit)");
 broadcast(clients, name + " joined"); // R8
 clients.push_back(std::move(c));
 }
 }
 }

 // Data from an existing client?
 for (size_t i = 0; i < clients.size(); ++i) {
 if (!clients[i].sock.valid()) continue;
 if (!FD_ISSET(clients[i].sock.get(), &readfds)) continue;

 char buf[1024];
 long long n = net::recv_some(clients[i].sock.get(), buf, sizeof buf);
 if (n <= 0) {
 clients[i].sock.reset(); // client closed or error; clean up below
 continue;
 }

 // R9: append new bytes, then peel off every complete line we now have.
 clients[i].inbuf.append(buf, static_cast<size_t>(n));
 size_t pos;
 while ((pos = clients[i].inbuf.find('\n')) != std::string::npos) {
 std::string line = clients[i].inbuf.substr(0, pos);
 clients[i].inbuf.erase(0, pos + 1);
 handle_line(clients, i, line);
 if (!clients[i].sock.valid()) break; // /quit was processed
 }
 }

 // Remove any client whose socket is no longer valid, and announce departures.
 for (auto it = clients.begin(); it != clients.end(); ) {
 if (!it->sock.valid()) {
 std::string name = it->name;
 it = clients.erase(it);
 broadcast(clients, name + " left"); // R8
 } else {
 ++it;
 }
 }
 }
 } catch (const std::exception& e) {
 std::cerr << "Error: " << e.what() << "\n";
 return 1;
 }
}