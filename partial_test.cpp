
#include <iostream>
#include "net.hpp"

#ifdef _WIN32
 #include <windows.h>
 #define SLEEP_SECONDS(s) Sleep((s) * 1000)
#else
 #include <unistd.h>
 #define SLEEP_SECONDS(s) sleep(s)
#endif

int main(int argc, char** argv) {
 const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
 const char* port = (argc > 2) ? argv[2] : "6000";
 try {
 net::Runtime runtime;
 net::Socket s = net::tcp_connect(host, port);
 std::cout << "Connected. Sending 'Hel' now...\n";
 net::send_all(s.get(), "Hel", 3);

 std::cout << "Waiting 2 seconds before sending the rest...\n";
 SLEEP_SECONDS(2);

 std::cout << "Sending 'lo\\n' now...\n";
 net::send_all(s.get(), "lo\n", 3);

 std::cout << "Done. Check the other client's window - it should show the full line\n"
 << "only after this 2-second delay, proving the server buffered the partial data.\n";

 // Keep the connection open a moment so we can see any welcome/reply text.
 SLEEP_SECONDS(1);
 } catch (const std::exception& e) {
 std::cerr << "Error: " << e.what() << "\n";
 return 1;
 }
}