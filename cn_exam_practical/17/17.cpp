
#include <iostream>
#include <fstream>
#include <iomanip>
#include <vector>
#include <string>
#include <sstream>
#include <cstdint>
#include <algorithm>
using namespace std;

typedef unsigned char BYTE;

// Read 16-bit network byte order
unsigned int read16(const BYTE* p) {
    return (p[0] << 8) | p[1];
}

// Read 32-bit network byte order
uint32_t read32(const BYTE* p) {
    return (uint32_t(p[0]) << 24) |
           (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8) |
            uint32_t(p[3]);
}

// Read PCAP integer according to byte order
uint32_t pcap32(const BYTE* p, bool little) {
    if (little)
        return uint32_t(p[0]) |
               (uint32_t(p[1]) << 8) |
               (uint32_t(p[2]) << 16) |
               (uint32_t(p[3]) << 24);

    return read32(p);
}

// Convert MAC address into readable format
string macAddress(const BYTE* p) {
    stringstream ss;

    for (int i = 0; i < 6; i++) {
        if (i != 0)
            ss << ":";

        ss << hex << setw(2) << setfill('0')
           << int(p[i]);
    }

    return ss.str();
}

// Convert IPv4 address into readable format
string ipAddress(const BYTE* p) {
    stringstream ss;

    ss << int(p[0]) << "."
       << int(p[1]) << "."
       << int(p[2]) << "."
       << int(p[3]);

    return ss.str();
}

// ---------------- TCP ANALYSIS ----------------
void analyzeTCP(const BYTE* p, int size) {

    if (size < 20) {
        cout << "Incomplete TCP header\n";
        return;
    }

    int headerLength = (p[12] >> 4) * 4;

    if (headerLength < 20 || headerLength > size) {
        cout << "Invalid or incomplete TCP header\n";
        return;
    }

    cout << "\n----- TCP HEADER -----\n";

    cout << "Source Port       : " << read16(p) << endl;
    cout << "Destination Port  : " << read16(p + 2) << endl;
    cout << "Sequence Number   : " << read32(p + 4) << endl;
    cout << "Acknowledgment    : " << read32(p + 8) << endl;
    cout << "Header Length     : " << headerLength
         << " bytes\n";

    cout << "Flags             : ";

    if (p[13] & 0x80) cout << "CWR ";
    if (p[13] & 0x40) cout << "ECE ";
    if (p[13] & 0x20) cout << "URG ";
    if (p[13] & 0x10) cout << "ACK ";
    if (p[13] & 0x08) cout << "PSH ";
    if (p[13] & 0x04) cout << "RST ";
    if (p[13] & 0x02) cout << "SYN ";
    if (p[13] & 0x01) cout << "FIN ";

    cout << endl;

    cout << "Window Size       : " << read16(p + 14) << endl;

    cout << "Checksum          : 0x"
         << hex << read16(p + 16) << dec << endl;
}

// ---------------- UDP ANALYSIS ----------------
void analyzeUDP(const BYTE* p, int size) {

    if (size < 8) {
        cout << "Incomplete UDP header\n";
        return;
    }

    cout << "\n----- UDP HEADER -----\n";

    cout << "Source Port       : " << read16(p) << endl;
    cout << "Destination Port  : " << read16(p + 2) << endl;
    cout << "UDP Length        : " << read16(p + 4)
         << " bytes\n";

    cout << "Checksum          : 0x"
         << hex << read16(p + 6) << dec << endl;
}

// ---------------- IP ANALYSIS ----------------
void analyzeIP(const BYTE* p, int size) {

    if (size < 20) {
        cout << "Incomplete IPv4 header\n";
        return;
    }

    int version = p[0] >> 4;
    int headerLength = (p[0] & 0x0F) * 4;
    int totalLength = read16(p + 2);
    int protocol = p[9];

    if (version != 4 || headerLength < 20 ||
        headerLength > size ||
        totalLength < headerLength) {

        cout << "Invalid IPv4 packet\n";
        return;
    }

    cout << "\n----- IP HEADER -----\n";

    cout << "IP Version        : " << version << endl;
    cout << "Header Length     : " << headerLength
         << " bytes\n";
    cout << "Total Length      : " << totalLength
         << " bytes\n";
    cout << "Identification    : " << read16(p + 4) << endl;
    cout << "TTL               : " << int(p[8]) << endl;

    cout << "Protocol          : " << protocol;

    if (protocol == 6) cout << " (TCP)";
    else if (protocol == 17) cout << " (UDP)";
    else if (protocol == 1) cout << " (ICMP)";

    cout << endl;

    cout << "Source IP         : " << ipAddress(p + 12)
         << endl;

    cout << "Destination IP    : " << ipAddress(p + 16)
         << endl;

    cout << "Checksum          : 0x"
         << hex << read16(p + 10) << dec << endl;

    // Skip non-initial fragmented packets
    if ((read16(p + 6) & 0x1FFF) != 0) {
        cout << "Non-initial IP fragment\n";
        return;
    }

    int remaining = min(size, totalLength) - headerLength;

    if (protocol == 6)
        analyzeTCP(p + headerLength, remaining);

    else if (protocol == 17)
        analyzeUDP(p + headerLength, remaining);
}

// ---------------- ETHERNET ANALYSIS ----------------
void analyzeEthernet(const BYTE* p, int size) {

    if (size < 14) {
        cout << "Incomplete Ethernet header\n";
        return;
    }

    unsigned int type = read16(p + 12);

    cout << "\n----- ETHERNET HEADER -----\n";

    cout << "Destination MAC   : " << macAddress(p) << endl;
    cout << "Source MAC        : " << macAddress(p + 6)
         << endl;

    cout << "EtherType         : 0x"
         << hex << setw(4) << setfill('0')
         << type << dec << setfill(' ');

    if (type == 0x0800) cout << " (IPv4)";
    else if (type == 0x0806) cout << " (ARP)";
    else if (type == 0x86DD) cout << " (IPv6)";

    cout << endl;

    cout << "Header Length     : 14 bytes\n";

    if (type == 0x0800)
        analyzeIP(p + 14, size - 14);
}

// ---------------- MAIN FUNCTION ----------------
int main(int argc, char* argv[]) {

    string filename = "capture.pcap";

    if (argc >= 2)
        filename = argv[1];

    ifstream file(filename, ios::binary);

    if (!file) {
        cout << "Cannot open PCAP file\n";
        return 1;
    }

    // Read PCAP global header (24 bytes)
    BYTE globalHeader[24];

    if (!file.read((char*)globalHeader, 24)) {
        cout << "Invalid PCAP file\n";
        return 1;
    }

    uint32_t magic = read32(globalHeader);
    bool little;

    if (magic == 0xD4C3B2A1 ||
        magic == 0x4D3CB2A1)
        little = true;

    else if (magic == 0xA1B2C3D4 ||
             magic == 0xA1B23C4D)
        little = false;

    else {
        cout << "Unsupported file format.\n";
        cout << "Save capture in PCAP format, not PCAPNG.\n";
        return 1;
    }

    // Check Ethernet link-layer format
    uint32_t linkType =
        pcap32(globalHeader + 20, little) & 0xFFFF;

    if (linkType != 1) {
        cout << "This capture is not Ethernet format.\n";
        return 1;
    }

    cout << "===== PACKET ANALYZER =====\n";
    cout << "File: " << filename << endl;

    BYTE packetHeader[16];
    int packetNumber = 0;

    // Read each captured packet
    while (file.read((char*)packetHeader, 16)) {

        uint32_t length =
            pcap32(packetHeader + 8, little);

        uint32_t originalLength =
            pcap32(packetHeader + 12, little);

        if (length == 0 || length > 16777216) {
            cout << "Invalid packet length\n";
            break;
        }

        vector<BYTE> packet(length);

        if (!file.read((char*)packet.data(), length)) {
            cout << "Incomplete packet data\n";
            break;
        }

        packetNumber++;

        cout << "\n================================\n";
        cout << "PACKET NUMBER: " << packetNumber << endl;
        cout << "Captured Length: " << length << " bytes\n";
        cout << "Original Length: " << originalLength
             << " bytes\n";

        analyzeEthernet(packet.data(), (int)length);
    }

    cout << "\n================================\n";
    cout << "Total Packets Analyzed: "
         << packetNumber << endl;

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