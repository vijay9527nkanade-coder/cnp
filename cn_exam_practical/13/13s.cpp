#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5008;
const int BUFFER = 1024;

// Select receiver filename
string getFilename(string type) {

    if (type == "script")
        return "recv_script.py";

    if (type == "text")
        return "recv_sample.txt";

    if (type == "audio")
        return "recv_audio.mp3";

    if (type == "video")
        return "recv_video.mp4";

    return "";
}

// Send packet and receive ACK
bool sendPacket(SOCKET sock, string packet, int seq) {

    char buffer[100];
    string ack = "ACK " + to_string(seq);

    for (int i = 0; i < 3; i++) {

        int n = send(sock, packet.c_str(),
                     packet.size(), 0);

        if (n == SOCKET_ERROR) {
            cout << "Sending failed\n";
            return false;
        }

        n = recv(sock, buffer, sizeof(buffer), 0);

        if (n > 0 && string(buffer, n) == ack)
            return true;

        cout << "Retrying packet " << seq << endl;
    }

    return false;
}

// Sender function
void sendFile(SOCKET sock, string type, string filename) {

    ifstream file(filename, ios::binary);

    if (!file) {
        cout << "File not found\n";
        return;
    }

    // Send START packet
    if (!sendPacket(sock, "START 0\n" + type, 0)) {
        cout << "Transfer failed\n";
        return;
    }

    char buffer[BUFFER];
    int seq = 1;
    long long total = 0;

    // Read and send file data
    while (file.read(buffer, BUFFER) || file.gcount() > 0) {

        int n = file.gcount();

        string packet = "DATA " + to_string(seq) + "\n";

        packet.append(buffer, n);

        if (!sendPacket(sock, packet, seq)) {
            cout << "Transfer failed\n";
            return;
        }

        cout << "Packet " << seq << " acknowledged\n";

        total += n;
        seq++;
    }

    if (!file.eof()) {
        cout << "File reading failed\n";
        return;
    }

    // Send END packet
    if (!sendPacket(sock, "END " + to_string(seq) + "\n", seq)) {
        cout << "Transfer failed\n";
        return;
    }

    file.close();

    cout << "Bytes sent: " << total << endl;
    cout << "File transferred successfully\n";
}

// Receiver function
void receiveFile(SOCKET sock) {

    ofstream file;

    char buffer[2048];

    sockaddr_in sender = {};
    sockaddr_in peer = {};

    int expected = 0;
    long long total = 0;

    cout << "Waiting for file...\n";

    while (true) {

        int len = sizeof(sender);

        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n == SOCKET_ERROR) {
            cout << "Receiving failed\n";
            continue;
        }

        string packet(buffer, n);

        int pos = packet.find('\n');

        if (pos == -1)
            continue;

        string header = packet.substr(0, pos);
        string data = packet.substr(pos + 1);

        stringstream ss(header);

        string command;
        int seq;

        if (!(ss >> command >> seq))
            continue;

        // Accept a new file when no transfer is active
        if (command == "START" && seq == 0 &&
            !file.is_open()) {

            string filename = getFilename(data);

            if (filename.empty())
                continue;

            file.clear();
            file.open(filename, ios::binary);

            if (!file) {
                cout << "Cannot create file\n";
                continue;
            }

            peer = sender;
            expected = 0;
            total = 0;

            cout << "Receiving: " << filename << endl;
        }

        // Accept packets only from the current sender
        if (sender.sin_port != peer.sin_port ||
            sender.sin_addr.s_addr != peer.sin_addr.s_addr)
            continue;

        // Receive expected packet
        if (seq == expected) {

            if (command == "DATA" && file.is_open()) {

                file.write(data.data(), data.size());

                if (!file) {
                    cout << "File writing failed\n";
                    return;
                }

                total += data.size();

                cout << "Packet " << seq << " received\n";
            }
            else if (command == "END" && file.is_open()) {

                file.close();

                if (!file) {
                    cout << "File saving failed\n";
                    return;
                }

                cout << "Bytes received: " << total << endl;
                cout << "File received successfully\n";
                cout << "Waiting for next file...\n";
            }
            else if (command != "START" || seq != 0 ||
                     !file.is_open()) {

                continue;
            }

            expected++;
        }
        // Discard duplicate packets but resend ACK
        else if (seq != expected - 1) {

            continue;
        }

        // Send acknowledgment
        string ack = "ACK " + to_string(seq);

        sendto(sock, ack.c_str(), ack.size(), 0,
               (sockaddr*)&sender, len);
    }
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Receiver: udp.exe recv\n";
        cout << "Sender: udp.exe send type filename\n";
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

    // Receiver mode
    if (mode == "recv") {

        address.sin_addr.s_addr = INADDR_ANY;

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR) {

            cout << "Bind failed\n";
        }
        else {

            receiveFile(sock);
        }
    }

    // Sender mode
    else if (mode == "send" && argc >= 4) {

        string type = argv[2];
        string filename = argv[3];

        string ip = "127.0.0.1";

        if (argc >= 5)
            ip = argv[4];

        DWORD timeout = 2000;

        if (getFilename(type).empty()) {

            cout << "Invalid file type\n";
        }
        else if (inet_pton(AF_INET, ip.c_str(),
                           &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
        }
        else if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

            cout << "Timeout setup failed\n";
        }
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Socket setup failed\n";
        }
        else {

            sendFile(sock, type, filename);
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
PRACTICAL 13 – UDP FILE TRANSFER AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\11_th

2. Compile:
   g++ -std=c++14 13.cpp -o 13.exe -lws2_32

3. Create sample files:
   'print("Hello World")' | Set-Content script.py
   "Hello, UDP file transfer." | Set-Content sample.txt

   Copy audio.mp3 and video.mp4 into the practical folder.

4. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: udp.port == 5008

5. Terminal 1 (Receiver):
   .\13.exe recv

6. Terminal 2 (Sender):

   Script transfer:
   .\13.exe send script script.py

   Text transfer:
   .\13.exe send text sample.txt

   Audio transfer:
   .\13.exe send audio audio.mp3

   Video transfer:
   .\13.exe send video video.mp4

7. Verify file integrity:
   (Get-FileHash script.py).Hash -eq (Get-FileHash recv_script.py).Hash
   (Get-FileHash sample.txt).Hash -eq (Get-FileHash recv_sample.txt).Hash
   (Get-FileHash audio.mp3).Hash -eq (Get-FileHash recv_audio.mp3).Hash
   (Get-FileHash video.mp4).Hash -eq (Get-FileHash recv_video.mp4).Hash

   Expected output: True for all four comparisons.

8. In Wireshark, observe START, DATA, ACK and END packets.
   Right-click packet -> Follow -> UDP Stream.

9. Stop capture and save as udp_file_capture.pcapng.

10. Stop receiver using Ctrl+C.

Note: Restart receiver if file transfer fails.

Result: Script, text, audio and video files were transferred
using UDP and packets were analyzed using Wireshark.
*/