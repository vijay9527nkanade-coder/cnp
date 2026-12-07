
#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: arq.exe recv\n";
        cout << "Receiver with ACK loss: arq.exe recv loss\n";
        cout << "Sender: arq.exe send ABCD\n";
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
    address.sin_port = htons(5002);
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
        bool loss = argc >= 3 && string(argv[2]) == "loss";
        bool ackLost = false;
        string receivedData = "";

        cout << "Receiver waiting on port 5002...\n";

        while (true) {

            char buffer[100];
            sockaddr_in sender = {};
            int len = sizeof(sender);

            int n = recvfrom(sock, buffer, sizeof(buffer),
                             0, (sockaddr*)&sender, &len);

            if (n <= 0)
                break;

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

            // Accept only expected sequence number
            if (seq == expected) {

                receivedData += data;

                cout << "Frame accepted\n";
                cout << "Received Data: "
                     << receivedData << endl;

                expected = 1 - expected;

                // Simulate ACK loss once
                if (loss && seq == 1 && !ackLost) {

                    cout << "ACK " << seq
                         << " intentionally lost\n";

                    ackLost = true;
                    continue;
                }
            }
            else {
                cout << "Duplicate frame discarded\n";
            }

            // Send acknowledgment
            string ack = "ACK " + to_string(seq);

            int sent = sendto(sock, ack.c_str(),
                              (int)ack.size(), 0,
                              (sockaddr*)&sender, len);

            if (sent == SOCKET_ERROR)
                cout << "ACK sending failed\n";
            else
                cout << "Sent: " << ack << endl;
        }
    }

    // ---------------- SENDER ----------------
    else if (mode == "send" && argc >= 3) {

        string data = argv[2];
        int seq = 0;
        bool success = true;

        // Set acknowledgment timeout
        DWORD timeout = 2000;

        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));

        // Connect UDP socket to receiver
        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection setup failed\n";
            closesocket(sock);
            WSACleanup();
            return 1;
        }

        for (char ch : data) {

            string frame = "DATA " +
                           to_string(seq) + " " + ch;

            bool acknowledged = false;

            // Maximum 3 attempts per frame
            for (int attempt = 1; attempt <= 3; attempt++) {

                cout << "\nSending Frame "
                     << seq << ": " << ch << endl;

                if (send(sock, frame.c_str(),
                         (int)frame.size(), 0) == SOCKET_ERROR) {

                    cout << "Sending failed\n";
                    continue;
                }

                char buffer[100];

                int n = recv(sock, buffer,
                             sizeof(buffer), 0);

                if (n > 0) {

                    string ack(buffer, n);

                    if (ack == "ACK " + to_string(seq)) {

                        cout << "Received: " << ack << endl;

                        acknowledged = true;
                        break;
                    }

                    cout << "Incorrect ACK received\n";
                }
                else {
                    cout << "No ACK received (timeout/error)\n";
                }

                if (attempt < 3)
                    cout << "Retransmitting frame...\n";
            }

            if (!acknowledged) {
                cout << "Transmission failed\n";
                success = false;
                break;
            }

            // Alternate sequence number
            seq = 1 - seq;
        }

        if (success)
            cout << "\nAll frames transmitted successfully!\n";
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