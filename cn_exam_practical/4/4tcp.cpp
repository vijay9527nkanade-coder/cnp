
#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

string generator = "1011";

// CRC division using XOR
string divideCRC(string data) {
    int n = generator.size();

    for (int i = 0; i <= (int)data.size() - n; i++) {
        if (data[i] == '1') {
            for (int j = 0; j < n; j++) {
                data[i + j] =
                    (data[i + j] == generator[j]) ? '0' : '1';
            }
        }
    }

    return data.substr(data.size() - n + 1);
}

// Generate CRC codeword
string encode(string data) {
    return data + divideCRC(data + "000");
}

// Check received codeword
bool checkCRC(string data) {
    return data.size() >= 4 &&
           data.find_first_not_of("01") == string::npos &&
           divideCRC(data) == "000";
}

// Send complete message using TCP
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
string receiveMessage(SOCKET sock) {
    string msg;
    char ch;

    while (recv(sock, &ch, 1, 0) > 0) {
        if (ch == '\n')
            return msg;

        msg += ch;
    }

    return "";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: 4.exe recv\n";
        cout << "Sender: 4.exe send 1011001 5\n";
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
    address.sin_port = htons(5001);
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

        cout << "Receiver waiting on port 5001...\n";

        while (true) {

            // Accept TCP connection
            SOCKET client = accept(sock, NULL, NULL);

            if (client == INVALID_SOCKET)
                break;

            cout << "\nSender connected\n";

            while (true) {

                string received = receiveMessage(client);

                if (received.empty())
                    break;

                cout << "\nReceived Codeword: "
                     << received << endl;

                string reply;

                if (checkCRC(received)) {

                    cout << "No error detected\n";
                    cout << "Original Data: "
                         << received.substr(0, received.size() - 3)
                         << endl;

                    reply = "ACK";
                }
                else {

                    cout << "Error detected!\n";
                    cout << "Requesting retransmission...\n";

                    reply = "NACK";
                }

                if (!sendMessage(client, reply))
                    break;

                cout << "Response sent: " << reply << endl;

                if (reply == "ACK")
                    break;
            }

            closesocket(client);
        }
    }

    // ---------------- SENDER ----------------
    else if (mode == "send" && argc >= 3) {

        string data = argv[2];
        int error = 0;

        try {
            if (argc >= 4)
                error = stoi(argv[3]);
        }
        catch (...) {
            error = -1;
        }

        if (data.empty() || data.size() > 1000 ||
            data.find_first_not_of("01") != string::npos ||
            error < 0 || error > (int)data.size() + 3) {

            cout << "Invalid data or error position\n";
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

        string original = encode(data);
        string transmitted = original;

        cout << "Original Data: " << data << endl;
        cout << "Generator: " << generator << endl;
        cout << "CRC Remainder: "
             << original.substr(data.size()) << endl;
        cout << "Original Codeword: " << original << endl;

        // Introduce single-bit error
        if (error != 0) {

            transmitted[error - 1] =
                (transmitted[error - 1] == '0') ? '1' : '0';

            cout << "Error introduced at bit: "
                 << error << endl;
        }

        // Receive timeout: 3 seconds
        DWORD timeout = 3000;

        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (char*)&timeout, sizeof(timeout));

        // Send and retransmit if required
        for (int attempt = 1; attempt <= 3; attempt++) {

            cout << "\nSending: " << transmitted << endl;

            if (!sendMessage(sock, transmitted)) {
                cout << "Sending failed\n";
                break;
            }

            string reply = receiveMessage(sock);

            if (reply.empty()) {
                cout << "No response or connection closed\n";
                break;
            }

            cout << "Receiver Response: " << reply << endl;

            if (reply == "ACK") {

                cout << "Transmission successful!\n";

                if (attempt > 1)
                    cout << "Data recovered by retransmission\n";

                break;
            }

            if (reply == "NACK" && attempt < 3) {
                cout << "Retransmitting original data...\n";
                transmitted = original;
            }

            if (attempt == 3)
                cout << "Retry limit reached\n";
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
PRACTICAL 4 - CRC USING TCP AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\4_th

2. Compile:
   g++ -std=c++14 4.cpp -o 4.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5001

4. Terminal 1 (Receiver):
   .\4.exe recv

5. Terminal 2 (Sender):

   Without error:
   .\4.exe send 1011001 0

   With error at position 5:
   .\4.exe send 1011001 5

   With error at position 3:
   .\4.exe send 11010110 3

6. Verify CRC error detection, NACK,
   retransmission and ACK.

7. In Wireshark, observe:
   - TCP Three-Way Handshake (SYN, SYN-ACK, ACK)
   - TCP Data Transmission
   - Application-level NACK
   - Retransmission of original codeword
   - Application-level ACK
   - TCP Connection Termination

8. Right-click on a TCP packet and select:
   Follow > TCP Stream

9. Stop capture and save as crc_tcp_capture.pcapng.

10. Stop receiver using Ctrl+C.

Result: CRC error detection and retransmission were
demonstrated using TCP sockets and TCP packets
were analyzed using Wireshark.
*/
