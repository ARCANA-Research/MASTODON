#include "myExceptions.h"

InvalidInstrException::InvalidInstrException{
private:
  string message;
public:
  InvalidInstrException (const std::string& raw, const std::string& type)
    : message(std::string("Invalid Instruction: ") + raw + std::string(" of type: ") + type)
  {
  }
  const char* what() const throw()
  {
    return message.c_str();
  }
};

