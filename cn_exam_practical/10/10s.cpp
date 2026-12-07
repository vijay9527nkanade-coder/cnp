#include <iostream>
#include <fstream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5005;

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

// Receive text message
string receiveText(SOCKET sock) {

    char buffer[1024];
    string message;
    int n;

    while ((n = recv(sock, buffer, sizeof(buffer), 0)) > 0) {

        message.append(buffer, n);
    }

    if (n == SOCKET_ERROR) {
        cout << "Receiving failed\n";
        return "";
    }

    return message;
}

// Receive file
string receiveFile(SOCKET client) {

    ofstream file("received_file.txt", ios::binary);

    if (!file)
        return "Cannot create file";

    char buffer[1024];
    int n;
    long long total = 0;

    while ((n = recv(client, buffer, sizeof(buffer), 0)) > 0) {

        file.write(buffer, n);

        if (!file)
            return "File writing failed";

        total += n;
    }

    file.close();

    if (n == SOCKET_ERROR || !file)
        return "File transfer failed";

    cout << "Bytes received: " << total << endl;

    return "File received successfully";
}

// Send file
bool sendFile(SOCKET sock, string filename) {

    ifstream file(filename, ios::binary);

    if (!file) {
        cout << "File not found\n";
        return false;
    }

    // Send file mode
    if (!sendAll(sock, "F", 1)) {
        cout << "Sending failed\n";
        return false;
    }

    char buffer[1024];
    long long total = 0;

    while (file.read(buffer, sizeof(buffer)) ||
           file.gcount() > 0) {

        int n = file.gcount();

        if (!sendAll(sock, buffer, n)) {
            cout << "File sending failed\n";
            return false;
        }

        total += n;
    }

    if (file.bad() || !file.eof()) {
        cout << "File reading failed\n";
        return false;
    }

    cout << "Bytes sent: " << total << endl;

    return true;
}

// Server function
void server(SOCKET sock, sockaddr_in address) {

    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR ||
        listen(sock, 5) == SOCKET_ERROR) {

        cout << "Bind or listen failed\n";
        return;
    }

    cout << "Server started\n";

    while (true) {

        SOCKET client = accept(sock, NULL, NULL);

        if (client == INVALID_SOCKET) {
            cout << "Accept failed\n";
            break;
        }

        char mode;
        string reply;

        if (recv(client, &mode, 1, 0) != 1) {
            closesocket(client);
            continue;
        }

        // Hello communication
        if (mode == 'H') {

            string message = receiveText(client);

            cout << "Client: " << message << endl;

            reply = "Hello from Server!";
        }

        // File transfer
        else if (mode == 'F') {

            reply = receiveFile(client);
        }
        else {

            reply = "Invalid request";
        }

        cout << reply << endl;

        if (!sendAll(client, reply.c_str(), reply.size()))
            cout << "Sending failed\n";

        closesocket(client);
    }
}

// Client function
void client(SOCKET sock, string mode, string filename) {

    if (mode == "hello") {

        string message = "HHello from Client!";

        if (!sendAll(sock, message.c_str(), message.size())) {
            cout << "Sending failed\n";
            return;
        }

        cout << "Client: Hello from Client!\n";
    }
    else {

        if (!sendFile(sock, filename))
            return;
    }

    // Finish sending
    if (shutdown(sock, SD_SEND) == SOCKET_ERROR) {
        cout << "Shutdown failed\n";
        return;
    }

    string reply = receiveText(sock);

    if (reply.empty())
        cout << "No response received\n";
    else
        cout << "Server: " << reply << endl;
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "tcp.exe server\n";
        cout << "tcp.exe hello\n";
        cout << "tcp.exe file sample.txt\n";
        return 1;
    }

    string mode = argv[1];

    if (mode != "server" && mode != "hello" &&
        !(mode == "file" && argc >= 3)) {

        cout << "Invalid command\n";
        return 1;
    }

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

    // Server mode
    if (mode == "server") {

        address.sin_addr.s_addr = INADDR_ANY;

        server(sock, address);
    }

    // Client mode
    else {

        string ip = "127.0.0.1";
        string filename;

        if (mode == "hello" && argc >= 3)
            ip = argv[2];

        if (mode == "file") {

            filename = argv[2];

            if (argc >= 4)
                ip = argv[3];
        }

        if (inet_pton(AF_INET, ip.c_str(),
                      &address.sin_addr) != 1) {

            cout << "Invalid IP address\n";
        }
        else if (connect(sock, (sockaddr*)&address,
                         sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            client(sock, mode, filename);
        }
    }

    closesocket(sock);
    WSACleanup();

    return 0;
}


/*
PRACTICAL 10 – TCP SOCKET PROGRAMMING AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\8_th

2. Compile:
   g++ -std=c++14 10.cpp -o 10.exe -lws2_32

3. Create sample file:
   "Hello, this is a sample file." | Set-Content sample.txt

4. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5005

5. Terminal 1 (Server):
   .\10.exe server

6. Terminal 2 (Client):

   Part A: Hello communication
   .\10.exe hello

   Part B: File transfer
   .\10.exe file sample.txt

7. Verify received file:
   Get-Content sample.txt
   Get-Content received_file.txt

   Verify hash values:
   Get-FileHash sample.txt
   Get-FileHash received_file.txt

8. In Wireshark, observe TCP handshake, DATA, ACK
   and connection termination.
   Right-click packet -> Follow -> TCP Stream.

9. Stop capture and save as tcp_capture.pcapng.

10. Stop server using Ctrl+C.

Result: TCP Hello communication and file transfer were
implemented and packets were analyzed using Wireshark.
*/