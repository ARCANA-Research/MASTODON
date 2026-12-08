#include <addr.h>

AddrBlock::AddrBlock(uint32_t addr_, uint32_t regFileAddr_, uint32_t regFile2load_, uint32_t reg2load_, uint32_t row2load_, uint32_t byte2load_){
  this->addr = addr_;
  this->regFileAddr = regFileAddr_; 
  this->regFile2load = regFile2load_;
  this->reg2load = reg2load_;
  this->row2load = row2load_;
  this->byte2load = byte2load_;
}

AddrBlock::~AddrBlock(){
 //None
}

// print func
void AddrBlock::printAddr(){
  std::cout << "Addr: " << this->addr << std::endl;;
  std::cout << "RegFile: " << this->regFile2load << std::endl;
  std::cout << "RegFileAddr: " << this->regFileAddr << std::endl;
  std::cout << "Reg: " << this->reg2load << std::endl;
  std::cout << "Row: " << this->row2load << std::endl;
  std::cout << "Byte: " << this->byte2load << std::endl;
}


uint32_t AddrBlock::getAddr(){
  return this->addr;
}

uint32_t AddrBlock::getRegFileAddr(){
  return this->regFileAddr;
}

uint32_t AddrBlock::getRegFile2Load(){
  return this->regFile2load;
}

uint32_t AddrBlock::getReg2Load(){
  return this->reg2load;
}


uint32_t AddrBlock::getRow2Load(){
  return this->row2load;
}

uint32_t AddrBlock::getByte2Load(){
  return this->byte2load;
}
