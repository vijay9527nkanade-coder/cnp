
#include <iostream>
#include <string>
#include <sstream>
#include <cmath>
#include <iomanip>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

const int PORT = 5006;
const double PI = acos(-1.0);

// Send complete message
bool sendText(SOCKET sock, string msg) {
    int total = 0;

    while (total < (int)msg.size()) {
        int n = send(sock, msg.c_str() + total,
                     (int)msg.size() - total, 0);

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

    while ((n = recv(sock, buffer,
                     sizeof(buffer), 0)) > 0) {

        msg.append(buffer, n);
    }

    if (n == SOCKET_ERROR)
        return "";

    return msg;
}

// ---------------- CALCULATOR ----------------
string calculate(string request) {

    stringstream ss(request);

    string mode, op;
    double a, b, result;

    ss >> mode;

    // A. Arithmetic Calculator
    if (mode == "ARITH") {

        if (!(ss >> a >> op >> b))
            return "Invalid arithmetic expression";

        if (op == "+")
            result = a + b;

        else if (op == "-")
            result = a - b;

        else if (op == "*")
            result = a * b;

        else if (op == "/") {

            if (b == 0)
                return "Error: Division by zero";

            result = a / b;
        }

        else if (op == "%") {

            if (b == 0)
                return "Error: Modulus by zero";

            result = fmod(a, b);
        }

        else if (op == "^")
            result = pow(a, b);

        else
            return "Invalid arithmetic operator";
    }

    // B. Trigonometric Calculator
    else if (mode == "TRIG") {

        if (!(ss >> op >> a))
            return "Invalid trigonometric expression";

        // Convert degrees to radians
        double rad = a * PI / 180.0;

        if (op == "sin")
            result = sin(rad);

        else if (op == "cos")
            result = cos(rad);

        else if (op == "tan") {

            if (fabs(cos(rad)) < 1e-10)
                return "Error: Tangent undefined";

            result = tan(rad);
        }

        else if (op == "sec") {

            if (fabs(cos(rad)) < 1e-10)
                return "Error: Secant undefined";

            result = 1.0 / cos(rad);
        }

        else if (op == "csc") {

            if (fabs(sin(rad)) < 1e-10)
                return "Error: Cosecant undefined";

            result = 1.0 / sin(rad);
        }

        else if (op == "cot") {

            if (fabs(sin(rad)) < 1e-10)
                return "Error: Cotangent undefined";

            result = cos(rad) / sin(rad);
        }

        else
            return "Invalid trigonometric function";
    }

    else
        return "Invalid calculator mode";

    // Check mathematical errors
    if (!isfinite(result))
        return "Error: Undefined or overflow";

    // Avoid displaying negative zero
    if (fabs(result) < 1e-12)
        result = 0;

    stringstream output;

    output << fixed << setprecision(6) << result;

    return "Result: " + output.str();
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

    cout << "Calculator server waiting on port "
         << PORT << "...\n";

    while (true) {

        SOCKET client = accept(sock, NULL, NULL);

        if (client == INVALID_SOCKET)
            break;

        cout << "\nClient connected\n";

        string request = receiveText(client);

        cout << "Received Request: "
             << request << endl;

        // Perform calculation
        string result = calculate(request);

        cout << result << endl;

        // Send result to client
        sendText(client, result);

        shutdown(client, SD_SEND);
        closesocket(client);

        cout << "Client disconnected\n";
    }
}

// ---------------- CLIENT ----------------
void client(SOCKET sock, sockaddr_in address,
            string request) {

    if (connect(sock, (sockaddr*)&address,
                sizeof(address)) == SOCKET_ERROR) {

        cout << "Connection failed\n";
        return;
    }

    cout << "Connected to calculator server\n";

    cout << "Sending Request: "
         << request << endl;

    if (!sendText(sock, request)) {

        cout << "Sending failed\n";
        return;
    }

    // Finish sending request
    shutdown(sock, SD_SEND);

    // Receive calculated result
    string result = receiveText(sock);

    if (result.empty())
        cout << "No response received\n";
    else
        cout << "Server Response: "
             << result << endl;
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    if (argc < 2) {

        cout << "Server:\n";
        cout << "calc.exe server\n";

        cout << "\nArithmetic:\n";
        cout << "calc.exe arith 10 + 20\n";

        cout << "\nTrigonometry:\n";
        cout << "calc.exe trig sin 30\n";

        return 1;
    }

    string mode = argv[1];

    if (mode != "server" &&
        !(mode == "arith" && argc == 5) &&
        !(mode == "trig" && argc == 4)) {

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

    // Arithmetic calculator
    else if (mode == "arith") {

        string request = string("ARITH ") +
                         argv[2] + " " +
                         argv[3] + " " +
                         argv[4];

        client(sock, address, request);
    }

    // Trigonometric calculator
    else if (mode == "trig") {

        string request = string("TRIG ") +
                         argv[2] + " " +
                         argv[3];

        client(sock, address, request);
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