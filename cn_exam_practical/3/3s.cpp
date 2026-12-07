#include <iostream>
#include <string>
#include <cstdlib>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5000;

// Check parity position
bool isParity(int i) {

    return i == 1 || i == 2 || i == 4 || i == 8;
}

// Generate Hamming Code
string encode(unsigned char ch, int bits) {

    int code[13] = {};
    int total = bits + 4;
    int j = 0;

    // Insert data bits
    for (int i = 1; i <= total; i++) {

        if (!isParity(i)) {
            code[i] = (ch >> j) & 1;
            j++;
        }
    }

    // Calculate parity bits
    for (int p = 1; p <= 8; p *= 2) {

        for (int i = 1; i <= total; i++) {

            if ((i & p) && i != p)
                code[p] ^= code[i];
        }
    }

    string result;

    for (int i = 1; i <= total; i++)
        result += char(code[i] + '0');

    return result;
}

// Detect and correct error
void decode(string s) {

    int total = s.size();
    int code[13] = {};
    int error = 0;

    if ((total != 11 && total != 12) ||
        s.find_first_not_of("01") != string::npos) {

        cout << "Invalid Hamming Code\n";
        return;
    }

    for (int i = 1; i <= total; i++)
        code[i] = s[i - 1] - '0';

    // Find error position
    for (int p = 1; p <= 8; p *= 2) {

        int parity = 0;

        for (int i = 1; i <= total; i++) {

            if (i & p)
                parity ^= code[i];
        }

        if (parity == 1)
            error += p;
    }

    // Correct error
    if (error == 0) {

        cout << "No error detected\n";
    }
    else if (error <= total) {

        cout << "Error detected at bit: " << error << endl;

        code[error] ^= 1;
    }
    else {

        cout << "Cannot correct error\n";
        return;
    }

    cout << "Corrected Code: ";

    for (int i = 1; i <= total; i++)
        cout << code[i];

    // Recover original character
    int ch = 0;
    int j = 0;

    for (int i = 1; i <= total; i++) {

        if (!isParity(i)) {

            ch |= code[i] << j;
            j++;
        }
    }

    cout << "\nDecoded Character: " << char(ch) << endl;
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

        char buffer[100];

        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, NULL, NULL);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            break;
        }

        string code(buffer, n);

        cout << "\nReceived Code: " << code << endl;

        decode(code);
    }
}

// Sender function
void sender(SOCKET sock, sockaddr_in address,
            unsigned char ch, int bits, int error) {

    string code = encode(ch, bits);

    cout << "Character: " << ch << endl;
    cout << "Data Bits: " << bits << endl;
    cout << "Original Code: " << code << endl;

    // Introduce single-bit error
    if (error > 0) {

        if (code[error - 1] == '0')
            code[error - 1] = '1';
        else
            code[error - 1] = '0';

        cout << "Error Position: " << error << endl;
    }

    cout << "Sending Code: " << code << endl;

    if (sendto(sock, code.c_str(), code.size(), 0,
               (sockaddr*)&address, sizeof(address))
               == SOCKET_ERROR) {

        cout << "Sending failed\n";
    }
    else {

        cout << "Packet sent successfully\n";
    }
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "hamming.exe recv\n";
        cout << "hamming.exe send A 7 5\n";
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
    else if (mode == "send" && argc >= 4) {

        unsigned char ch = argv[2][0];
        int bits = atoi(argv[3]);
        int error = 0;

        if (argc >= 5)
            error = atoi(argv[4]);

        if (string(argv[2]).size() != 1 ||
            (bits != 7 && bits != 8) ||
            (bits == 7 && ch > 127) ||
            error < 0 || error > bits + 4) {

            cout << "Invalid character, bits or error position\n";
        }
        else {

            sender(sock, address, ch, bits, error);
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
PRACTICAL 3 – HAMMING CODE AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\3_rd

2. Compile:
   g++ -std=c++14 3.cpp -o 3.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: udp.port == 5000

4. Terminal 1 (Receiver):
   .\3.exe recv 5000

5. Terminal 2 (Sender):

   7-bit without error:
   .\3.exe send 127.0.0.1 5000 A 7 0

   7-bit with error:
   .\3.exe send 127.0.0.1 5000 A 7 5

   8-bit without error:
   .\3.exe send 127.0.0.1 5000 A 8 0

   8-bit with error:
   .\3.exe send 127.0.0.1 5000 A 8 6

6. Verify error detection, correction and decoded character.

7. In Wireshark, select a packet and expand UDP and Data.

8. Stop capture and save as hamming_capture.pcapng.

9. Stop receiver using Ctrl+C.

Result: Hamming Code error detection and correction
were implemented and UDP packets analyzed using Wireshark.
*/