#include <iostream>
#include <string>
#include <sstream>
#include <cmath>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

const int PORT = 5006;
const double PI = acos(-1.0);

// Send complete message
bool sendText(SOCKET sock, string msg) {

    int total = 0;

    while (total < msg.size()) {

        int n = send(sock, msg.c_str() + total,
                     msg.size() - total, 0);

        if (n <= 0)
            return false;

        total += n;
    }

    return true;
}

// Receive complete message
string receiveText(SOCKET sock) {

    char buffer[1024];
    string msg;
    int n;

    while (true) {

        n = recv(sock, buffer, sizeof(buffer), 0);

        if (n <= 0)
            break;

        msg.append(buffer, n);
    }

    if (n == SOCKET_ERROR)
        return "";

    return msg;
}

// Calculator function
string calculate(string request) {

    stringstream ss(request);

    string mode, op;
    double a, b, result;

    ss >> mode;

    // Arithmetic calculator
    if (mode == "arith") {

        if (!(ss >> a >> op >> b))
            return "Invalid expression";

        if ((op == "/" || op == "%") && b == 0)
            return "Error: Division by zero";

        if (op == "+")
            result = a + b;

        else if (op == "-")
            result = a - b;

        else if (op == "*")
            result = a * b;

        else if (op == "/")
            result = a / b;

        else if (op == "%")
            result = fmod(a, b);

        else if (op == "^")
            result = pow(a, b);

        else
            return "Invalid operator";
    }

    // Trigonometric calculator
    else if (mode == "trig") {

        if (!(ss >> op >> a))
            return "Invalid expression";

        double rad = a * PI / 180;

        double s = sin(rad);
        double c = cos(rad);

        if ((op == "tan" || op == "sec") &&
            fabs(c) < 1e-10)
            return "Undefined result";

        if ((op == "cot" || op == "csc") &&
            fabs(s) < 1e-10)
            return "Undefined result";

        if (op == "sin")
            result = s;

        else if (op == "cos")
            result = c;

        else if (op == "tan")
            result = s / c;

        else if (op == "sec")
            result = 1 / c;

        else if (op == "csc")
            result = 1 / s;

        else if (op == "cot")
            result = c / s;

        else
            return "Invalid function";
    }
    else {
        return "Invalid mode";
    }

    if (!isfinite(result))
        return "Undefined result";

    if (fabs(result) < 1e-12)
        result = 0;

    return "Result: " + to_string(result);
}

// Server function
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

    cout << "Calculator server started\n";

    while (true) {

        SOCKET client = accept(sock, NULL, NULL);

        if (client == INVALID_SOCKET) {
            cout << "Accept failed\n";
            break;
        }

        string request = receiveText(client);

        cout << "Request: " << request << endl;

        string result = calculate(request);

        cout << result << endl;

        if (!sendText(client, result))
            cout << "Sending failed\n";

        shutdown(client, SD_SEND);
        closesocket(client);
    }
}

// Client function
void client(SOCKET sock, sockaddr_in address,
            string request) {

    if (connect(sock, (sockaddr*)&address,
                sizeof(address)) == SOCKET_ERROR) {

        cout << "Connection failed\n";
        return;
    }

    if (!sendText(sock, request)) {
        cout << "Sending failed\n";
        return;
    }

    // Finish sending request
    if (shutdown(sock, SD_SEND) == SOCKET_ERROR) {
        cout << "Shutdown failed\n";
        return;
    }

    string result = receiveText(sock);

    if (result.empty())
        cout << "No response received\n";
    else
        cout << result << endl;
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        cout << "calc.exe server\n";
        cout << "calc.exe arith 10 + 20\n";
        cout << "calc.exe trig sin 30\n";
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
    address.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Server mode
    if (mode == "server") {

        address.sin_addr.s_addr = INADDR_ANY;

        server(sock, address);
    }

    // Client mode
    else if ((mode == "arith" && argc == 5) ||
             (mode == "trig" && argc == 4)) {

        string request = mode;

        for (int i = 2; i < argc; i++) {
            request += " ";
            request += argv[i];
        }

        client(sock, address, request);
    }
    else {
        cout << "Invalid command\n";
    }

    closesocket(sock);
    WSACleanup();

    return 0;
}

/*
PRACTICAL 11 – TCP CALCULATOR AND WIRESHARK

1. Open PowerShell:
   cd D:\cn_exam_practical\9_th

2. Compile:
   g++ -std=c++14 11.cpp -o 11.exe -lws2_32

3. Open Wireshark:
   Select "Adapter for loopback traffic capture".
   Start capture and apply filter: tcp.port == 5006

4. Terminal 1 (Server):
   .\11.exe server

5. Terminal 2 (Client):

   Part A: Arithmetic Calculator
   .\11.exe arith 10 + 20
   .\11.exe arith 50 - 20
   .\11.exe arith 10 "*" 5
   .\11.exe arith 100 / 5
   .\11.exe arith 17 "%" 5
   .\11.exe arith 2 "^" 3
   .\11.exe arith 10 / 0

   Part B: Trigonometric Calculator
   .\11.exe trig sin 30
   .\11.exe trig cos 60
   .\11.exe trig tan 45
   .\11.exe trig sec 60
   .\11.exe trig csc 30
   .\11.exe trig cot 45
   .\11.exe trig tan 90

6. Verify calculated results and error handling.
   All angles are in degrees.

7. In Wireshark, observe TCP handshake, requests,
   responses, ACK and connection termination.
   Right-click packet -> Follow -> TCP Stream.

8. Stop capture and save as calculator_capture.pcapng.

9. Stop server using Ctrl+C.

Result: Arithmetic and trigonometric calculators were
implemented using TCP and analyzed using Wireshark.
*/