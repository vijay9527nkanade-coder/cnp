#include <iostream>
#include <string>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5001;

string generator = "1011";

// CRC division using XOR
string divideCRC(string data) {

    for (int i = 0; i <= (int)data.size() - 4; i++) {

        if (data[i] == '1') {

            for (int j = 0; j < 4; j++) {

                if (data[i + j] == generator[j])
                    data[i + j] = '0';
                else
                    data[i + j] = '1';
            }
        }
    }

    return data.substr(data.size() - 3);
}

// Receiver function
void receiver(SOCKET sock, sockaddr_in address) {

    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {

        cout << "Bind failed\n";
        return;
    }

    cout << "Receiver waiting...\n";

    while (true) {

        char buffer[1024];

        sockaddr_in sender = {};
        int len = sizeof(sender);

        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break;
        }

        string data(buffer, n);
        string reply;

        cout << "\nReceived Codeword: " << data << endl;

        // Check CRC remainder
        if (data.size() >= 4 &&
            data.find_first_not_of("01") == string::npos &&
            divideCRC(data) == "000") {

            cout << "No error detected\n";

            cout << "Original Data: "
                 << data.substr(0, data.size() - 3) << endl;

            reply = "ACK";
        }
        else {

            cout << "Error detected\n";

            reply = "NACK";
        }

        if (sendto(sock, reply.c_str(), reply.size(), 0,
                   (sockaddr*)&sender, len) == SOCKET_ERROR) {

            cout << "Response sending failed\n";
        }
        else {
            cout << "Sent: " << reply << endl;
        }
    }
}

// Sender function
void sender(SOCKET sock, string data, int error) {

    // Generate CRC codeword
    string remainder = divideCRC(data + "000");

    string original = data + remainder;
    string transmitted = original;

    cout << "Original Data: " << data << endl;
    cout << "Generator: " << generator << endl;
    cout << "CRC Remainder: " << remainder << endl;
    cout << "Codeword: " << original << endl;

    // Introduce single-bit error
    if (error > 0) {

        if (transmitted[error - 1] == '0')
            transmitted[error - 1] = '1';
        else
            transmitted[error - 1] = '0';

        cout << "Error introduced at bit: "
             << error << endl;
    }

    // Maximum three attempts
    for (int attempt = 1; attempt <= 3; attempt++) {

        cout << "\nSending: " << transmitted << endl;

        if (send(sock, transmitted.c_str(),
                 transmitted.size(), 0) == SOCKET_ERROR) {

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

            cout << "Response timeout\n";
            continue;
        }

        string reply(buffer, n);

        cout << "Receiver Response: " << reply << endl;

        if (reply == "ACK") {

            cout << "Transmission successful\n";
            return;
        }

        if (reply == "NACK") {

            cout << "Retransmitting original codeword\n";

            transmitted = original;
        }
    }

    cout << "Transmission failed\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "crc.exe recv\n";
        cout << "crc.exe send 1011001 5\n";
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
        int error = 0;

        if (argc >= 4)
            error = atoi(argv[3]);

        DWORD timeout = 3000;

        if (data.empty() || data.size() > 1000 ||
            data.find_first_not_of("01") != string::npos ||
            error < 0 || error > (int)data.size() + 3) {

            cout << "Invalid data or error position\n";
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

            sender(sock, data, error);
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
PRACTICAL 4 – CRC AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\4_th

2. Compile:
   g++ -std=c++14 4.cpp -o 4.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: udp.port == 5001

4. Terminal 1 (Receiver):
   .\4.exe recv

5. Terminal 2 (Sender):

   Without error:
   .\4.exe send 1011001 0

   With error at position 5:
   .\4.exe send 1011001 5

   With error at position 3:
   .\4.exe send 11010110 3

6. Verify CRC error detection, NACK, retransmission and ACK.

7. In Wireshark, select packets and expand UDP and Data.

8. Stop capture and save as crc_capture.pcapng.

9. Stop receiver using Ctrl+C.

Result: CRC error detection and retransmission were
demonstrated and UDP packets analyzed using Wireshark.
*/