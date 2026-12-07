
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

const int PORT = 5008;
const int BUFFER = 1024;

// Select receiver filename
string getFilename(string type) {
    if (type == "script") return "recv_script.py";
    if (type == "text")   return "recv_sample.txt";
    if (type == "audio")  return "recv_audio.mp3";
    if (type == "video")  return "recv_video.mp4";
    return "";
}

// Send packet and wait for acknowledgment
bool sendPacket(SOCKET sock, string packet, int seq) {

    string expected = "ACK " + to_string(seq);

    for (int attempt = 1; attempt <= 3; attempt++) {

        int n = send(sock, packet.data(),
                     (int)packet.size(), 0);

        if (n == SOCKET_ERROR)
            return false;

        char buffer[100];

        n = recv(sock, buffer, sizeof(buffer), 0);

        if (n > 0 && string(buffer, n) == expected)
            return true;

        cout << "Timeout / Invalid ACK. Retrying packet "
             << seq << endl;
    }

    return false;
}

// ---------------- SENDER ----------------
bool sendFile(SOCKET sock, string type, string filename) {

    ifstream file(filename, ios::binary | ios::ate);

    if (!file) {
        cout << "File not found\n";
        return false;
    }

    long long size = (long long)file.tellg();

    if (size < 0)
        return false;

    file.seekg(0, ios::beg);

    cout << "Sending File: " << filename << endl;
    cout << "File Size: " << size << " bytes\n";

    // START packet contains file type and size
    string start = "START 0\n" + type + " " +
                   to_string(size);

    if (!sendPacket(sock, start, 0)) {
        cout << "START packet failed\n";
        return false;
    }

    char buffer[BUFFER];
    int seq = 1;
    long long total = 0;

    // Send binary file chunks
    while (total < size) {

        int count = (size - total < BUFFER)
                    ? (int)(size - total) : BUFFER;

        file.read(buffer, count);
        int n = (int)file.gcount();

        if (n <= 0)
            return false;

        string packet = "DATA " + to_string(seq) + "\n";

        packet.append(buffer, n);

        if (!sendPacket(sock, packet, seq)) {
            cout << "File transfer failed\n";
            return false;
        }

        cout << "Packet " << seq
             << " sent and acknowledged\n";

        total += n;
        seq++;
    }

    // END packet indicates file completion
    string end = "END " + to_string(seq) + "\n";

    if (!sendPacket(sock, end, seq)) {
        cout << "END confirmation failed\n";
        return false;
    }

    file.close();

    cout << "\nBytes Sent: " << total << endl;
    cout << "File transferred successfully!\n";

    return true;
}

// ---------------- RECEIVER ----------------
void receiveFile(SOCKET sock) {

    ofstream file;

    string filename;
    long long size = 0;
    long long total = 0;

    int expected = 0;
    int lastAck = -1;

    bool active = false;
    bool knownPeer = false;

    sockaddr_in peer = {};

    cout << "Receiver waiting on port "
         << PORT << "...\n";

    while (true) {

        char buffer[2048];

        sockaddr_in sender = {};
        int len = sizeof(sender);

        int n = recvfrom(sock, buffer, sizeof(buffer),
                         0, (sockaddr*)&sender, &len);

        if (n <= 0)
            continue;

        string packet(buffer, n);

        // Separate packet header and binary data
        size_t split = packet.find('\n');

        if (split == string::npos)
            continue;

        string header = packet.substr(0, split);
        string data = packet.substr(split + 1);

        stringstream ss(header);

        string command;
        int seq;

        if (!(ss >> command >> seq))
            continue;

        bool samePeer = knownPeer &&
            sender.sin_port == peer.sin_port &&
            sender.sin_addr.s_addr == peer.sin_addr.s_addr;

        bool acknowledge = false;

        // Handle duplicate packets
        if (samePeer && seq == lastAck &&
            (command != "START" || active)) {

            cout << "Duplicate packet " << seq
                 << " discarded\n";

            acknowledge = true;
        }

        // Receive START packet
        else if (command == "START" &&
                 seq == 0 && !active) {

            string type;
            stringstream info(data);

            if (!(info >> type >> size) || size < 0)
                continue;

            filename = getFilename(type);

            if (filename.empty())
                continue;

            file.clear();
            file.open(filename, ios::binary | ios::trunc);

            if (!file) {
                cout << "Cannot create file\n";
                continue;
            }

            peer = sender;
            knownPeer = true;
            active = true;

            expected = 1;
            total = 0;

            cout << "\nReceiving File: " << filename << endl;
            cout << "Expected Size: " << size << " bytes\n";

            acknowledge = true;
        }

        // Receive DATA packet
        else if (command == "DATA" && active &&
                 samePeer && seq == expected) {

            if (data.empty() || data.size() > BUFFER ||
                (long long)data.size() > size - total)
                continue;

            file.write(data.data(), data.size());

            if (!file) {
                cout << "File writing failed\n";
                file.close();
                active = false;
                continue;
            }

            total += data.size();
            expected++;

            cout << "Packet " << seq
                 << " received\n";

            acknowledge = true;
        }

        // Receive END packet
        else if (command == "END" && active &&
                 samePeer && seq == expected) {

            if (total != size)
                continue;

            file.close();
            active = false;

            if (!file) {
                cout << "File saving failed\n";
                continue;
            }

            cout << "\nFile received successfully!\n";
            cout << "Bytes Received: " << total << endl;
            cout << "Saved As: " << filename << endl;
            cout << "Waiting for next file...\n";

            acknowledge = true;
        }

        // Send acknowledgment
        if (acknowledge) {

            lastAck = seq;

            string ack = "ACK " + to_string(seq);

            sendto(sock, ack.c_str(), (int)ack.size(),
                   0, (sockaddr*)&sender, len);
        }
    }
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    if (argc < 2) {

        cout << "Receiver: udp.exe recv\n";
        cout << "Sender: udp.exe send script script.py\n";
        cout << "Sender: udp.exe send text sample.txt\n";
        cout << "Sender: udp.exe send audio audio.mp3\n";
        cout << "Sender: udp.exe send video video.mp4\n";

        return 1;
    }

    string mode = argv[1];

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
    address.sin_port = htons(PORT);
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    int status = 0;

    // ---------------- RECEIVER MODE ----------------
    if (mode == "recv") {

        // Optional receiver IP address
        if (argc >= 3)
            address.sin_addr.s_addr = inet_addr(argv[2]);

        if (bind(sock, (sockaddr*)&address,
                 sizeof(address)) == SOCKET_ERROR) {

            cout << "Bind failed\n";
            status = 1;
        }
        else {
            receiveFile(sock);
        }
    }

    // ---------------- SENDER MODE ----------------
    else if (mode == "send" && argc >= 4) {

        string type = argv[2];
        string filename = argv[3];

        // Optional destination IP address
        if (argc >= 5)
            address.sin_addr.s_addr = inet_addr(argv[4]);

        if (getFilename(type).empty()) {
            cout << "Invalid file type\n";
            status = 1;
        }
        else {

            // Set acknowledgment timeout
            DWORD timeout = 2000;

            if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                           (char*)&timeout, sizeof(timeout))
                           == SOCKET_ERROR) {

                cout << "Timeout setup failed\n";
                status = 1;
            }

            // Set UDP destination
            else if (connect(sock, (sockaddr*)&address,
                             sizeof(address)) == SOCKET_ERROR) {

                cout << "Socket setup failed\n";
                status = 1;
            }
            else {
                if (!sendFile(sock, type, filename))
                    status = 1;
            }
        }
    }
    else {
        cout << "Invalid command\n";
        status = 1;
    }

    closesocket(sock);
    WSACleanup();

    return status;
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