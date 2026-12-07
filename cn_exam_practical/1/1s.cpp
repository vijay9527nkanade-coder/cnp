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

// Encode binary data
vector<int> encode(int choice) {

    vector<int> signal;

    int level = -1;

    if (choice == 6)
        level = 1;

    int a, b;

    for (char bit : bits) {

        switch (choice) {

            case 1: // Unipolar NRZ

                if (bit == '1')
                    a = 1;
                else
                    a = 0;

                b = a;
                break;

            case 2: // Polar NRZ

                if (bit == '1')
                    a = 1;
                else
                    a = -1;

                b = a;
                break;

            case 3: // NRZ Inverted

                if (bit == '1')
                    level = -level;

                a = level;
                b = level;
                break;

            case 4: // Bipolar AMI

                if (bit == '1') {
                    level = -level;
                    a = level;
                }
                else {
                    a = 0;
                }

                b = a;
                break;

            case 5: // Manchester

                if (bit == '0')
                    a = 1;
                else
                    a = -1;

                b = -a;
                break;

            case 6: // Differential Manchester

                if (bit == '0')
                    level = -level;

                a = level;
                b = -level;
                level = b;
                break;
        }

        signal.push_back(a);
        signal.push_back(b);
    }

    return signal;
}

// Display encoded signal
void show(int choice) {

    vector<int> signal = encode(choice);

    cout << "\n=== " << names[choice] << " ===\n";
    cout << "Data: " << bits << endl;

    cout << "Levels: ";

    for (int i = 0; i < signal.size(); i++) {

        if (signal[i] == 1)
            cout << "+";
        else if (signal[i] == -1)
            cout << "-";
        else
            cout << "0";

        if (i % 2 == 1)
            cout << " ";
    }

    // Display binary bits
    cout << "\n\n     ";

    for (char bit : bits)
        cout << bit << "       ";

    cout << endl;

    // Display waveform
    for (int row = 1; row >= -1; row--) {

        if (row == 1)
            cout << "+V | ";
        else if (row == 0)
            cout << " 0 | ";
        else
            cout << "-V | ";

        for (int value : signal) {

            if (value == row)
                cout << "----";
            else
                cout << "    ";
        }

        cout << endl;
    }
}

// Read binary data
bool readData() {

    while (true) {

        cout << "Enter binary data: ";

        if (!(cin >> bits))
            return false;

        if (bits.find_first_not_of("01") == string::npos)
            return true;

        cout << "Invalid binary data\n";
    }
}

int main() {

    int choice;

    if (!readData())
        return 1;

    while (true) {

        cout << "\n===== LINE CODING MENU =====\n";

        for (int i = 1; i <= 6; i++)
            cout << i << ". " << names[i] << endl;

        cout << "7. Enter new data\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";

        if (!(cin >> choice))
            break;

        if (choice == 0)
            break;

        else if (choice >= 1 && choice <= 6)
            show(choice);

        else if (choice == 7) {

            if (!readData())
                break;
        }
        else {
            cout << "Invalid choice\n";
        }
    }

    return 0;
}



/*

g++ -std=c++14 1.cpp -o 1.exe
.\1.exe

*/