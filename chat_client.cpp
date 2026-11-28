
#include <iostream>
#include <string>
#include "net.hpp"

#ifdef _WIN32
 #include <windows.h>
#else
 #include <pthread.h>
#endif

static volatile bool g_running = true;

#ifdef _WIN32
static DWORD WINAPI receiver_thread(LPVOID p) {
#else
static void* receiver_thread(void* p) {
#endif
 socket_t s = *static_cast<socket_t*>(p);
 std::string inbuf;
 char buf[1024];
 for (;;) {
 long long n = net::recv_some(s, buf, sizeof buf);
 if (n <= 0) {
 std::cout << "\nDisconnected from server.\n";
 g_running = false;
 break;
 }
 inbuf.append(buf, static_cast<size_t>(n));
 size_t pos;
 while ((pos = inbuf.find('\n')) != std::string::npos) {
 std::string line = inbuf.substr(0, pos);
 inbuf.erase(0, pos + 1);
 if (!line.empty() && line.back() == '\r') line.pop_back();
 std::cout << line << std::endl;
 }
 }
#ifdef _WIN32
 return 0;
#else
 return nullptr;
#endif
}

int main(int argc, char** argv) {
 const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
 const char* port = (argc > 2) ? argv[2] : "6000";
 try {
 net::Runtime runtime;
 net::Socket s = net::tcp_connect(host, port);
 std::cout << "Connected to " << host << ":" << port
 << ". Type /nick NAME, /who, /quit, or any text to chat.\n";

 socket_t raw = s.get(); // receiver thread reads this raw handle

#ifdef _WIN32
 HANDLE h = CreateThread(nullptr, 0, receiver_thread, &raw, 0, nullptr);
 if (h) CloseHandle(h);
#else
 pthread_t t;
 pthread_create(&t, nullptr, receiver_thread, &raw);
 pthread_detach(t);
#endif

 std::string line;
 while (g_running && std::getline(std::cin, line)) {
 line += "\n";
 if (!net::send_all(s.get(), line.data(), line.size())) break;
 if (line.rfind("/quit", 0) == 0) break;
 }
 } catch (const std::exception& e) {
 std::cerr << "Error: " << e.what() << "\n";
 return 1;
 }
}