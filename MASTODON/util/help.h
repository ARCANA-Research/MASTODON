#ifndef HELP_H
#define HELP_H


#include "string.h"

namespace help{
  inline std::string vec2str(std::vector <std::string> input) {
    std::string ret = "";
    for (size_t i = 0; i < input.size(); i+=1) {
      ret += input[i];
      ret += " ";
    }
    return ret;
  }
}

#endif
