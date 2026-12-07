
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <string>
using namespace std;

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #ifdef _MSC_VER
        #pragma comment(lib, "ws2_32.lib")
    #endif
    #define CLOSE closesocket
#else
    #include <arpa/inet.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <unistd.h>
    #define CLOSE close
    #define INVALID_SOCKET -1
#endif

// Check parity bit position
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
        if (!isParity(i))
            code[i] = (ch >> j++) & 1;
    }

    // Calculate even parity
    for (int p = 1; p <= 8; p *= 2) {
        for (int i = 1; i <= total; i++) {
            if ((i & p) && i != p)
                code[p] ^= code[i];
        }
    }

    string s = "";

    for (int i = 1; i <= total; i++)
        s += char(code[i] + '0');

    return s;
}

// Detect and correct errors
void decode(string s) {
    int total = s.size();
    int code[13] = {};
    int error = 0;

    // Validate received codeword
    if ((total != 11 && total != 12) ||
        s.find_first_not_of("01") != string::npos) {
        cout << "Invalid Hamming Code\n";
        return;
    }

    for (int i = 1; i <= total; i++)
        code[i] = s[i - 1] - '0';

    // Calculate syndrome
    for (int p = 1; p <= 8; p *= 2) {
        int parity = 0;

        for (int i = 1; i <= total; i++) {
            if (i & p)
                parity ^= code[i];
        }

        if (parity)
            error += p;
    }

    // Correct single-bit error
    if (error == 0) {
        cout << "No error detected\n";
    }
    else if (error <= total) {
        cout << "Error detected at bit: " << error << endl;
        code[error] ^= 1;
    }
    else {
        cout << "Invalid syndrome. Cannot correct.\n";
        return;
    }

    cout << "Corrected Code: ";

    for (int i = 1; i <= total; i++)
        cout << code[i];

    // Recover original character
    int ch = 0, j = 0;

    for (int i = 1; i <= total; i++) {
        if (!isParity(i))
            ch |= code[i] << j++;
    }

    cout << "\nDecoded Character: " << char(ch) << endl;
}

int main(int argc, char* argv[]) {

    if (argc < 3) {
        cout << "Receiver: 3.exe recv 5000\n";
        cout << "Sender: 3.exe send 127.0.0.1 5000 A 7 5\n";
        return 1;
    }

    // Initialize Winsock
#ifdef _WIN32
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }
#endif

    // Create TCP socket
    auto sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed\n";

#ifdef _WIN32
        WSACleanup();
#endif

        return 1;
    }

    string mode = argv[1];

    // ---------------- RECEIVER ----------------
    if (mode == "recv") {

        sockaddr_in me = {};
        me.sin_family = AF_INET;
        me.sin_addr.s_addr = htonl(INADDR_ANY);
        me.sin_port = htons(atoi(argv[2]));

        if (bind(sock, (sockaddr*)&me, sizeof(me)) < 0) {
            cout << "Bind failed\n";
        }
        else if (listen(sock, 5) < 0) {
            cout << "Listen failed\n";
        }
        else {
            cout << "Receiver waiting on port "
                 << argv[2] << "...\n";

            while (true) {

                // Accept sender connection
                auto client = accept(sock, NULL, NULL);

                if (client == INVALID_SOCKET)
                    break;

                char buf[100];
                string received;
                int n;

                // Receive complete TCP message
                while ((n = recv(client, buf,
                                 sizeof(buf), 0)) > 0) {
                    received.append(buf, n);
                }

                if (n == 0 && !received.empty()) {

                    cout << "\nReceived Code: "
                         << received << endl;

                    decode(received);
                }
                else {
                    cout << "Receiving failed\n";
                }

                CLOSE(client);
            }
        }
    }

    // ---------------- SENDER ----------------
    else if (mode == "send" && argc >= 6) {

        unsigned char ch = argv[4][0];
        int bits = atoi(argv[5]);
        int err = (argc >= 7) ? atoi(argv[6]) : 0;

        if ((bits != 7 && bits != 8) ||
            (bits == 7 && ch > 127) ||
            err < 0 || err > bits + 4) {

            cout << "Invalid character, bit size or error position\n";
        }
        else {
            string code = encode(ch, bits);

            cout << "Character: " << ch << endl;
            cout << "Data Bits: " << bits << endl;
            cout << "Original Code: " << code << endl;

            // Introduce single-bit error
            if (err != 0) {
                code[err - 1] =
                    (code[err - 1] == '0') ? '1' : '0';

                cout << "Error Position: " << err << endl;
            }

            cout << "Sending Code: " << code << endl;

            sockaddr_in to = {};
            to.sin_family = AF_INET;
            to.sin_port = htons(atoi(argv[3]));

            if (inet_pton(AF_INET, argv[2], &to.sin_addr) != 1) {
                cout << "Invalid IP address\n";
            }

            // Connect to receiver
            else if (connect(sock, (sockaddr*)&to,
                             sizeof(to)) < 0) {

                cout << "Connection failed\n";
            }
            else {

                // Send complete Hamming Code
                int sent = 0;

                while (sent < (int)code.size()) {
                    int n = send(sock, code.c_str() + sent,
                                 (int)code.size() - sent, 0);

                    if (n <= 0)
                        break;

                    sent += n;
                }

                if (sent == (int)code.size())
                    cout << "Packet sent successfully\n";
                else
                    cout << "Packet sending failed\n";
            }
        }
    }
    else {
        cout << "Invalid command\n";
    }

    CLOSE(sock);

#ifdef _WIN32
    WSACleanup();
#endif

    return 0;
}


/*
PRACTICAL 3 - HAMMING CODE USING TCP AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\3_rd

2. Compile:
   g++ -std=c++14 3.cpp -o 3.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5000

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

7. In Wireshark, observe:
   - TCP Three-Way Handshake (SYN, SYN-ACK, ACK)
   - TCP Data Transmission
   - TCP Acknowledgment
   - TCP Connection Termination (FIN, ACK)

8. Select a TCP data packet and expand TCP and Data.
   Alternatively, right-click and select Follow > TCP Stream.

9. Stop capture and save as hamming_tcp_capture.pcapng.

10. Stop receiver using Ctrl+C.

Result: Hamming Code error detection and correction
were implemented using TCP sockets and TCP packets
were analyzed using Wireshark.
*/
