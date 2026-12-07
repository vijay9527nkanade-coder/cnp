
#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

const int PORT = 5009;

atomic<bool> running(true);

// Send complete message
bool sendMessage(SOCKET sock, string message) {

    message += "\n";

    int total = 0;

    while (total < (int)message.size()) {

        int n = send(sock, message.c_str() + total,
                     (int)message.size() - total, 0);

        if (n <= 0)
            return false;

        total += n;
    }

    return true;
}

// ---------------- RECEIVER THREAD ----------------
void receiveMessages(SOCKET sock) {

    char buffer[1024];
    string pending;

    while (running) {

        int n = recv(sock, buffer, sizeof(buffer), 0);

        if (n <= 0)
            break;

        pending.append(buffer, n);

        // Separate complete messages
        size_t pos;

        while ((pos = pending.find('\n'))
               != string::npos) {

            string message = pending.substr(0, pos);

            pending.erase(0, pos + 1);

            if (message == "exit") {

                cout << "\nPeer ended the chat\n";
                cout << "Press Enter to close...\n";

                running = false;
                return;
            }

            cout << "\nPeer: " << message << endl;
            cout << "You: " << flush;
        }
    }

    if (running) {
        cout << "\nPeer disconnected\n";
        cout << "Press Enter to close...\n";
    }

    running = false;
}

// ---------------- CHAT FUNCTION ----------------
void chat(SOCKET sock) {

    running = true;

    cout << "\nChat started successfully!\n";
    cout << "Type 'exit' to end the chat.\n\n";

    // Create separate receiving thread
    thread receiver(receiveMessages, sock);

    string message;

    // Main thread sends messages
    while (running) {

        cout << "You: ";

        if (!getline(cin, message))
            break;

        if (!running)
            break;

        if (message.empty())
            continue;

        if (!sendMessage(sock, message)) {

            cout << "Message sending failed\n";
            break;
        }

        if (message == "exit")
            break;
    }

    running = false;

    // Unblock receiver thread
    shutdown(sock, SD_BOTH);

    // Wait for receiver thread to finish
    receiver.join();

    cout << "\nChat ended\n";
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    if (argc < 2) {

        cout << "Server: chat.exe server\n";
        cout << "Client: chat.exe client\n";

        return 1;
    }

    string mode = argv[1];

    if (mode != "server" && mode != "client") {
        cout << "Invalid command\n";
        return 1;
    }

    // Initialize Winsock
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {

        cout << "Winsock initialization failed\n";
        return 1;
    }

    // Create TCP socket
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) {

        cout << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in address = {};

    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Optional IP address
    if (argc >= 3) {

        if (inet_pton(AF_INET, argv[2],
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }
    }

    // ---------------- SERVER ----------------
    if (mode == "server") {

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 5) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
        }
        else {

            cout << "Server waiting on port "
                 << PORT << "...\n";

            SOCKET client = accept(sock, NULL, NULL);

            if (client == INVALID_SOCKET) {

                cout << "Connection acceptance failed\n";
            }
            else {

                cout << "Client connected\n";

                chat(client);

                closesocket(client);
            }
        }
    }

    // ---------------- CLIENT ----------------
    else if (mode == "client") {

        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            cout << "Connected to server\n";

            chat(sock);
        }
    }

    closesocket(sock);
    WSACleanup();

    return 0;
}

/*
PRACTICAL 18 – TCP MULTITHREADED CHAT AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\14_th

2. Compile:
   g++ -std=c++14 18.cpp -o 18.exe -lws2_32 -pthread

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5009

4. Terminal 1 (Server):
   .\18.exe server

5. Terminal 2 (Client):
   .\18.exe client

6. Send messages from both terminals:
   Server: Hello, How are you?
   Client: Hello Server, I am fine!

7. Send multiple messages simultaneously to
   demonstrate multithreading.

8. Type "exit" in either terminal to end chat.
   Press Enter in the other terminal if required.

9. In Wireshark, observe TCP handshake, chat messages,
   ACK and connection termination.
   Right-click packet -> Follow -> TCP Stream.

10. Stop capture and save as chat_capture.pcapng.

Result: TCP multithreaded chat was implemented and
packets were analyzed using Wireshark.
*/