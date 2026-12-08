#ifndef ADDRBLOCK
#define ADDRBLOCK
#include <iostream>
#include <vector>
#include <string>

class AddrBlock{
  public:
  AddrBlock (uint32_t addr_, uint32_t regFileAddr_, uint32_t regFile2load_, uint32_t reg2load_, uint32_t row2load_, uint32_t byte2load_);
  ~AddrBlock();
  uint32_t addr;
  uint32_t regFileAddr;
  uint32_t regFile2load;
  uint32_t reg2load;
  uint32_t row2load;
  uint32_t byte2load;

  // print func
  void printAddr();
  uint32_t getAddr();
  uint32_t getRegFileAddr();
  uint32_t getRegFile2Load();
  uint32_t getReg2Load();
  uint32_t getRow2Load();
  uint32_t getByte2Load();
};
#endif 
