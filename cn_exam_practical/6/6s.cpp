#include <iostream>
#include <string>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int WINDOW = 4;
const int MOD = 8;
const int PORT = 5003;

// Receiver function
void receiver(SOCKET sock, sockaddr_in address) {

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
            frame[5] < '0' || frame[5] > '7' ||
            frame[6] != ' ')

            continue;

        int seq = frame[5] - '0';
        char data = frame[7];

        cout << "\nReceived Frame " << seq
             << ": " << data << endl;

        // Accept only expected frame
        if (seq == expected) {

            receivedData += data;

            cout << "Received Data: "
                 << receivedData << endl;

            expected = (expected + 1) % MOD;
        }
        else {
            cout << "Out-of-order frame discarded\n";
        }

        // Send cumulative acknowledgment
        int last = (expected + MOD - 1) % MOD;

        string ack = "ACK " + to_string(last);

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
    int next = 0;
    int retries = 0;

    bool lossOccurred = false;

    cout << "Window Size: " << WINDOW << endl;

    while (base < total) {

        // Send frames within current window
        while (next < base + WINDOW && next < total) {

            int seq = next % MOD;

            // Simulate frame loss once
            if (next == lostFrame && !lossOccurred) {

                cout << "Frame " << seq
                     << " intentionally lost\n";

                lossOccurred = true;
            }
            else {

                string frame = "DATA " + to_string(seq)
                               + " " + data[next];

                cout << "Sending Frame " << seq
                     << ": " << data[next] << endl;

                if (send(sock, frame.c_str(),
                         frame.size(), 0) == SOCKET_ERROR) {

                    cout << "Sending failed\n";
                    return;
                }
            }

            next++;
        }

        // Receive cumulative ACK
        char buffer[100];

        int n = recv(sock, buffer, sizeof(buffer), 0);

        // Handle timeout
        if (n == SOCKET_ERROR) {

            if (WSAGetLastError() != WSAETIMEDOUT) {
                cout << "Receiving failed\n";
                return;
            }

            cout << "\nTimeout occurred\n";
            cout << "Go back to Frame "
                 << base % MOD << endl;

            retries++;

            if (retries >= 3) {
                cout << "Retry limit reached\n";
                return;
            }

            // Retransmit outstanding frames
            next = base;

            continue;
        }

        string ack(buffer, n);

        // Validate ACK
        if (ack.size() != 5 ||
            ack.substr(0, 4) != "ACK " ||
            ack[4] < '0' || ack[4] > '7')

            continue;

        int ackNum = ack[4] - '0';

        cout << "Received: " << ack << endl;

        // Calculate cumulative acknowledgment
        int advance =
            (ackNum - base % MOD + MOD) % MOD + 1;

        // Slide sender window
        if (advance <= next - base) {

            base += advance;
            retries = 0;

            cout << "Window Base: " << base << endl;
        }
        else {
            cout << "Duplicate ACK ignored\n";
        }
    }

    cout << "\nAll frames transmitted successfully\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "gbn.exe recv\n";
        cout << "gbn.exe send ABCDEFGH 2\n";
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

        DWORD timeout = 2000;

        if (data.empty() || lostFrame < -1 ||
            lostFrame >= (int)data.size()) {

            cout << "Invalid data or lost frame\n";
        }
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
        }
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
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
PRACTICAL 6 – GO-BACK-N ARQ AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\6_th

2. Compile:
   g++ -std=c++14 6.cpp -o 6.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: udp.port == 5003

4. Test 1: Normal transmission

   Terminal 1 (Receiver):
   .\6.exe recv

   Terminal 2 (Sender):
   .\6.exe send ABCDEFGH -1

5. Test 2: Frame loss and retransmission

   Terminal 1 (Receiver):
   .\6.exe recv

   Terminal 2 (Sender):
   .\6.exe send ABCDEFGH 2

6. Test 3: Sequence number wraparound (Optional)

   Terminal 1 (Receiver):
   .\6.exe recv

   Terminal 2 (Sender):
   .\6.exe send ABCDEFGHIJKL 3

7. Observe frame loss, cumulative ACK, timeout,
   retransmission and out-of-order frame rejection.

8. In Wireshark, expand UDP and Data.
   Observe DATA, ACK and retransmitted frames.

9. Stop capture and save as gbn_capture.pcapng.

10. Stop receiver using Ctrl+C.

Note: Stop and restart receiver before every new sender test.

Result: Go-Back-N ARQ protocol was implemented and
UDP packets were analyzed using Wireshark.
*/