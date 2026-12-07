#include <iostream>
#include <fstream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5007;
const int BUFFER = 4096;

// Send complete data
bool sendAll(SOCKET sock, const char* data, int size) {

    int total = 0;

    while (total < size) {

        int n = send(sock, data + total, size - total, 0);

        if (n <= 0)
            return false;

        total += n;
    }

    return true;
}

// Sender function
void sendFile(SOCKET sock, string filename, char type) {

    ifstream file(filename, ios::binary);

    if (!file) {
        cout << "File not found\n";
        return;
    }

    // Send file type
    if (!sendAll(sock, &type, 1)) {
        cout << "Sending failed\n";
        return;
    }

    char buffer[BUFFER];
    long long total = 0;

    // Send file data
    while (file.read(buffer, BUFFER) || file.gcount() > 0) {

        int n = file.gcount();

        if (!sendAll(sock, buffer, n)) {
            cout << "File sending failed\n";
            return;
        }

        total += n;
    }

    if (!file.eof() || file.bad()) {
        cout << "File reading failed\n";
        return;
    }

    file.close();

    // Indicate end of file
    if (shutdown(sock, SD_SEND) == SOCKET_ERROR) {
        cout << "Shutdown failed\n";
        return;
    }

    cout << "Bytes sent: " << total << endl;

    // Receive confirmation
    char reply;

    if (recv(sock, &reply, 1, 0) == 1 && reply == 'Y')
        cout << "File transferred successfully\n";
    else
        cout << "Transfer not confirmed\n";
}

// Receiver function
void receiveFile(SOCKET client) {

    char type;

    // Receive file type
    if (recv(client, &type, 1, 0) != 1) {
        cout << "Receiving failed\n";
        return;
    }

    string filename;

    if (type == 'A')
        filename = "received_audio.mp3";

    else if (type == 'V')
        filename = "received_video.mp4";

    else {
        cout << "Invalid file type\n";
        return;
    }

    ofstream file(filename, ios::binary);

    if (!file) {
        cout << "Cannot create file\n";
        return;
    }

    cout << "Receiving: " << filename << endl;

    char buffer[BUFFER];
    long long total = 0;
    int n;

    // Receive file data
    while (true) {

        n = recv(client, buffer, BUFFER, 0);

        if (n <= 0)
            break;

        file.write(buffer, n);

        if (!file) {
            cout << "File writing failed\n";
            return;
        }

        total += n;
    }

    file.close();

    if (n == SOCKET_ERROR || !file) {
        cout << "File transfer failed\n";
        return;
    }

    cout << "Bytes received: " << total << endl;
    cout << "File received successfully\n";

    // Send confirmation
    if (!sendAll(client, "Y", 1))
        cout << "Confirmation sending failed\n";
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: media.exe recv\n";
        cout << "Audio: media.exe audio audio.mp3\n";
        cout << "Video: media.exe video video.mp4\n";
        return 1;
    }

    string mode = argv[1];

    // Initialize Winsock
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // Create TCP socket
    SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);

    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in address = {};

    address.sin_family = AF_INET;
    address.sin_port = htons(PORT);

    // Receiver mode
    if (mode == "recv") {

        address.sin_addr.s_addr = INADDR_ANY;

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 5) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
        }
        else {

            while (true) {

                cout << "Waiting for sender...\n";

                SOCKET client = accept(sock, NULL, NULL);

                if (client == INVALID_SOCKET) {
                    cout << "Accept failed\n";
                    break;
                }

                receiveFile(client);

                closesocket(client);
            }
        }
    }

    // Sender mode
    else if ((mode == "audio" || mode == "video") &&
             argc >= 3) {

        string ip = "127.0.0.1";

        if (argc >= 4)
            ip = argv[3];

        if (inet_pton(AF_INET, ip.c_str(),
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
        }
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            cout << "Connected to receiver\n";

            if (mode == "audio")
                sendFile(sock, argv[2], 'A');
            else
                sendFile(sock, argv[2], 'V');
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
PRACTICAL 12 – TCP AUDIO AND VIDEO FILE TRANSFER

1. Copy audio.mp3 and video.mp4 into the practical folder.

2. Open PowerShell:
   cd D:\cn_exam_practical\10_th

3. Compile:
   g++ -std=c++14 12.cpp -o 12.exe -lws2_32

4. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5007

5. Terminal 1 (Receiver):
   .\12.exe recv

6. Terminal 2 (Sender):

   Part A: Audio transfer
   .\12.exe audio audio.mp3

   Part B: Video transfer
   .\12.exe video video.mp4

7. Play received_audio.mp3 and received_video.mp4.

8. Verify file integrity:
   Get-FileHash audio.mp3
   Get-FileHash received_audio.mp3
   Get-FileHash video.mp4
   Get-FileHash received_video.mp4

   Original and received file hashes must match.

9. In Wireshark, observe TCP handshake, DATA, ACK
   and connection termination.
   Right-click packet -> Follow -> TCP Stream -> Hex Dump.

10. Stop capture and save as multimedia_capture.pcapng.

11. Stop receiver using Ctrl+C.

Result: Audio and video file transfers were implemented
using TCP and packets were analyzed using Wireshark.
*/