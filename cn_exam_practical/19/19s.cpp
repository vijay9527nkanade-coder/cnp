#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

atomic<bool> running(true);

// Receiver function
void receiveMessages(SOCKET sock) {

    char buffer[4096];

    while (running) {

        int n = recvfrom(sock, buffer, sizeof(buffer) - 1,
                         0, NULL, NULL);

        if (n == SOCKET_ERROR) {

            if (WSAGetLastError() == WSAETIMEDOUT)
                continue;

            cout << "\nReceiving failed\n";
            running = false;
            break;
        }

        buffer[n] = '\0';
        string message = buffer;

        if (message == "exit") {
            cout << "\nPeer ended chat. Press Enter.\n";
            running = false;
            break;
        }

        cout << "\nPeer: " << message << endl;
    }
}

int main(int argc, char* argv[]) {

    if (argc < 3) {
        cout << "Enter local port and peer port\n";
        return 1;
    }

    int localPort = atoi(argv[1]);
    int peerPort = atoi(argv[2]);

    if (localPort <= 0 || localPort > 65535 ||
        peerPort <= 0 || peerPort > 65535) {

        cout << "Invalid port number\n";
        return 1;
    }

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
    local.sin_addr.s_addr = INADDR_ANY;

    // Peer IP address
    string peerIP = "127.0.0.1";

    if (argc >= 4)
        peerIP = argv[3];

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

    // Bind socket
    if (bind(sock, (sockaddr*)&local,
             sizeof(local)) == SOCKET_ERROR) {

        cout << "Bind failed\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Set receive timeout
    DWORD timeout = 500;

    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout))
                   == SOCKET_ERROR) {

        cout << "Timeout setup failed\n";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Start receiver thread
    thread receiver(receiveMessages, sock);

    cout << "UDP Chat Started\n";
    cout << "Type exit to stop chat\n";

    string message;

    // Send messages
    while (running) {

        cout << "You: ";
        getline(cin, message);

        if (!running || !cin)
            break;

        if (message.empty())
            continue;

        if (message.size() > 4095) {
            cout << "Message too long\n";
            continue;
        }

        int n = sendto(sock, message.c_str(),
                       message.size(), 0,
                       (sockaddr*)&peer, sizeof(peer));

        if (n == SOCKET_ERROR) {
            cout << "Sending failed\n";
            break;
        }

        if (message == "exit")
            break;
    }

    running = false;

    receiver.join();

    closesocket(sock);
    WSACleanup();

    cout << "Chat ended\n";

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