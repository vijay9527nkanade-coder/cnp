#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5002;

// Receiver function
void receiver(SOCKET sock, sockaddr_in address, bool loss) {

    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n";
        return;
    }

    int expected = 0;
    string receivedData;

    cout << "Receiver waiting...\n";

    while (true) {

        char buffer[100];

        sockaddr_in sender = {};
        int len = sizeof(sender);

        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break;
        }

        string frame(buffer, n);

        // Validate frame
        if (frame.size() != 8 ||
            frame.substr(0, 5) != "DATA " ||
            (frame[5] != '0' && frame[5] != '1') ||
            frame[6] != ' ')
            continue;

        int seq = frame[5] - '0';
        char data = frame[7];

        cout << "\nReceived Frame " << seq
             << ": " << data << endl;

        // Accept expected frame
        if (seq == expected) {

            receivedData += data;

            cout << "Received Data: "
                 << receivedData << endl;

            expected = 1 - expected;

            // Simulate ACK loss once
            if (loss && seq == 1) {

                cout << "ACK intentionally lost\n";

                loss = false;
                continue;
            }
        }
        else {
            cout << "Duplicate frame discarded\n";
        }

        // Send acknowledgment
        string ack = "ACK " + to_string(seq);

        if (sendto(sock, ack.c_str(), ack.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "ACK sending failed\n";
        }
        else {
            cout << "Sent: " << ack << endl;
        }
    }
}

// Sender function
void sender(SOCKET sock, string data) {

    int seq = 0;

    for (char ch : data) {

        string frame = "DATA " + to_string(seq)
                       + " " + ch;

        bool acknowledged = false;

        // Maximum 3 attempts
        for (int attempt = 1; attempt <= 3; attempt++) {

            cout << "\nSending Frame "
                 << seq << ": " << ch << endl;

            if (send(sock, frame.c_str(),
                     frame.size(), 0) == SOCKET_ERROR) {

                cout << "Sending failed\n";
                return;
            }

            char buffer[100];

            int n = recv(sock, buffer, sizeof(buffer), 0);

            if (n == SOCKET_ERROR) {

                if (WSAGetLastError() != WSAETIMEDOUT) {
                    cout << "Receiving failed\n";
                    return;
                }

                cout << "ACK timeout\n";
            }
            else {

                string ack(buffer, n);

                if (ack == "ACK " + to_string(seq)) {

                    cout << "Received: " << ack << endl;

                    acknowledged = true;
                    break;
                }

                cout << "Invalid ACK\n";
            }

            if (attempt < 3)
                cout << "Retransmitting frame...\n";
        }

        if (!acknowledged) {
            cout << "Transmission failed\n";
            return;
        }

        // Alternate sequence number
        seq = 1 - seq;
    }

    cout << "\nAll frames transmitted successfully\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "arq.exe recv\n";
        cout << "arq.exe recv loss\n";
        cout << "arq.exe send ABCD\n";
        return 1;
    }

    string mode = argv[1];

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

    sockaddr_in address = {};

    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Receiver mode
    if (mode == "recv") {

        bool loss = false;

        if (argc >= 3 && string(argv[2]) == "loss")
            loss = true;

        receiver(sock, address, loss);
    }

    // Sender mode
    else if (mode == "send" && argc >= 3) {

        DWORD timeout = 2000;

        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else {

            sender(sock, argv[2]);
        }
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock);
    WSACleanup();

    return 0;
}



/*
PRACTICAL 5 – ONE BIT ARQ AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\5_th

2. Compile:
   g++ -std=c++14 5.cpp -o 5.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: udp.port == 5002

4. Test 1: Normal transmission

   Terminal 1 (Receiver):
   .\5.exe recv

   Terminal 2 (Sender):
   .\5.exe send ABCD

   Stop receiver using Ctrl+C.

5. Test 2: ACK loss and retransmission

   Terminal 1 (Receiver):
   .\5.exe recv loss

   Terminal 2 (Sender):
   .\5.exe send ABCD

6. Observe sequence numbers, ACK loss, timeout,
   retransmission and duplicate frame detection.

7. In Wireshark, expand UDP and Data.
   Observe DATA 0, DATA 1, ACK 0 and ACK 1.

8. Stop capture and save as arq_capture.pcapng.

9. Stop receiver using Ctrl+C.

Note: Restart receiver before every new sender test.

Result: One Bit ARQ protocol was implemented and
UDP packets were analyzed using Wireshark.
*/