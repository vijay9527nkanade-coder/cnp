
#include <iostream>
#include <vector>
#include <string>
using namespace std;

string bits;

string names[] = {
    "Exit",
    "Unipolar NRZ",
    "Polar NRZ",
    "NRZ Inverted",
    "Bipolar AMI",
    "Manchester",
    "Differential Manchester"
};

vector<int> encode(int choice) {
    vector<int> s;
    int level = (choice == 6) ? 1 : -1;
    int a, b;

    for (char bit : bits) {
        switch (choice) {
            case 1: // Unipolar NRZ
                a = b = (bit == '1') ? 1 : 0;
                break;

            case 2: // Polar NRZ
                a = b = (bit == '1') ? 1 : -1;
                break;

            case 3: // NRZ Inverted
                if (bit == '1') level = -level;
                a = b = level;
                break;

            case 4: // Bipolar AMI
                if (bit == '1') level = -level;
                a = b = (bit == '1') ? level : 0;
                break;

            case 5: // Manchester
                a = (bit == '0') ? 1 : -1;
                b = -a;
                break;

            case 6: // Differential Manchester
                if (bit == '0') level = -level;
                a = level;
                b = level = -level;
                break;

            default:
                return {};
        }

        s.insert(s.end(), {a, b});
    }
    return s;
}

void show(int choice) {
    vector<int> s = encode(choice);

    cout << "\n=== " << names[choice] << " ===\n";
    cout << "Data   : " << bits << "\n";
    cout << "Levels : ";

    for (int i = 0; i < s.size(); i++) {
        cout << (s[i] == 1 ? "+" : s[i] == -1 ? "-" : "0");
        if (i % 2 == 1) cout << " ";
    }

    cout << "\n\n     ";
    for (char bit : bits)
        cout << bit << "       ";

    cout << "\n";

    for (int row : {1, 0, -1}) {
        cout << (row == 1 ? "+V | " : row == 0 ? " 0 | " : "-V | ");

        for (int v : s)
            cout << (v == row ? "----" : "    ");

        cout << "\n";
    }
}

void readData() {
    do {
        cout << "Enter binary data: ";
        cin >> bits;

        if (bits.find_first_not_of("01") == string::npos)
            return;

        cout << "Invalid binary data!\n";
    } while (true);
}

int main() {
    int choice;
    readData();

    do {
        cout << "\n------ LINE CODING MENU ------\n";
        cout << "Current Data: " << bits << "\n";

        for (int i = 1; i <= 6; i++)
            cout << i << ". " << names[i] << "\n";

        cout << "7. Enter new data\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";

        if (!(cin >> choice)) return 0;

        if (choice >= 1 && choice <= 6)
            show(choice);
        else if (choice == 7)
            readData();
        else if (choice != 0)
            cout << "Invalid choice!\n";

    } while (choice != 0);

    return 0;
}



/*

g++ -std=c++14 1.cpp -o 1.exe
.\1.exe

*/