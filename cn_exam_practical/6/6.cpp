
#include <iostream>
#include <string>
#include <chrono>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

const int WINDOW = 4;
const int MOD = 8;
const int PORT = 5003;
const int TIMEOUT = 2000;

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: gbn.exe recv\n";
        cout << "Sender: gbn.exe send ABCDEFGH 2\n";
        return 1;
    }

    // Initialize Winsock
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return 1;

    // Create UDP socket
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) {
        WSACleanup();
        return 1;
    }

    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    string mode = argv[1];

    // ---------------- RECEIVER ----------------
    if (mode == "recv") {

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR) {

            cout << "Bind failed\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        int expected = 0;
        string receivedData = "";

        cout << "Receiver waiting on port "
             << PORT << "...\n";

        while (true) {

            char buffer[100];
            sockaddr_in sender = {};
            int len = sizeof(sender);

            int n = recvfrom(sock, buffer, sizeof(buffer),
                             0, (sockaddr*)&sender, &len);

            if (n <= 0)
                break;

            string frame(buffer, n);

            // Validate received frame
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

                cout << "Frame accepted\n";
                cout << "Received Data: "
                     << receivedData << endl;

                expected = (expected + 1) % MOD;
            }
            else {
                cout << "Out-of-order frame discarded\n";
                cout << "Expected Frame: "
                     << expected << endl;
            }

            // Send cumulative acknowledgment
            int last = (expected + MOD - 1) % MOD;

            string ack = "ACK " + to_string(last);

            sendto(sock, ack.c_str(), (int)ack.size(),
                   0, (sockaddr*)&sender, len);

            cout << "Sent: " << ack << endl;
        }
    }

    // ---------------- SENDER ----------------
    else if (mode == "send" && argc >= 3) {

        string data = argv[2];
        int total = data.size();

        int lostFrame = -1;

        try {
            if (argc >= 4)
                lostFrame = stoi(argv[3]);
        }
        catch (...) {
            lostFrame = -2;
        }

        if (total == 0 ||
            lostFrame < -1 || lostFrame >= total) {

            cout << "Invalid data or lost frame number\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        int base = 0;
        int next = 0;
        int retries = 0;

        bool lossOccurred = false;

        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        using Clock = chrono::steady_clock;
        auto timer = Clock::now();

        cout << "Window Size: " << WINDOW << endl;
        cout << "Total Frames: " << total << endl;

        while (base < total) {

            // Send all frames within current window
            while (next < base + WINDOW && next < total) {

                if (base == next)
                    timer = Clock::now();

                int seq = next % MOD;

                string frame = "DATA " +
                               to_string(seq) +
                               " " + data[next];

                // Simulate frame loss once
                if (next == lostFrame && !lossOccurred) {

                    cout << "Frame " << seq
                         << " intentionally lost\n";

                    lossOccurred = true;
                }
                else {
                    cout << "Sending Frame " << seq
                         << ": " << data[next] << endl;

                    if (send(sock, frame.c_str(),
                             (int)frame.size(), 0)
                             == SOCKET_ERROR) {

                        cout << "Sending failed\n";
                        closesocket(sock);
                        WSACleanup();
                        return 1;
                    }
                }

                next++;
            }

            // Remaining time for oldest frame
            auto elapsed =
                chrono::duration_cast<chrono::milliseconds>(
                    Clock::now() - timer).count();

            int remaining = TIMEOUT - (int)elapsed;

            int ready = 0;

            if (remaining > 0) {

                fd_set readSet;
                FD_ZERO(&readSet);
                FD_SET(sock, &readSet);

                timeval tv;
                tv.tv_sec = remaining / 1000;
                tv.tv_usec = (remaining % 1000) * 1000;

                ready = select(0, &readSet, NULL, NULL, &tv);
            }

            if (ready > 0) {

                char buffer[100];

                int n = recv(sock, buffer,
                             sizeof(buffer), 0);

                if (n <= 0)
                    break;

                string ack(buffer, n);

                if (ack.size() != 5 ||
                    ack.substr(0, 4) != "ACK " ||
                    ack[4] < '0' || ack[4] > '7')
                    continue;

                int ackNum = ack[4] - '0';

                cout << "Received: " << ack << endl;

                // Calculate cumulative ACK advancement
                int advance =
                    (ackNum - base % MOD + MOD) % MOD + 1;

                if (advance <= next - base) {

                    base += advance;
                    retries = 0;
                    timer = Clock::now();

                    cout << "Window Base: "
                         << base << endl;
                }
                else {
                    cout << "Duplicate ACK ignored\n";
                }
            }
            else if (ready == 0) {

                cout << "\nTimeout occurred!\n";
                cout << "Go back to Frame "
                     << base % MOD << endl;

                retries++;

                if (retries >= 3) {
                    cout << "Retry limit reached\n";
                    break;
                }

                // Retransmit all outstanding frames
                next = base;
                timer = Clock::now();
            }
            else {
                cout << "Socket error\n";
                break;
            }
        }

        if (base == total)
            cout << "\nAll frames transmitted successfully!\n";
        else
            cout << "\nTransmission failed\n";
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