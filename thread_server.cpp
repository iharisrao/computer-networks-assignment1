
#include <cstdio>
#include <iostream>
#include <string>
#include "net.hpp"

#ifdef _WIN32
 #include <windows.h>
#else
 #include <pthread.h>
#endif

#ifdef _WIN32
 static CRITICAL_SECTION g_log_cs;
 static long g_active = 0;
#else
 static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;
 static long g_active = 0;
#endif

// Data passed into the new thread. Allocated with "new", freed inside the thread.
struct ClientArgs {
 net::Socket sock;
 std::string who;
};

static void log_line(const std::string& line) {
#ifdef _WIN32
 EnterCriticalSection(&g_log_cs);
 std::cout << line << std::endl;
 LeaveCriticalSection(&g_log_cs);
#else
 pthread_mutex_lock(&g_log_mutex);
 std::cout << line << std::endl;
 pthread_mutex_unlock(&g_log_mutex);
#endif
}

static void run_client(ClientArgs* args) {
 g_active++;
 log_line("Client " + args->who + " connected. Active clients: " + std::to_string(g_active));

 char buf[1024];
 for (;;) {
 long long n = net::recv_some(args->sock.get(), buf, sizeof buf);
 if (n <= 0) break;
 if (!net::send_all(args->sock.get(), buf, static_cast<size_t>(n))) break;
 }

 g_active--;
 log_line("Client " + args->who + " disconnected. Active clients: " + std::to_string(g_active));
 delete args; // this also closes the socket (Socket destructor)
}

#ifdef _WIN32
static DWORD WINAPI thread_main(LPVOID p) {
 run_client(static_cast<ClientArgs*>(p));
 return 0;
}
#else
static void* thread_main(void* p) {
 run_client(static_cast<ClientArgs*>(p));
 return nullptr;
}
#endif

static void start_client_thread(net::Socket client, const std::string& who) {
 ClientArgs* args = new ClientArgs{std::move(client), who};
#ifdef _WIN32
 HANDLE h = CreateThread(nullptr, 0, thread_main, args, 0, nullptr);
 if (h) CloseHandle(h); // we don't join; thread cleans itself up (detached style)
 else delete args;
#else
 pthread_t t;
 if (pthread_create(&t, nullptr, thread_main, args) == 0) {
 pthread_detach(t);
 } else {
 delete args;
 }
#endif
}

int main(int argc, char** argv) {
 const char* port = (argc > 1) ? argv[1] : "5000";
#ifdef _WIN32
 InitializeCriticalSection(&g_log_cs);
#endif
 try {
 net::Runtime runtime;
 net::Socket listener = net::tcp_listen(port);
 std::cout << "Threaded echo server on port " << port << "\n";
 for (;;) {
 sockaddr_storage peer{};
 sock_len peer_len = sizeof peer;
 net::Socket client(accept(listener.get(),
 reinterpret_cast<sockaddr*>(&peer), &peer_len));
 if (!client.valid()) continue;
 std::string who = net::peer_name(reinterpret_cast<sockaddr*>(&peer), peer_len);
 start_client_thread(std::move(client), who);
 }
 } catch (const std::exception& e) {
 std::cerr << "Error: " << e.what() << "\n";
 return 1;
 }
}