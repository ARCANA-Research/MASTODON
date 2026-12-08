#include "instr.h"

void Instr::check_field_length(string raw, size_t field_length, size_t expected_length) {
  if (field_length - 1 != expected_length) 
  {
    printf("ERROR: Racer instr: unexpected field length\n");
    cout << "Instruction: " << raw << endl;
    exit(-1);
  }
}

class InvalidInstrException : public exception{
private:
  std::string message;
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

static std::map<instrType, std::string> instrTypeNames{
	{ARITHMETIC, "ARITHMETIC"},
	{MOVE, "MOVE"},
	{COMPUTE, "COMPUTE"},
	{BRANCH, "BRANCH"},
	{CFLOW, "CFLOW"},
	{MPI, "MPI"},
	{NOP, "NOP"},
	{SUB, "SUB"},
  {REV, "REV"}
};

static std::set<std::string> memInstructions = {
"LB", "LHW", "LW", "LD"
};

static std::unordered_set <std::string> arithInstructionSet;
static int buildSet(std::string const& myFile){
  ifstream myReadFile(myFile);
  std::string myInstr;
  while (getline(myReadFile, myInstr)){
	  myInstr.erase(std::remove(myInstr.begin(), myInstr.end(), '\n'), myInstr.end());
    arithInstructionSet.insert(myInstr);
  }
  myReadFile.close();
  return 0;
}

std::string trimWhitespace(const std::string& str) {
    // Find the first non-whitespace character
    auto start = std::find_if(str.begin(), str.end(), [](unsigned char ch) {
        return !std::isspace(ch);
    });

    // Find the last non-whitespace character
    auto end = std::find_if(str.rbegin(), str.rend(), [](unsigned char ch) {
        return !std::isspace(ch);
    }).base(); // Convert reverse iterator to normal iterator

    // Return the substring from the first to the last non-whitespace character
    return (start < end) ? std::string(start, end) : std::string();
}

Instr::Instr() {};

/**
* @brief Constructor for the Instr class
*
* This constructor parse through a string entry and populate the instr object accordingly
*/
Instr::Instr(string raw_) {
  static int init = buildSet("ListOfSupportedInstructions.txt"); //just the instr set initializer
  // Split instruction into fields
	raw_.erase(std::remove(raw_.begin(), raw_.end(), '\n'), raw_.end());
  this->raw = raw_;
  size_t pos = 0;
  string token;
  string delimiter = " ";
  while ((pos = raw_.find(delimiter)) != std::string::npos){
      token = raw_.substr(0, pos);
      this->fields.push_back(token);
      raw_.erase(0, pos + delimiter.length());
  }
  this->fields.push_back(raw_);
  this->field_length = this->fields.size();
  this->command = this->fields[0];

  // Arithmetic configuration instr
  if (this->command.find("COMPUTE") != std::string::npos) {
    this->type = COMPUTE;
    if (this->command == "COMPUTE") {
      this->check_field_length(this->raw, this->field_length,2);
      sscanf(this->fields[1].c_str(), "%zu", &(this->compute_lane_id));
      sscanf(this->fields[2].c_str(), "%zu", &(this->compute_regfile_id));
    } else if (this->command == "COMPUTE_ALL") {
      this->check_field_length(this->raw, this->field_length,1);
      sscanf(this->fields[1].c_str(), "%zu", &(this->compute_regfile_id));
    } else if (this->command == "COMPUTE_DONE"){
      this->check_field_length(this->raw, this->field_length, 0);
    } else {
      throw InvalidInstrException(this->raw, instrTypeNames[this->type]);
    }
  }

  // Data movement configuration instr
  else if (this->command.find("MOVE") != std::string::npos){
    this->type = MOVE;
    if (this->command == "MOVE") {
      this->check_field_length(this->raw, this->field_length,2);
      sscanf(this->fields[1].c_str(), "%zu", &(this->mov_src_lane));
      sscanf(this->fields[2].c_str(), "%zu", &(this->mov_des_lane));
    } else if (this->command == "MOVE_DONE") {
      this->check_field_length(this->raw, this->field_length,0);
    } else {
      throw InvalidInstrException(this->raw, instrTypeNames[this->type]);
    }
  }

  // Inter-Node interface
  else if (this->command.find("MPI") != std::string::npos){
    this->type = MPI;
    if (this->command == "MPI_SEND") {
      this->check_field_length(this->raw, this->field_length,3);
      sscanf(this->fields[1].c_str(), "%zu", &(this->network_id));
      sscanf(this->fields[2].c_str(), "%zu", &(this->mov_src_lane));
      sscanf(this->fields[3].c_str(), "%zu", &(this->mov_des_lane));
    } else if (this->command == "MPI_RECV") {
      this->check_field_length(this->raw, this->field_length,1);
      sscanf(this->fields[1].c_str(), "%zu", &(this->network_id));
    } else if (this->command == "MPI_BARRIER") {
      this->check_field_length(this->raw, this->field_length,0);
    } else if (this->command == "MPI_INTRP_REQ") {
      this->check_field_length(this->raw, this->field_length, 1);
      sscanf(this->fields[1].c_str(), "%zu", &(this->network_id));
    } else if (this->command == "MPI_INTRP_SERVE") {
      this->check_field_length(this->raw, this->field_length,0);
    } else {
      throw InvalidInstrException(this->raw, instrTypeNames[this->type]);
    }
  }

  // Data movement instr
  else if (this->command.find("MEM") != std::string::npos) {
    this->type = MOVE;
    if (this->command == "MEM_COPY_RSHIFT"){
      this->check_field_length(this->raw, this->field_length,5);
      sscanf(this->fields[1].c_str(), "%zu", &(this->mov_src_regfile_id));
      sscanf(this->fields[2].c_str(), "%zu", &(this->mov_src_reg_addr));
      sscanf(this->fields[3].c_str(), "%zu", &(this->shift_amount));
      sscanf(this->fields[4].c_str(), "%zu", &(this->mov_des_regfile_id));
      sscanf(this->fields[5].c_str(), "%zu", &(this->mov_des_reg_addr));
    } else if (this->command == "MEM_COPY") {
      this->check_field_length(this->raw, this->field_length,4);
      sscanf(this->fields[1].c_str(), "%zu", &(this->mov_src_regfile_id));
      sscanf(this->fields[2].c_str(), "%zu", &(this->mov_src_reg_addr));
      sscanf(this->fields[3].c_str(), "%zu", &(this->mov_des_regfile_id));
      sscanf(this->fields[4].c_str(), "%zu", &(this->mov_des_reg_addr));
    } else if (this->command == "MEM_BCAST") {
      this->check_field_length(this->raw, this->field_length,5);
      sscanf(this->fields[1].c_str(), "%zu", &(this->mov_src_regfile_id));
      sscanf(this->fields[2].c_str(), "%zu", &(this->mov_src_reg_addr));
      sscanf(this->fields[3].c_str(), "%zu", &(this->mov_src_elem_idx));
      sscanf(this->fields[4].c_str(), "%zu", &(this->mov_des_regfile_id));
      sscanf(this->fields[5].c_str(), "%zu", &(this->mov_des_reg_addr));
    } else {
      throw InvalidInstrException(this->raw, instrTypeNames[this->type]);
    } 
  }

  // Need LD/ST
  else if (memInstructions.contains(this->command)){
    this->type = MOVE; 
    this->check_field_length(this->raw, this->field_length,4);
    sscanf(this->fields[1].c_str(), "%zu", &(this->mov_src_regfile_id)); // srcRegFile
    sscanf(this->fields[2].c_str(), "%zu", &(this->mov_src_reg_addr)); // srcReg
    sscanf(this->fields[3].c_str(), "%zu", &(this->mov_des_regfile_id)); // dstRegFile
    sscanf(this->fields[4].c_str(), "%zu", &(this->mov_des_reg_addr)); //dstReg
  }

  // Control flow instr
  else if (this->command.find("FLUSH") != std::string::npos){
      this->check_field_length(this->raw, this->field_length,0);
      this->type = CFLOW;
  }
  else if (this->command.find("RETURN") != std::string::npos) {
    this->check_field_length(this->raw, this->field_length,0);
    this->type = CFLOW;
  }
  else if (this->command.find("JUMP") != std::string::npos) {
    this->check_field_length(this->raw, this->field_length,1);
    sscanf(this->fields[1].c_str(), "%zu", &(this->jump_addr));
    this->type = CFLOW;
  }
  else if (this->command == "NOP") {
    this->check_field_length(this->raw, this->field_length,1);
    this->type = NOP;
    sscanf(this->fields[1].c_str(), "%zu", &(this->delay_cycle));
  }


  // Branch-related instr
  else if (this->command.find("MASK") != std::string::npos){
    this->type = BRANCH;
    if (this->command == "GETMASK" || this->command == "SETMASK") {
      this->check_field_length(this->raw, this->field_length,1);
      sscanf(this->fields[1].c_str(), "%zu", &(this->mask_addr));
    } else if (this->command.find("UNMASK") != std::string::npos){
      this->check_field_length(this->raw, this->field_length,0);
      this->command.erase(this->command.length() - 1);
    } else {
      throw InvalidInstrException(this->raw, instrTypeNames[this->type]); 
    }
  }
	
  else if (this->command.find(":") != std::string::npos){
    this->type = SUB;
  }

  // Arithmetic instr
  else if (arithInstructionSet.count(this->command)){
    this->type = ARITHMETIC;
    if (this->fields.size() == 1) {
      this->check_field_length(this->raw, this->field_length,0);
    }
    //Decode this to be precise (>4 ops not allowed)
    if (this->fields.size() == 4) {
      sscanf(this->fields[3].c_str(), "%zu", &(this->arith_opC));
      sscanf(this->fields[2].c_str(), "%zu", &(this->arith_opB));
      sscanf(this->fields[1].c_str(), "%zu", &(this->arith_opA));
    } else if (this->fields.size() == 3){
      sscanf(this->fields[2].c_str(), "%zu", &(this->arith_opB));
      sscanf(this->fields[1].c_str(), "%zu", &(this->arith_opA));
    } else if (this->fields.size() == 2){
      sscanf(this->fields[1].c_str(), "%zu", &(this->arith_opA));
    } else if (this->fields.size() == 1){
      this->arith_opC = -1;
    } else  {
      this->dump();
      throw InvalidInstrException(this->raw, instrTypeNames[this->type]);
    }
  }
  else if (this->command == "EOF"){
    //DO NOTHING
    ;
  }
  else if (this->command == "REV"){
    this->type = REV;
  }
  else {
    this->dump();
    throw InvalidInstrException(this->raw, "NONE/UNSET");
  }
}

Instr::~Instr(){
}

void Instr::dump(){
	std::cout << "------Instr Dump------" << std::endl;
	std::cout << "Instr->Raw: " << raw << std::endl;
	std::cout << "Instr->type: " << instrTypeNames[type] << std::endl;
	std::cout << "Instr->command: " << command << std::endl;
	std::cout << "Start Fields" << std::endl;
	size_t fieldNum = 0;
	for (auto field : fields){
		std::cout << "Field[" << fieldNum << "]: " << field << std::endl;
		fieldNum++;
	}
	std::cout << "End Fields" << std::endl;
}
