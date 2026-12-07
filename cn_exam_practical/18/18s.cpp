#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5009;

atomic<bool> running(true);

// Receiver function
void receiveMessages(SOCKET sock) {

    char buffer[1024];

    while (running) {

        int n = recv(sock, buffer, sizeof(buffer) - 1, 0);

        if (n <= 0) {
            if (running)
                cout << "\nPeer disconnected. Press Enter.\n";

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

// Chat function
void chat(SOCKET sock) {

    cout << "TCP Chat Started\n";
    cout << "Type exit to stop chat\n";

    thread receiver(receiveMessages, sock);

    string message;

    while (running) {

        cout << "You: ";
        getline(cin, message);

        if (!running || !cin)
            break;

        if (message.empty())
            continue;

        if (message.size() > 1023) {
            cout << "Message too long\n";
            continue;
        }

        int n = send(sock, message.c_str(),
                     message.size(), 0);

        if (n != (int)message.size()) {
            cout << "Sending failed\n";
            break;
        }

        if (message == "exit")
            break;
    }

    running = false;

    shutdown(sock, SD_BOTH);

    receiver.join();

    cout << "Chat ended\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Enter server or client\n";
        return 1;
    }

    string mode = argv[1];

    if (mode != "server" && mode != "client") {
        cout << "Invalid mode\n";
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

    // Socket address
    sockaddr_in address = {};

    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);

    // Server accepts connections from any interface
    if (mode == "server") {
        address.sin_addr.s_addr = INADDR_ANY;
    }
    else {

        string ip = "127.0.0.1";

        if (argc >= 3)
            ip = argv[2];

        if (inet_pton(AF_INET, ip.c_str(),
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }
    }

    // Server
    if (mode == "server") {

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 1) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
        }
        else {

            cout << "Waiting for client...\n";

            SOCKET client = accept(sock, NULL, NULL);

            if (client == INVALID_SOCKET) {
                cout << "Accept failed\n";
            }
            else {

                cout << "Client connected\n";

                chat(client);

                closesocket(client);
            }
        }
    }

    // Client
    else {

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