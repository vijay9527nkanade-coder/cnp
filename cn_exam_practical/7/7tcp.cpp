
#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

const int WINDOW = 4;
const int MOD = 8;
const int PORT = 5004;
const int TIMEOUT = 2000;

using Clock = chrono::steady_clock;

// Send complete TCP message
bool sendMessage(SOCKET sock, string msg) {
    msg += "\n";
    int sent = 0;

    while (sent < (int)msg.size()) {
        int n = send(sock, msg.c_str() + sent,
                     (int)msg.size() - sent, 0);

        if (n <= 0)
            return false;

        sent += n;
    }

    return true;
}

// Receive complete TCP message
bool receiveMessage(SOCKET sock, string &msg) {
    char ch;

    while (recv(sock, &ch, 1, 0) > 0) {

        if (ch == '\n')
            return true;

        msg += ch;
    }

    return false;
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: 7.exe recv\n";
        cout << "Sender: 7.exe send ABCDEFGH 2\n";
        return 1;
    }

    // Initialize Winsock
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return 1;

    // Create TCP socket
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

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
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 5) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        cout << "Receiver waiting on port "
             << PORT << "...\n";

        while (true) {

            // Accept TCP connection
            SOCKET client = accept(sock, NULL, NULL);

            if (client == INVALID_SOCKET)
                break;

            cout << "\nSender connected\n";

            int base = 0;
            bool received[MOD] = {};
            char stored[MOD] = {};
            string receivedData = "";

            while (true) {

                string frame;

                if (!receiveMessage(client, frame))
                    break;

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

                int distance =
                    (seq - base + MOD) % MOD;

                // Check receiver window
                if (distance < WINDOW) {

                    if (!received[seq]) {

                        received[seq] = true;
                        stored[seq] = data;

                        if (seq == base)
                            cout << "Frame accepted\n";
                        else
                            cout << "Out-of-order frame buffered\n";
                    }
                    else {
                        cout << "Duplicate frame discarded\n";
                    }

                    // Deliver consecutive buffered frames
                    while (received[base]) {

                        receivedData += stored[base];

                        cout << "Delivered Frame "
                             << base << endl;

                        received[base] = false;

                        base = (base + 1) % MOD;
                    }

                    cout << "Received Data: "
                         << receivedData << endl;
                }
                else {
                    cout << "Old duplicate frame discarded\n";
                }

                // Individual acknowledgment
                string ack = "ACK " + to_string(seq);

                if (!sendMessage(client, ack))
                    break;

                cout << "Sent: " << ack << endl;
            }

            cout << "\nFinal Received Data: "
                 << receivedData << endl;

            closesocket(client);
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
            data.find('\n') != string::npos ||
            lostFrame < -1 || lostFrame >= total) {

            cout << "Invalid data or lost frame number\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        // Connect to TCP receiver
        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        vector<bool> acknowledged(total, false);
        vector<int> attempts(total, 0);
        vector<Clock::time_point> timer(total);

        int base = 0;
        int next = 0;

        bool lossOccurred = false;
        bool failed = false;

        string pending = "";

        // Function to transmit a frame
        auto sendFrame = [&](int i) {

            int seq = i % MOD;

            string frame = "DATA " +
                           to_string(seq) +
                           " " + data[i];

            attempts[i]++;
            timer[i] = Clock::now();

            // Simulate frame loss once
            if (i == lostFrame && !lossOccurred) {

                cout << "Frame " << seq
                     << " intentionally lost\n";

                lossOccurred = true;
                return;
            }

            if (attempts[i] > 1)
                cout << "Retransmitting Frame ";
            else
                cout << "Sending Frame ";

            cout << seq << ": " << data[i] << endl;

            if (!sendMessage(sock, frame)) {

                cout << "Sending failed\n";
                failed = true;
            }
        };

        cout << "Window Size: " << WINDOW << endl;
        cout << "Total Frames: " << total << endl;

        while (base < total && !failed) {

            // Send frames within current window
            while (next < base + WINDOW &&
                   next < total && !failed) {

                sendFrame(next);
                next++;
            }

            if (failed)
                break;

            // Wait up to 100 ms for acknowledgments
            fd_set readSet;
            FD_ZERO(&readSet);
            FD_SET(sock, &readSet);

            timeval tv;
            tv.tv_sec = 0;
            tv.tv_usec = 100000;

            int ready = select(0, &readSet,
                               NULL, NULL, &tv);

            if (ready > 0) {

                char buffer[100];

                int n = recv(sock, buffer,
                             sizeof(buffer), 0);

                if (n <= 0) {
                    cout << "Connection closed or failed\n";
                    failed = true;
                    break;
                }

                pending.append(buffer, n);

                // Process complete TCP ACK messages
                size_t pos;

                while ((pos = pending.find('\n'))
                       != string::npos) {

                    string ack = pending.substr(0, pos);
                    pending.erase(0, pos + 1);

                    if (ack.size() != 5 ||
                        ack.substr(0, 4) != "ACK " ||
                        ack[4] < '0' || ack[4] > '7')
                        continue;

                    int seq = ack[4] - '0';

                    cout << "Received: " << ack << endl;

                    // Mark corresponding frame as ACKed
                    for (int i = base; i < next; i++) {

                        if (i % MOD == seq) {
                            acknowledged[i] = true;
                            break;
                        }
                    }

                    // Slide window over ACKed frames
                    while (base < next &&
                           acknowledged[base]) {

                        base++;

                        cout << "Window Base: "
                             << base << endl;
                    }
                }
            }
            else if (ready == SOCKET_ERROR) {

                cout << "Socket receive error\n";
                failed = true;
                break;
            }

            // Check individual frame timers
            for (int i = base; i < next; i++) {

                if (!acknowledged[i]) {

                    auto elapsed =
                        chrono::duration_cast<
                        chrono::milliseconds>(
                        Clock::now() - timer[i]).count();

                    if (elapsed >= TIMEOUT) {

                        cout << "\nTimeout for Frame "
                             << i % MOD << endl;

                        if (attempts[i] >= 3) {

                            cout << "Retry limit reached\n";
                            failed = true;
                            break;
                        }

                        // Retransmit only missing frame
                        sendFrame(i);

                        if (failed)
                            break;
                    }
                }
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
PRACTICAL 7 - SELECTIVE REPEAT ARQ USING TCP AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\7_th

2. Compile:
   g++ -std=c++14 7.cpp -o 7.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5004

4. Test 1: Normal transmission

   Terminal 1 (Receiver):
   .\7.exe recv

   Terminal 2 (Sender):
   .\7.exe send ABCDEFGH -1

5. Test 2: Frame loss and selective retransmission

   Keep Terminal 1 (Receiver) running.

   Terminal 2 (Sender):
   .\7.exe send ABCDEFGH 2

6. Test 3: Sequence number wraparound (Optional)

   Keep Terminal 1 (Receiver) running.

   Terminal 2 (Sender):
   .\7.exe send ABCDEFGHIJKL 3

7. Observe individual ACKs, receiver buffering,
   timeout and retransmission of only the lost frame.

8. In Wireshark, observe:
   - TCP Three-Way Handshake (SYN, SYN-ACK, ACK)
   - DATA frames
   - Individual application-level ACK messages
   - Selective frame retransmission
   - TCP Connection Termination (FIN, ACK)

9. Right-click on a TCP packet and select:
   Follow > TCP Stream

10. Stop capture and save as sr_tcp_capture.pcapng.

11. Stop receiver using Ctrl+C.

Note: Receiver automatically resets for every
new sender connection. No restart is required.

Result: Selective Repeat ARQ protocol was implemented
using TCP sockets and TCP packets were analyzed
using Wireshark.
*/
