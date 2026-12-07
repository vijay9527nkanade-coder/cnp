
#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

const int PORT = 5007;
const int BUFFER = 4096;

// Send complete data
bool sendAll(SOCKET sock, const char* data, int size) {

    while (size > 0) {

        int n = send(sock, data, size, 0);

        if (n <= 0)
            return false;

        data += n;
        size -= n;
    }

    return true;
}

// Send text message
bool sendText(SOCKET sock, string text) {
    return sendAll(sock, text.c_str(), (int)text.size());
}

// Receive a line of text
string receiveLine(SOCKET sock) {

    string text;
    char ch;

    while (text.size() < 128) {

        if (recv(sock, &ch, 1, 0) != 1)
            return "";

        if (ch == '\n')
            return text;

        text += ch;
    }

    return "";
}

// ---------------- RECEIVE FILE ----------------
void receiveFile(SOCKET client) {

    string header = receiveLine(client);

    stringstream ss(header);

    char type;
    long long size;

    // Read file type and size
    if (!(ss >> type >> size) ||
        size < 0 || (type != 'A' && type != 'V')) {

        cout << "Invalid file information\n";
        sendText(client, "TRANSFER FAILED\n");
        return;
    }

    string filename;

    if (type == 'A')
        filename = "received_audio.mp3";
    else
        filename = "received_video.mp4";

    ofstream file(filename, ios::binary);

    if (!file) {
        cout << "Cannot create file\n";
        sendText(client, "TRANSFER FAILED\n");
        return;
    }

    cout << "\nReceiving: " << filename << endl;
    cout << "Expected Size: " << size << " bytes\n";

    char buffer[BUFFER];
    long long total = 0;

    // Receive binary file data
    while (total < size) {

        int count = (size - total < BUFFER)
                    ? (int)(size - total) : BUFFER;

        int n = recv(client, buffer, count, 0);

        if (n <= 0)
            break;

        file.write(buffer, n);

        if (!file)
            break;

        total += n;
    }

    file.close();

    // Verify complete file transfer
    if (total == size && file) {

        cout << "File received successfully!\n";
        cout << "Bytes Received: " << total << endl;
        cout << "Saved As: " << filename << endl;

        sendText(client, "FILE RECEIVED SUCCESSFULLY\n");
    }
    else {
        cout << "File transfer incomplete\n";
        sendText(client, "TRANSFER FAILED\n");
    }
}

// ---------------- SEND FILE ----------------
void sendFile(SOCKET sock, string filename, char type) {

    // Open file in binary mode
    ifstream file(filename, ios::binary | ios::ate);

    if (!file) {
        cout << "File not found\n";
        return;
    }

    long long size = (long long)file.tellg();

    if (size < 0) {
        cout << "Cannot determine file size\n";
        return;
    }

    file.seekg(0, ios::beg);

    cout << "Sending File: " << filename << endl;
    cout << "File Size: " << size << " bytes\n";

    // Send file type and size
    string header = string(1, type) + " " +
                    to_string(size) + "\n";

    if (!sendText(sock, header)) {
        cout << "Header sending failed\n";
        return;
    }

    char buffer[BUFFER];
    long long total = 0;

    // Send binary file data
    while (total < size) {

        int count = (size - total < BUFFER)
                    ? (int)(size - total) : BUFFER;

        file.read(buffer, count);

        int n = (int)file.gcount();

        if (n <= 0 ||
            !sendAll(sock, buffer, n)) {

            cout << "File sending failed\n";
            return;
        }

        total += n;
    }

    file.close();

    // Finish sending
    shutdown(sock, SD_SEND);

    cout << "Bytes Sent: " << total << endl;

    // Receive confirmation
    string reply = receiveLine(sock);

    if (reply.empty())
        cout << "No confirmation received\n";
    else
        cout << "Receiver: " << reply << endl;
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    if (argc < 2) {

        cout << "Receiver: media.exe recv\n";
        cout << "Audio: media.exe audio audio.mp3\n";
        cout << "Video: media.exe video video.mp4\n";

        return 1;
    }

    string mode = argv[1];

    if (mode != "recv" &&
        !((mode == "audio" || mode == "video") &&
          argc == 3)) {

        cout << "Invalid command\n";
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

    // ---------------- RECEIVER ----------------
    if (mode == "recv") {

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR ||
            listen(sock, 5) == SOCKET_ERROR) {

            cout << "Bind or listen failed\n";
        }
        else {

            cout << "Receiver waiting on port "
                 << PORT << "...\n";

            while (true) {

                SOCKET client = accept(sock, NULL, NULL);

                if (client == INVALID_SOCKET)
                    break;

                cout << "\nSender connected\n";

                receiveFile(client);

                shutdown(client, SD_SEND);
                closesocket(client);

                cout << "Sender disconnected\n";
                cout << "Waiting for next file...\n";
            }
        }
    }

    // ---------------- SENDER ----------------
    else {

        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            cout << "Connected to receiver\n";

            if (mode == "audio")
                sendFile(sock, argv[2], 'A');

            else if (mode == "video")
                sendFile(sock, argv[2], 'V');
        }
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