#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <algorithm>

using namespace std;

namespace util {
  inline string general_config_parser(string field_name, string file_name) {
    ifstream file(file_name);
    string value;
    string lastInstance;
    if (file.is_open()) {
        string line;
        while (getline(file, line)) {
            if (line.find(field_name) != string::npos) {
                lastInstance = line;
            }
        }
        if (!lastInstance.empty()) {
          size_t pos = lastInstance.find_first_of("=");
          // Remove any whitespace characters after the delimiter
          string value = lastInstance.substr(pos + 1);
          value.erase(0, value.find_first_not_of(" \t"));
          file.close();
          return value;
        }
        else {
            cout << "ERROR: " + field_name + "not found!" << endl;
            file.close();
            exit(-1);
        }
    }
    else {
        cout << "ERROR: Unable to open file!" << endl;
        file.close();
        exit(-1);
    }
    file.close();
    return NULL;
  };

  inline bool getBool(const std::string& str) {
    std::string lowerStr = str;
    std::transform(lowerStr.begin(), lowerStr.end(), lowerStr.begin(), ::tolower); // Convert to lowercase

    if (lowerStr == "true") {
        return true;
    } else if (lowerStr == "false") {
        return false;
    } else {
        throw std::invalid_argument("Invalid string for boolean conversion");
    }
}

};
#endif
