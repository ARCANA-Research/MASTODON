#ifndef RACER_UOP_H
#define RACER_UOP_H
#include <string>
#include <string.h>
#include <vector>
#include <iostream>
#include <stdio.h>

#include "help.h"
using namespace std;

/// RACER Micro-Op Types
enum Racer_Uop_Type {
BOOLEAN, ///< In-memory primitives
TRANSFER, ///< BUF: transfering data to and from tile/buffer
PIPELINECTRL, ///< LOCK/RELEASE/STALL psuedo micro-op to be merged
PREDICATE, ///< MASK instructions
FLOW, 
UOP_NOP ///< NOP instruction, nothing happen for one cycle
};

class Racer_Uop{
public:
  // General Info
  string raw;
  string command;
  string packet_signal;
  string stall_signal;
  vector <string> fields;
  size_t field_length;

  Racer_Uop_Type type;

  // PIPELINECTRL fields
  size_t tile_id;

  // Member function
  Racer_Uop(){};
  Racer_Uop(string raw_, string command_);
  Racer_Uop(std::string raw_, size_t reg0 = 0, size_t reg1 = 0, size_t reg2 = 0, std::string packetSignal = "", uint32_t startTile = 0, uint32_t endTile = 0);
  Racer_Uop(std::string raw_, bool templateOp);

  void setFunc(std::string func);
  void setOperands(size_t reg0, size_t reg1, size_t reg2);
  void dump();
  bool checkPseudoOp();
  void setPacketSignal(std::string packetSignal);
  std::string getPacketSignal();
  void setRegs(size_t reg0, size_t reg1, size_t reg2);

  
private:
};

#endif
