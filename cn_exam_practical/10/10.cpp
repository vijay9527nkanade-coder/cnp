
#include <iostream>
#include <fstream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

const int PORT = 5005;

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

// Send a text message
bool sendText(SOCKET sock, string msg) {
    return sendAll(sock, msg.c_str(), (int)msg.size());
}

// Receive text until sender finishes
string receiveText(SOCKET sock) {
    char buffer[1024];
    string msg;
    int n;

    while ((n = recv(sock, buffer, sizeof(buffer), 0)) > 0)
        msg.append(buffer, n);

    if (n == SOCKET_ERROR)
        cout << "Receiving failed\n";

    return msg;
}

// ---------------- SERVER ----------------
void server(SOCKET sock, sockaddr_in address) {

    if (bind(sock, (sockaddr*)&address,
             sizeof(address)) == SOCKET_ERROR) {
        cout << "Bind failed\n";
        return;
    }

    if (listen(sock, 5) == SOCKET_ERROR) {
        cout << "Listen failed\n";
        return;
    }

    cout << "Server waiting on port " << PORT << "...\n";

    while (true) {

        SOCKET client = accept(sock, NULL, NULL);

        if (client == INVALID_SOCKET)
            break;

        cout << "\nClient connected\n";

        char mode;

        if (recv(client, &mode, 1, 0) != 1) {
            closesocket(client);
            continue;
        }

        // A. HELLO COMMUNICATION
        if (mode == 'H') {

            string message = receiveText(client);

            cout << "Client: " << message << endl;

            string reply = "Hello from Server!";

            sendText(client, reply);

            cout << "Server: " << reply << endl;
        }

        // B. FILE TRANSFER
        else if (mode == 'F') {

            ofstream file("received_file.txt", ios::binary);

            if (!file) {
                cout << "Cannot create file\n";
                sendText(client, "FILE TRANSFER FAILED");
                closesocket(client);
                continue;
            }

            char buffer[1024];
            int n;
            long long total = 0;

            cout << "Receiving file...\n";

            while ((n = recv(client, buffer,
                             sizeof(buffer), 0)) > 0) {

                file.write(buffer, n);
                total += n;
            }

            file.close();

            if (n == 0 && file) {
                cout << "File received successfully\n";
                cout << "Saved as: received_file.txt\n";
                cout << "Bytes received: " << total << endl;

                sendText(client, "FILE RECEIVED SUCCESSFULLY");
            }
            else {
                cout << "File transfer failed\n";
                sendText(client, "FILE TRANSFER FAILED");
            }
        }

        else {
            cout << "Invalid request\n";
        }

        shutdown(client, SD_SEND);
        closesocket(client);

        cout << "Client disconnected\n";
        cout << "Waiting for next client...\n";
    }
}

// ---------------- HELLO CLIENT ----------------
void helloClient(SOCKET sock) {

    string message = "Hello from Client!";

    // H indicates Hello mode
    if (!sendText(sock, "H" + message)) {
        cout << "Sending failed\n";
        return;
    }

    cout << "Client: " << message << endl;

    // Finished sending, but can still receive
    shutdown(sock, SD_SEND);

    cout << "Server: " << receiveText(sock) << endl;
}

// ---------------- FILE CLIENT ----------------
void fileClient(SOCKET sock, string filename) {

    ifstream file(filename, ios::binary);

    if (!file) {
        cout << "File not found\n";
        return;
    }

    // F indicates File Transfer mode
    if (!sendText(sock, "F"))
        return;

    char buffer[1024];
    long long total = 0;

    cout << "Sending file: " << filename << endl;

    while (file.read(buffer, sizeof(buffer)) ||
           file.gcount() > 0) {

        int n = (int)file.gcount();

        if (!sendAll(sock, buffer, n)) {
            cout << "File sending failed\n";
            return;
        }

        total += n;
    }

    if (file.bad() || !file.eof()) {
        cout << "File reading failed\n";
        return;
    }

    file.close();

    // Indicate end of file transmission
    shutdown(sock, SD_SEND);

    cout << "Bytes sent: " << total << endl;
    cout << "Server: " << receiveText(sock) << endl;
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "Server: tcp.exe server\n";
        cout << "Hello: tcp.exe hello\n";
        cout << "File: tcp.exe file sample.txt\n";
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

    // Server mode
    if (mode == "server") {
        server(sock, address);
    }

    // Client mode
    else {

        if (connect(sock, (sockaddr*)&address,
                    sizeof(address)) == SOCKET_ERROR) {

            cout << "Connection failed\n";
        }
        else {

            cout << "Connected to server\n";

            if (mode == "hello")
                helloClient(sock);

            else if (mode == "file")
                fileClient(sock, argv[2]);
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