#include <iostream>
#include <fstream>
#include <iomanip>
#include <vector>
#include <string>
#include <cstdint>
using namespace std;

typedef unsigned char BYTE;

// Read 16-bit value
unsigned int read16(BYTE* p) {

    return (p[0] << 8) | p[1];
}

// Read 32-bit value
uint32_t read32(BYTE* p) {

    return (uint32_t(p[0]) << 24) |
           (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) |
            uint32_t(p[3]);
}

// Display MAC address
void printMAC(BYTE* p) {

    for (int i = 0; i < 6; i++) {

        if (i != 0)
            cout << ":";

        cout << hex << setw(2) << setfill('0')
             << int(p[i]);
    }

    cout << dec << setfill(' ') << endl;
}

// Display IP address
void printIP(BYTE* p) {

    cout << int(p[0]) << "."
         << int(p[1]) << "."
         << int(p[2]) << "."
         << int(p[3]) << endl;
}

// TCP analysis
void analyzeTCP(BYTE* p, int size) {

    if (size < 20) {
        cout << "Invalid TCP header\n";
        return;
    }

    cout << "\n----- TCP HEADER -----\n";

    cout << "Source Port: " << read16(p) << endl;
    cout << "Destination Port: " << read16(p + 2) << endl;
    cout << "Sequence Number: " << read32(p + 4) << endl;
    cout << "Acknowledgment: " << read32(p + 8) << endl;
    cout << "Header Length: " << (p[12] >> 4) * 4 << endl;

    cout << "Flags: ";

    if (p[13] & 0x20) cout << "URG ";
    if (p[13] & 0x10) cout << "ACK ";
    if (p[13] & 0x08) cout << "PSH ";
    if (p[13] & 0x04) cout << "RST ";
    if (p[13] & 0x02) cout << "SYN ";
    if (p[13] & 0x01) cout << "FIN ";

    cout << endl;

    cout << "Window Size: " << read16(p + 14) << endl;
    cout << "Checksum: " << read16(p + 16) << endl;
}

// UDP analysis
void analyzeUDP(BYTE* p, int size) {

    if (size < 8) {
        cout << "Invalid UDP header\n";
        return;
    }

    cout << "\n----- UDP HEADER -----\n";

    cout << "Source Port: " << read16(p) << endl;
    cout << "Destination Port: " << read16(p + 2) << endl;
    cout << "Length: " << read16(p + 4) << endl;
    cout << "Checksum: " << read16(p + 6) << endl;
}

// IPv4 analysis
void analyzeIP(BYTE* p, int size) {

    if (size < 20) {
        cout << "Invalid IP header\n";
        return;
    }

    int version = p[0] >> 4;
    int headerLength = (p[0] & 0x0F) * 4;
    int totalLength = read16(p + 2);
    int protocol = p[9];

    if (version != 4 || headerLength < 20 ||
        headerLength > size || totalLength < headerLength) {

        cout << "Invalid IP packet\n";
        return;
    }

    cout << "\n----- IP HEADER -----\n";

    cout << "Version: " << version << endl;
    cout << "Header Length: " << headerLength << endl;
    cout << "Total Length: " << totalLength << endl;
    cout << "Identification: " << read16(p + 4) << endl;
    cout << "TTL: " << int(p[8]) << endl;
    cout << "Protocol: " << protocol << endl;
    cout << "Checksum: " << read16(p + 10) << endl;

    cout << "Source IP: ";
    printIP(p + 12);

    cout << "Destination IP: ";
    printIP(p + 16);

    // Skip non-initial IP fragments
    if (read16(p + 6) & 0x1FFF)
        return;

    if (totalLength < size)
        size = totalLength;

    if (protocol == 6)
        analyzeTCP(p + headerLength, size - headerLength);

    else if (protocol == 17)
        analyzeUDP(p + headerLength, size - headerLength);
}

// Ethernet analysis
void analyzeEthernet(BYTE* p, int size) {

    if (size < 14) {
        cout << "Invalid Ethernet header\n";
        return;
    }

    int type = read16(p + 12);

    cout << "\n----- ETHERNET HEADER -----\n";

    cout << "Destination MAC: ";
    printMAC(p);

    cout << "Source MAC: ";
    printMAC(p + 6);

    cout << "EtherType: 0x" << hex << type << dec << endl;
    cout << "Header Length: 14 bytes\n";

    if (type == 0x0800)
        analyzeIP(p + 14, size - 14);
}

int main(int argc, char* argv[]) {

    string filename = "capture.pcap";

    if (argc >= 2)
        filename = argv[1];

    ifstream file(filename, ios::binary);

    if (!file) {
        cout << "Cannot open file\n";
        return 1;
    }

    // Read PCAP global header
    uint32_t globalHeader[6];

    if (!file.read((char*)globalHeader, 24)) {
        cout << "Invalid PCAP file\n";
        return 1;
    }

    // Check PCAP format
    if (globalHeader[0] != 0xA1B2C3D4 &&
        globalHeader[0] != 0xA1B23C4D) {

        cout << "Unsupported PCAP format\n";
        return 1;
    }

    // Check Ethernet format
    if ((globalHeader[5] & 0xFFFF) != 1) {
        cout << "Not an Ethernet capture\n";
        return 1;
    }

    uint32_t packetHeader[4];
    int packetNumber = 0;

    cout << "===== PACKET ANALYZER =====\n";

    // Read packets
    while (file.read((char*)packetHeader, 16)) {

        uint32_t length = packetHeader[2];

        if (length == 0 || length > 16777216) {
            cout << "Invalid packet length\n";
            break;
        }

        vector<BYTE> packet(length);

        if (!file.read((char*)packet.data(), length)) {
            cout << "Incomplete packet\n";
            break;
        }

        packetNumber++;

        cout << "\n============================\n";
        cout << "Packet Number: " << packetNumber << endl;
        cout << "Captured Length: " << length << endl;
        cout << "Original Length: " << packetHeader[3] << endl;

        analyzeEthernet(packet.data(), length);
    }

    cout << "\nTotal Packets: " << packetNumber << endl;

    file.close();

    return 0;
}



/*
PRACTICAL 17 – ETHERNET, IP, TCP AND UDP PACKET ANALYSIS

1. Open PowerShell:
   cd D:\cn_exam_practical\13_th

2. Compile:
   g++ -std=c++14 17.cpp -o 17.exe

3. Open Wireshark:
   Select active Ethernet or compatible Wi-Fi adapter.
   Start capturing packets.

4. Generate network traffic:

   IP/ICMP packets:
   ping 8.8.8.8

   TCP packets:
   curl.exe -4 --http1.1 https://example.com

   UDP packets:
   nslookup example.com 8.8.8.8

5. Apply Wireshark filter:
   eth && ip && (tcp || udp || icmp)

6. Stop capture and export:
   File -> Export Specified Packets -> Displayed packets.
   Save as capture.pcap in the practical folder.

   Note: Select PCAP format, not PCAPNG.

7. Execute:
   .\17.exe capture.pcap

8. Save output (Optional):
   .\17.exe capture.pcap | Tee-Object analysis.txt

9. Compare program output with Wireshark:
   Ethernet: Source and destination MAC addresses.
   IP: IP addresses, header length, TTL and protocol.
   TCP: Ports, sequence number, ACK and flags.
   UDP: Ports, length and checksum.

Result: Ethernet, IPv4, TCP and UDP packet formats
were analyzed using C++ and Wireshark.
*/