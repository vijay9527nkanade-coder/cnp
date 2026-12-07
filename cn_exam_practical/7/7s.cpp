#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int WINDOW = 4;
const int MOD = 8;
const int PORT = 5004;
const int TIMEOUT = 2000;

using Clock = chrono::steady_clock;

// Receiver function
void receiver(SOCKET sock, sockaddr_in address) {

    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n";
        return;
    }

    int base = 0;

    bool received[MOD] = {};
    char stored[MOD] = {};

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
            frame[5] < '0' || frame[5] > '7' ||
            frame[6] != ' ')

            continue;

        int seq = frame[5] - '0';
        char data = frame[7];

        cout << "\nReceived Frame " << seq
             << ": " << data << endl;

        int distance = (seq - base + MOD) % MOD;

        // Accept frames within receiver window
        if (distance < WINDOW && !received[seq]) {

            received[seq] = true;
            stored[seq] = data;

            if (seq != base)
                cout << "Out-of-order frame buffered\n";

            // Deliver frames in correct order
            while (received[base]) {

                receivedData += stored[base];
                received[base] = false;

                base = (base + 1) % MOD;
            }

            cout << "Received Data: "
                 << receivedData << endl;
        }
        else {
            cout << "Duplicate frame discarded\n";
        }

        // Send individual acknowledgment
        string ack = "ACK " + to_string(seq);

        if (sendto(sock, ack.c_str(), ack.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "ACK sending failed\n";
            continue;
        }

        cout << "Sent: " << ack << endl;
    }
}

// Sender function
void sender(SOCKET sock, string data, int lostFrame) {

    int total = data.size();
    int base = 0;

    vector<bool> acknowledged(total, false);
    vector<int> attempts(total, 0);

    vector<Clock::time_point> timer(total);

    cout << "Window Size: " << WINDOW << endl;

    while (base < total) {

        // Send frames within current window
        for (int i = base;
             i < base + WINDOW && i < total; i++) {

            if (acknowledged[i])
                continue;

            // Wait until timeout for previously sent frames
            if (attempts[i] > 0) {

                if (Clock::now() - timer[i] <
                    chrono::milliseconds(TIMEOUT))

                    continue;
            }

            if (attempts[i] >= 3) {
                cout << "Retry limit reached\n";
                return;
            }

            attempts[i]++;
            timer[i] = Clock::now();

            int seq = i % MOD;

            // Simulate frame loss once
            if (i == lostFrame && attempts[i] == 1) {

                cout << "Frame " << seq
                     << " intentionally lost\n";

                continue;
            }

            if (attempts[i] == 1)
                cout << "Sending Frame ";
            else
                cout << "Retransmitting Frame ";

            cout << seq << ": " << data[i] << endl;

            string frame = "DATA " + to_string(seq)
                           + " " + data[i];

            if (send(sock, frame.c_str(),
                     frame.size(), 0) == SOCKET_ERROR) {

                cout << "Sending failed\n";
                return;
            }
        }

        // Receive acknowledgment
        char buffer[100];

        int n = recv(sock, buffer, sizeof(buffer), 0);

        if (n == SOCKET_ERROR) {

            if (WSAGetLastError() == WSAETIMEDOUT)
                continue;

            cout << "Receiving failed\n";
            return;
        }

        string ack(buffer, n);

        if (ack.size() != 5 ||
            ack.substr(0, 4) != "ACK " ||
            ack[4] < '0' || ack[4] > '7')

            continue;

        int seq = ack[4] - '0';

        cout << "Received: " << ack << endl;

        // Mark acknowledged frame
        for (int i = base;
             i < base + WINDOW && i < total; i++) {

            if (i % MOD == seq && attempts[i] > 0) {

                acknowledged[i] = true;
                break;
            }
        }

        // Slide sender window
        while (base < total && acknowledged[base]) {

            base++;
        }
    }

    cout << "\nAll frames transmitted successfully\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "sr.exe recv\n";
        cout << "sr.exe send ABCDEFGH 2\n";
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

        receiver(sock, address);
    }

    // Sender mode
    else if (mode == "send" && argc >= 3) {

        string data = argv[2];
        int lostFrame = -1;

        if (argc >= 4)
            lostFrame = atoi(argv[3]);

        DWORD wait = 100;

        if (data.empty() || lostFrame < -1 ||
            lostFrame >= (int)data.size()) {

            cout << "Invalid data or lost frame\n";
        }
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&wait, sizeof(wait))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else {

            sender(sock, data, lostFrame);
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
PRACTICAL 7 – SELECTIVE REPEAT ARQ AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\7_th

2. Compile:
   g++ -std=c++14 7.cpp -o 7.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: udp.port == 5004

4. Test 1: Normal transmission

   Terminal 1 (Receiver):
   .\7.exe recv

   Terminal 2 (Sender):
   .\7.exe send ABCDEFGH -1

5. Test 2: Frame loss and selective retransmission

   Terminal 1 (Receiver):
   .\7.exe recv

   Terminal 2 (Sender):
   .\7.exe send ABCDEFGH 2

6. Test 3: Sequence number wraparound (Optional)

   Terminal 1 (Receiver):
   .\7.exe recv

   Terminal 2 (Sender):
   .\7.exe send ABCDEFGHIJKL 3

7. Observe individual ACKs, receiver buffering,
   timeout and retransmission of only the lost frame.

8. In Wireshark, expand UDP and Data.
   Observe DATA, ACK and retransmitted frames.

9. Stop capture and save as sr_capture.pcapng.

10. Stop receiver using Ctrl+C.

Note: Stop and restart receiver before every new sender test.

Result: Selective Repeat ARQ protocol was implemented
and UDP packets were analyzed using Wireshark.
*/