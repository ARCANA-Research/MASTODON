#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <vector>
#include <fstream>
#include <iostream>

using namespace std;

namespace util {
  inline string general_config_parser(string field_name, string file_name) {
    ifstream file(file_name);
    if (!file.is_open()) {
        cout << "ERROR: Unable to open file " << file_name << "!" << endl;
        exit(-1);
    }
    string line, value;
    bool found = false;
    while (getline(file, line)) {
        size_t pos = line.find('=');
        if (pos == string::npos)
            continue;
        // Compare the whole key, not a substring, so "set_CV" does not match "reset_CV"
        string key = line.substr(0, pos);
        key.erase(key.find_last_not_of(" \t\r") + 1);
        key.erase(0, key.find_first_not_of(" \t"));
        if (key != field_name)
            continue;
        value = line.substr(pos + 1);
        value.erase(0, value.find_first_not_of(" \t"));
        value.erase(value.find_last_not_of(" \t\r") + 1);
        found = true;  
    }
    if (!found) {
        cout << "ERROR: " << field_name << " not found!" << endl;
        exit(-1);
    }
    return value;
}
}
#endif
