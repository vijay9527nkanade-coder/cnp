
#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

atomic<bool> running(true);

// ---------------- RECEIVER THREAD ----------------
void receiveMessages(SOCKET sock, sockaddr_in peer) {

    char buffer[4096];

    while (running) {

        sockaddr_in sender = {};
        int len = sizeof(sender);

        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {

            int error = WSAGetLastError();

            if (error == WSAETIMEDOUT)
                continue;

            cout << "\nReceiving failed\n";
            break;
        }

        // Accept messages only from configured peer
        if (sender.sin_addr.s_addr != peer.sin_addr.s_addr ||
            sender.sin_port != peer.sin_port)
            continue;

        string message(buffer, n);

        if (message == "exit") {

            cout << "\nPeer ended the chat\n";
            cout << "Press Enter to close...\n";

            running = false;
            return;
        }

        cout << "\nPeer: " << message << endl;
        cout << "You: " << flush;
    }

    running = false;
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    if (argc < 3) {

        cout << "Peer 1: udpchat.exe 5010 5011\n";
        cout << "Peer 2: udpchat.exe 5011 5010\n";

        return 1;
    }

    int localPort = atoi(argv[1]);
    int peerPort = atoi(argv[2]);

    if (localPort <= 0 || localPort > 65535 ||
        peerPort <= 0 || peerPort > 65535) {

        cout << "Invalid port number\n";
        return 1;
    }

    string peerIP = "127.0.0.1";

    if (argc >= 4)
        peerIP = argv[3];

    // Initialize Winsock
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {

        cout << "Winsock initialization failed\n";
        return 1;
    }

    // Create UDP socket
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) {

        cout << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    // Local address
    sockaddr_in local = {};

    local.sin_family = AF_INET;
    local.sin_port = htons(localPort);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    // Peer address
    sockaddr_in peer = {};

    peer.sin_family = AF_INET;
    peer.sin_port = htons(peerPort);

    if (inet_pton(AF_INET, peerIP.c_str(),
                  &peer.sin_addr) != 1) {

        cout << "Invalid IP address\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Bind socket to local port
    if (bind(sock, (sockaddr*)&local,
             sizeof(local)) == SOCKET_ERROR) {

        cout << "Bind failed. Port may be in use.\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Set receive timeout to check running status
    DWORD timeout = 500;

    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout))
                   == SOCKET_ERROR) {

        cout << "Timeout setup failed\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "===== UDP MULTITHREADED CHAT =====\n";
    cout << "Local Port: " << localPort << endl;
    cout << "Peer IP: " << peerIP << endl;
    cout << "Peer Port: " << peerPort << endl;
    cout << "Type 'exit' to end the chat.\n\n";

    // Start receiving thread
    thread receiver(receiveMessages, sock, peer);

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

        if (message.size() > 4096) {

            cout << "Message too long\n";
            continue;
        }

        // Send message to peer
        int n = sendto(sock, message.c_str(),
                       (int)message.size(), 0,
                       (sockaddr*)&peer, sizeof(peer));

        if (n == SOCKET_ERROR) {

            cout << "Message sending failed\n";
            break;
        }

        if (message == "exit")
            break;
    }

    running = false;

    // Wait for receiving thread to finish
    receiver.join();

    closesocket(sock);
    WSACleanup();

    cout << "\nChat ended\n";

    return 0;
}

/*
PRACTICAL 19 – UDP MULTITHREADED CHAT AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\15_th

2. Compile:
   g++ -std=c++14 19.cpp -o 19.exe -lws2_32 -pthread

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter:
   udp.port == 5010 || udp.port == 5011

4. Terminal 1 (Peer 1):
   .\19.exe 5010 5011

5. Terminal 2 (Peer 2):
   .\19.exe 5011 5010

6. Send messages from both terminals:
   Peer 1: Hello Peer 2, How are you?
   Peer 2: Hello Peer 1, I am fine!

7. Send multiple messages simultaneously to
   demonstrate multithreading.

8. Type "exit" to end chat.
   Press Enter in the other terminal if required.
   If exit is lost, type exit in both terminals.

9. In Wireshark, observe UDP datagrams, port numbers
   and chat messages.
   Right-click packet -> Follow -> UDP Stream.

10. Stop capture and save as udp_chat_capture.pcapng.

Result: UDP multithreaded chat was implemented and
packets were analyzed using Wireshark.
*/