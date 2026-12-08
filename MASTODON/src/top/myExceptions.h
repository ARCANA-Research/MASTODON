#ifndef myExceptions_H
#define myExceptions_H
#include <exception>
#include <string>
#include <iostream>


class InvalidInstrException : public std::exception{
private:
  std::string message;
public:
  InvalidInstrException (const std::string& raw, const std::string& type)
    : message(std::string("Invalid Instruction: ") + raw + std::string(" of type: ") + type)
  {
  }
  const char* what() const throw();
};

#endif
