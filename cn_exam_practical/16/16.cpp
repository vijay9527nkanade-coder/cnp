
#include <iostream>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>
using namespace std;

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

// Domain name to IP address
void forwardLookup(string domain) {

    addrinfo hints = {};
    addrinfo* result = NULL;

    hints.ai_family = AF_INET;

    if (getaddrinfo(domain.c_str(), NULL,
                    &hints, &result) != 0) {

        cout << "Domain not found\n";
        return;
    }

    cout << "Domain Name: " << domain << endl;
    cout << "IP Addresses:\n";

    for (addrinfo* p = result; p != NULL;
         p = p->ai_next) {

        sockaddr_in* addr =
            (sockaddr_in*)p->ai_addr;

        cout << inet_ntoa(addr->sin_addr) << endl;
    }

    freeaddrinfo(result);
}

// IP address to domain name
void reverseLookup(string ip) {

    sockaddr_in address = {};

    address.sin_family = AF_INET;

    if (inet_pton(AF_INET, ip.c_str(),
                  &address.sin_addr) != 1) {

        cout << "Invalid IP address\n";
        return;
    }

    char hostname[NI_MAXHOST];

    if (getnameinfo((sockaddr*)&address,
                    sizeof(address),
                    hostname, sizeof(hostname),
                    NULL, 0, NI_NAMEREQD) != 0) {

        cout << "Hostname not found\n";
        return;
    }

    cout << "IP Address: " << ip << endl;
    cout << "Hostname: " << hostname << endl;
}

int main() {

    WSADATA wsa;

    // Initialize Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {

        cout << "Winsock initialization failed\n";
        return 1;
    }

    int choice;
    string input;

    do {

        cout << "\n===== DNS LOOKUP =====\n";
        cout << "1. Domain Name to IP Address\n";
        cout << "2. IP Address to Domain Name\n";
        cout << "3. Exit\n";
        cout << "Enter your choice: ";

        if (!(cin >> choice))
            break;

        switch (choice) {

            case 1:
                cout << "Enter Domain Name: ";
                cin >> input;
                forwardLookup(input);
                break;

            case 2:
                cout << "Enter IP Address: ";
                cin >> input;
                reverseLookup(input);
                break;

            case 3:
                cout << "Program terminated\n";
                break;

            default:
                cout << "Invalid choice\n";
        }

    } while (choice != 3);

    WSACleanup();

    return 0;
}


/*
PRACTICAL 16 – DNS LOOKUP

1. Open PowerShell:
   cd D:\cn_exam_practical\12_th

2. Compile:
   g++ -std=c++14 16.cpp -o 16.exe -lws2_32

3. Execute:
   .\16.exe

4. Forward DNS Lookup (Choice 1):
   dns.google
   www.google.com

5. Reverse DNS Lookup (Choice 2):
   8.8.8.8  -> dns.google
   1.1.1.1  -> one.one.one.one

6. Invalid IP Test (Choice 2):
   999.999.999.999
   Expected: Invalid IP address.

7. Exit (Choice 3).

8. Verify using commands (Optional):
   nslookup dns.google
   nslookup 8.8.8.8
   nslookup www.google.com
   nslookup 1.1.1.1

Result: Forward and reverse DNS lookup were implemented
using C++ Winsock functions.
*/