
#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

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
// Preserve partial messages across timeouts
int receiveMessage(SOCKET sock, string &msg) {
    char ch;

    while (true) {
        int n = recv(sock, &ch, 1, 0);

        if (n == 0)
            return 0;

        if (n == SOCKET_ERROR) {
            if (WSAGetLastError() == WSAETIMEDOUT)
                return -1;

            return 0;
        }

        if (ch == '\n')
            return 1;

        msg += ch;
    }
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: 5.exe recv\n";
        cout << "Receiver with ACK loss: 5.exe recv loss\n";
        cout << "Sender: 5.exe send ABCD\n";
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
    address.sin_port = htons(5002);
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

        bool loss = argc >= 3 &&
                    string(argv[2]) == "loss";

        cout << "Receiver waiting on port 5002...\n";

        while (true) {

            // Accept TCP connection
            SOCKET client = accept(sock, NULL, NULL);

            if (client == INVALID_SOCKET)
                break;

            cout << "\nSender connected\n";

            int expected = 0;
            bool ackLost = false;
            string receivedData = "";

            while (true) {

                string frame;

                if (receiveMessage(client, frame) != 1)
                    break;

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

                if (!sendMessage(client, ack)) {
                    cout << "ACK sending failed\n";
                    break;
                }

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
        int seq = 0;
        bool success = true;
        string ack;

        // Set acknowledgment timeout
        DWORD timeout = 2000;

        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));

        // Connect to TCP receiver
        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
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

                if (!sendMessage(sock, frame)) {
                    cout << "Sending failed\n";
                    break;
                }

                int status;

                // Ignore unexpected acknowledgments
                while ((status = receiveMessage(sock, ack)) == 1) {

                    string reply = ack;
                    ack.clear();

                    if (reply == "ACK " + to_string(seq)) {

                        cout << "Received: "
                             << reply << endl;

                        acknowledged = true;
                        break;
                    }

                    cout << "Incorrect ACK received\n";
                }

                if (acknowledged)
                    break;

                if (status == 0) {
                    cout << "Connection closed or failed\n";
                    break;
                }

                cout << "No ACK received (timeout)\n";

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
PRACTICAL 5 - ONE BIT ARQ USING TCP AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\5_th

2. Compile:
   g++ -std=c++14 5.cpp -o 5.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5002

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

7. In Wireshark, observe:
   - TCP Three-Way Handshake (SYN, SYN-ACK, ACK)
   - DATA 0 and DATA 1 frames
   - Application-level ACK 0 and ACK 1
   - Application-level ACK loss
   - Frame retransmission
   - TCP Connection Termination (FIN, ACK)

8. Right-click on a TCP packet and select:
   Follow > TCP Stream

9. Stop capture and save as arq_tcp_capture.pcapng.

10. Stop receiver using Ctrl+C.

Note: Restart receiver when switching between
normal mode and ACK loss mode.

Result: One Bit ARQ protocol was implemented
using TCP sockets and TCP packets were analyzed
using Wireshark.
*/
