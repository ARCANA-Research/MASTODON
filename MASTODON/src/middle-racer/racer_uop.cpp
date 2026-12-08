#include "racer_uop.h"

Racer_Uop::Racer_Uop(std::string raw_, bool templateUop){
  auto tmp = raw_;
  this->raw = raw_;
  std::vector <std::string> tmp_fields;
  // Split tmp into fields
  size_t pos = 0;
  std::string token;
  std::string delimiter = " ";

  // Main: translate micro-op tmplate to actual micro-ops -------------------
  while ((pos = tmp.find(delimiter)) != std::string::npos) {
      token = tmp.substr(0, pos);
      tmp_fields.push_back(token);
      tmp.erase(0, pos + delimiter.length());
  }
  tmp_fields.push_back(tmp);

  if (tmp_fields[0] == "FILTER") {
    this->type = PIPELINECTRL;
    this->command = tmp_fields[0];
    this->field_length = 2;
    this->tile_id = stoi(tmp_fields[1]);
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else if (tmp_fields[0] == "UNFILTER") {
    this->type = PIPELINECTRL;
    this->command = tmp_fields[0];
    this->field_length = 1;
    this->fields = tmp_fields;
    this->raw = tmp_fields[0];
  }
  else if (tmp_fields[0] == "MASK") {
    this->type = PREDICATE;
    this->command = tmp_fields[0];
    this->field_length = 2;
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else if (tmp_fields[0] == "UNMASK") {
    this->type = PREDICATE;
    this->command = tmp_fields[0];
    this->field_length = 1;
    this->fields = tmp_fields;
}
  else if (tmp_fields[0] == "NOP") {
    this->type = UOP_NOP;
    this->command = tmp_fields[0];
    this->field_length = 1;
    this->fields = tmp_fields;
    this->raw = tmp_fields[0];
  }
  else if (tmp_fields[0] == "BUF" || tmp_fields[0] == "COPY") {
    this->type = TRANSFER;
    this->command = tmp_fields[0];
    this->field_length = 3;
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else if (tmp_fields[0] == "REV"){
    this->type = FLOW;
    this->command = tmp_fields[0];
    this->field_length = 2;
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else {
    this->type = BOOLEAN;
    this->command = tmp_fields[0];
    this->field_length = 4;
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
}

//2 Args Constructor
Racer_Uop::Racer_Uop(string raw_, string command_){ // for quick testing purposes
  this->raw = raw_;
  this->command = command_;
}

Racer_Uop::Racer_Uop(std::string raw_, size_t reg0, size_t reg1, size_t reg2, std::string packetSignal, uint32_t startTile,  uint32_t endTile){
  auto tmp = raw_;
  this->raw = raw_;
  std::vector <std::string> tmp_fields;
  // Split tmp into fields
  size_t pos = 0;
  std::string token;
  std::string delimiter = " ";

  //only set if lock;
  this->packet_signal = packetSignal;

  // Main: translate micro-op tmplate to actual micro-ops -------------------
  while ((pos = tmp.find(delimiter)) != std::string::npos) {
      token = tmp.substr(0, pos);
      tmp_fields.push_back(token);
      tmp.erase(0, pos + delimiter.length());
  }
  tmp_fields.push_back(tmp);

  if (tmp_fields[0] == "FILTER") {
    this->type = PIPELINECTRL;
    this->command = tmp_fields[0];
    this->field_length = 2;
    // this block is soley to handle the RSHIFT "E" register on FILTER
    if (tmp_fields[1] == "E"){
        this->tile_id = startTile; // this is reversed b/c pipeline reversal mode
    } else if (tmp_fields[1] == "S"){
        this->tile_id = endTile;
    } else {
        this->tile_id = stoi(tmp_fields[1]);
    }

    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else if (tmp_fields[0] == "UNFILTER") {
    this->type = PIPELINECTRL;
    this->command = tmp_fields[0];
    this->field_length = 1;
    this->fields = tmp_fields;
    this->raw = tmp_fields[0];
  }
  else if (tmp_fields[0] == "MASK") {
    this->type = PREDICATE;
    this->command = tmp_fields[0];
    this->field_length = 2;
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else if (tmp_fields[0] == "UNMASK") {
    this->type = PREDICATE;
    this->command = tmp_fields[0];
    this->field_length = 1;
    this->fields = tmp_fields;
}
  else if (tmp_fields[0] == "NOP") {
    this->type = UOP_NOP;
    this->command = tmp_fields[0];
    this->field_length = 1;
    this->fields = tmp_fields;
    this->raw = tmp_fields[0];
  }
  else if (tmp_fields[0] == "BUF" || tmp_fields[0] == "COPY") {
    this->type = TRANSFER;
    this->command = tmp_fields[0];
    this->field_length = 3;

    // replace this with more complex mapping if need be
    size_t colA_addr = reg0;
    size_t colB_addr = reg1;
    size_t colC_addr = reg2;

    // start replacement if needed
    if (tmp_fields[1] == "A") {
      tmp_fields[1] = "r" + to_string(colA_addr);
    }
    else if (tmp_fields[1] == "B") {
      tmp_fields[1] = "r" + to_string(colB_addr);
    }
    else if (tmp_fields[1] == "C") {
      tmp_fields[1] = "r" + to_string(colC_addr);
    }

    if (tmp_fields[2] == "A") {
      tmp_fields[2] = "r" + to_string(colA_addr);
    }
    else if (tmp_fields[2] == "B") {
      tmp_fields[2] = "r" + to_string(colB_addr);
    }
    else if (tmp_fields[2] == "C") {
      tmp_fields[2] = "r" + to_string(colC_addr);
    }

    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
  else {
    this->type = BOOLEAN;
    this->command = tmp_fields[0];
    this->field_length = 4;
    this->fields = tmp_fields;

    size_t colA_addr = reg0;
    size_t colB_addr = reg1;
    size_t colC_addr = reg2;

    // start replacement if needed
    for (size_t i = 0; i < tmp_fields.size(); i+=1) {
      if (tmp_fields[i] == "A") {
        tmp_fields[i] = "r" + to_string(colA_addr);
      }
      else if  (tmp_fields[i] == "B") {
        tmp_fields[i] = "r" + to_string(colB_addr);
      }
      else if  (tmp_fields[i] == "C") {
        tmp_fields[i] = "r" + to_string(colC_addr);
      }
    }
    this->fields = tmp_fields;
    this->raw = help::vec2str(tmp_fields);
  }
}

void Racer_Uop::setFunc(std::string func){
  this->command = func;
}
void Racer_Uop::setOperands(size_t reg0, size_t reg1, size_t reg2){
  ;
}

void Racer_Uop::setPacketSignal(std::string packetSignal){
  this->packet_signal = packetSignal;
}

std::string Racer_Uop::getPacketSignal(){
  return this->packet_signal;
}

void Racer_Uop::dump(){
  std::cout << "uOp.dump(): ";
  for (auto field : this->fields){
    std::cout << field << ", ";
  }
  std::cout << "packet_signal: " << this->packet_signal << ", ";
  std::cout << "stall_signal: " << this->stall_signal << " "; 
  std::cout << std::endl;
}

bool Racer_Uop::checkPseudoOp(){
  if (this->fields[0] == "LOCK") {
    return true;
  } else if (this->fields[0] == "RELEASE") {
    return true;
  } else {
    return false;
  }
}

void Racer_Uop::setRegs(size_t reg0, size_t reg1, size_t reg2){
  size_t colA_addr = reg0;
  size_t colB_addr = reg1;
  size_t colC_addr = reg2;

  // start replacement if needed
  for (size_t i = 0; i < this->fields.size(); i+=1) {
    if (this->fields[i] == "A") {
      this->fields[i] = "r" + to_string(colA_addr);
    }
    else if  (this->fields[i] == "B") {
      this->fields[i] = "r" + to_string(colB_addr);
    }
    else if  (this->fields[i] == "C") {
      this->fields[i] = "r" + to_string(colC_addr);
    }
  }
  this->raw = help::vec2str(fields);
}
