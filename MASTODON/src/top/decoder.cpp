#ifndef DECODER_CPP
#define DECODER_CPP
#include "decoder.h"
/**
* @brief Constructor for Decoder class
*
* This is an independent module with its own tick() function that update every
* clock cycle. This class is stimulated/called by the Controller class. The class has three
* main functions: (1) decode an instr into a stream of micro-op templates; (2) replace the templated
* addresses with real addresses; (3) issue one micro-op per cycle to the back end
*
* @param control_group_ID_ a unique ID (number) associated with the decoder
* @param num_lane_ the number of lanes that the Controller is connected to
* @param map_style_ different types of instr-to-micro-op recipe style (e.g., MAGIC vs. OSCAR)
*
*/

static std::map<decoderState, std::string> decoderStateNames{ 
{DECODER_READY, "READY"},
{DECODER_PREP, "PREP"},
{DECODER_START, "START"},
{DECODER_CONSTRUCT, "CONSTRUCT"},
{DECODER_FLUSH,"FLUSH"},
{DECODER_LFLUSH, "LFLUSH"},
{DECODER_PLAYBACK, "DECODER_PLAYBACK"},
{DECODER_PLAYBACK_FLUSH, "DECODER_PLAYBACK_FLUSH"},
{DECODER_EARLY_PLAYBACK_FLUSH, "DECODER_EARLY_PLAYBACK_FLUSH"},
{DECODER_WAIT4MOVE, "WAIT4MOVE"},
{DECODER_WAIT4MPI, "WAIT4MPI"},
{DECODER_DONE, "DONE"}
};  

class DecoderUnrecognizedException : public exception{
private:
  std::string message;
public:
  DecoderUnrecognizedException (const std::string& instr)
    : message("top.Decoder unable to decode: " + instr + " unrecognized instr"){
  }
  const char* what() const throw()
  {
    return message.c_str();
  }
};


template <class Back_End>
Decoder<Back_End>::Decoder(size_t control_group_ID_,
                 size_t num_lane_,
                 size_t playback_buffer_size_,
                 size_t max_num_regfile_per_lane_,
                 PUMtech map_style_,
                 size_t granularity_) {

  this->control_group_ID = control_group_ID_;
  this->num_lane = num_lane_;
  this->loop_eval_count = 0;
  this->map_style = map_style_;
  this->state = DECODER_READY;
  this->playback_buffer_size = playback_buffer_size_;
  this->max_num_regfile_per_lane = max_num_regfile_per_lane_;

  this->playback = false;
  this->early_playback = false;
  this->playback_PC = 0;
  this->global_PC_offset = 0;

  this->recipe_table = new RecipeTable(map_style_);
  this->show = false;
  this->record = false;
  this->buffer_disabled = false;

  for (size_t i = 0; i < this->num_lane; i+=1) {
    vector <size_t> tmp0, tmp1, tmp2;
    this->active_regfiles.push_back(tmp0);
    this->waiting_regfiles.push_back(tmp1);
    this->backup_early_playback_regfiles.push_back(tmp2);
  }
};

template <class Back_End>
bool Decoder<Back_End>::is_playback() {
  return this->playback;
}

template <class Back_End>
std::string Decoder<Back_End>::getState(){
  return decoderStateNames[this->state];
}

template <class Back_End>
void Decoder<Back_End>::disable_buffer(bool flag) {
  this->buffer_disabled = flag;
}

/**
* @brief Recieve an instruction from the Controller
*
* @param entry the instruction the controller wants to send to the decoder
*
* @return -1 the decoder is busy decoding something else
* @return 0 the instruction is sucessfully recieved by the decoder, decoder enters DECODER_PREP stage
*/
template <class Back_End>
int Decoder<Back_End>::get_instruction(string entry, size_t PC) 
{
  if (this->state != DECODER_READY) {
    if(this->show){printf("Decoder busy, cannot get instruction");}
    return -1;
  }
  this->instr = new Instr(entry);

// Save compute-region ISA into playback buffer in case region requires playback
  if (   this->playback_buffer_size > 0 
      &&(this->instr->type == ARITHMETIC 
      || this->instr->type == BRANCH 
      || this->instr->type == NOP
      || this->instr->type == SUB 
      || this->instr->command == "JUMP_COND"
      || this->instr->command == "COMPUTE_DONE"
      || this->instr->command == "LFLUSH")) 
  {

    if (!(this->buffer_disabled)) {
      // if it is the first instruction in the buffer, record the offset with global binary
      if (this->playback_buffer.empty()) {
        this->global_PC_offset = PC;
      }
      if (this->playback_buffer.size() < (int) this->playback_buffer_size - 2) {
        // Change the jump condition offset accordingly
        if (this->instr->command == "JUMP_COND") {
          this->instr->jump_addr = this->instr->jump_addr - this->global_PC_offset;
        }
        this->playback_buffer.push_back(this->instr);
      }
      // if there is only two entry left in the buffer, initiate early playback
      else if (this->playback_buffer.size() == (int) this->playback_buffer_size - 2) {
        this->playback_buffer.push_back(this->instr);
        this->early_playback = true;

        // Artificially insert a COMPUTE_DONE to break the compute region up
        Instr * artificial_compute_done = new Instr("COMPUTE_DONE\n");
        this->playback_buffer.push_back(artificial_compute_done);
        this->playback_PC = this->playback_buffer_size - 1;
      }
      else {
      	printf("ERROR: Decoder: trying to insert new instruction to a full playback buffer\n");
      	exit(-1);
      }
    }
  }

  if (this->instr->command == "EOF"){
    this->state = DECODER_DONE;
  } else {
    this->state = DECODER_PREP;
  }
  return 0;
};

/**
* @brief Select the correct control flow based on the instr type
*
*/
template <class Back_End>
void Decoder<Back_End>::prepare_ctrl_flow() {

  // if this is a  interupt request command, skip prepartion, just send the command to the des Node
#if SST_ENABLED
  if (this->mpi_server->interupt_request == true) {
  	if (this->instr->command == "JUMP" || this->instr->command == "JUMP_COND") {
  		printf("Error: Decoder: interupt request cannot be JUMP or JUMP_COND \n");
  		exit(-1);
  	}
  	this->prepare_mpi();
  }
#endif
  if (this->instr->type == ARITHMETIC) {
    this->prepare_arithmetic();
  }

  else if (this->instr->type == COMPUTE) {
    this->prepare_compute_config();
  }
  else if (this->instr->type == BRANCH) {
    this->prepare_mask();
  }
  else if (this->instr->type == NOP) {
    this->prepare_nop();
  }
  else if (this->instr->type == CFLOW) {
    this->prepare_cflow();
  }
  else if (this->instr->type == MOVE) {
    // MPI may use MEM_COPY of type MOVE instruction, so need to check
#if SST_ENABLED
    if (this->mpi_server->is_active()) {
      this->prepare_mpi();
    }
    else {
      this->prepare_mover();
    }
#else
   this->prepare_mover();
#endif
  }
#if SST_ENABLED
  else if (this->instr->type == MPI) {
    this->prepare_mpi();
  }
#endif

  else if (this->instr->type == SUB) 
  {
    if (this->playback) {
      this->state = DECODER_PLAYBACK;
    }
    else {
        this->state = DECODER_READY;
    }
  }

  else if (this->instr->type == REV) {
    bool direction;
    switch(std::stoi(this->instr->fields[1])){
      case 0:
        direction = false;
        break;
      case 1:
        direction = true;
        break;
      default: 
        std::cout << "Invalid Pipeline Direction: " << this->instr->fields[1] << std::endl;
        throw DecoderUnrecognizedException(this->instr->raw);
    }
    this->prepareReversal(direction);
  }
  // if instruction not supported
  else{
    throw DecoderUnrecognizedException(this->instr->raw);
  }
};

/**
* @brief Set the show flag used to printout to terminal
*/
template <class Back_End>
void Decoder<Back_End>::show_log(bool show_) {
  this->show = show_;
}

/**
* @brief Set the record flag used to record in an XML file
*/
template <class Back_End>
void Decoder<Back_End>::record_log(bool record_) {
  this->record = record_;
}

/**
* @brief Send instruction to data mover
*/
template <class Back_End>
void Decoder<Back_End>::prepare_mover() {
  if (this->instr->command == "MOVE") {
    this->mover->get_src_des(this->instr->mov_src_lane, this->instr->mov_des_lane);
    this->state = DECODER_READY;
  }
  else if (this->instr->command == "MOVE_DONE") {
    this->state = DECODER_WAIT4MOVE;
  }
  else {
    this->mover->get_instruction(*(this->instr));
    this->state = DECODER_READY;
  }
}

// In theory a flush should have been executed prior to the REVERSAL. 
// If not, we'll error later
template <class Back_End>
void Decoder<Back_End>::prepareReversal(bool direction){
    if (this->show){
    std::cout << "Decoder: preparing Reversal():" << std::endl;
    }
      for (size_t i = 0; i < this->active_regfiles.size(); i+=1) {
          if (!this->active_regfiles[i].empty()) {
            if (this->arith_template_queue.empty()){
              this->issueReverseSignal(i, direction);
            }
          }
      }

    this->state = DECODER_START;
    
}


/**
* @brief Send instruction to SST::Link
*/
#if SST_ENABLED
template <class Back_End>
void Decoder<Back_End>::prepare_mpi() {
  if (this->instr->command == "MPI_SEND") {
    this->mpi_server->start_as_MPI_SEND(this->instr->network_id, this->instr->mov_src_lane, this->instr->mov_des_lane);
    this->state = DECODER_READY;
  }
  else if (this->instr->command == "MPI_SEND_DONE") {
    this->state = DECODER_WAIT4MPI;
    this->mpi_server->last_payload_request_received = true;
  }
  else if (this->instr->command == "MPI_RECV") {
    this->mpi_server->start_as_MPI_RECV(this->instr->network_id);
    this->state = DECODER_WAIT4MPI;
  }
  else if (this->instr->command == "MPI_BARRIER") {
    this->mpi_server->start_as_MPI_BARRIER();
    this->state = DECODER_WAIT4MPI;
  }
  else if (this->instr->command == "MPI_INTRP_REQ") {
  	this->mpi_server->start_as_MPI_INTRP_REQ(this->instr->network_id);
  	this->state = DECODER_READY;
  }
  else if (this->instr->command == "MPI_INTRP_REQ_DONE") {
  	this->state = DECODER_WAIT4MPI;
  	this->mpi_server->last_payload_request_received = true;
  }
  else if (this->instr->command == "MPI_INTRP_SERVE") {
  	this->state = DECODER_WAIT4MPI;
  	this->mpi_server->start_as_MPI_INTRP_SERVE();
  }
  else {
    this->mpi_server->generate_payload(*(this->instr));
    this->state = DECODER_READY;
  }
}
#endif

template <class Back_End>
void Decoder<Back_End>::get_next_regfiles() {
  bool empty = true;
  for (size_t i = 0; i < this->num_lane; i+=1) {
    if (!this->waiting_regfiles[i].empty()) {
      empty = false;
    }
  }

  // no more regfile waiting, playback finish
  if (empty) {
    for (size_t i = 0; i < this->num_lane; i+=1) {
      this->active_regfiles[i].clear();
    } 
    this->playback = false;
  }
  // if there are more waiting, empty current ones first, then get new sets of regfiles
  else {
    for (size_t i = 0; i < this->num_lane; i+=1) {
      this->active_regfiles[i].clear();
      // if there are lanes waiting to be activated, get their regfiles one by one until max active regfiles is full for a lane
      while (    (!this->waiting_regfiles[i].empty()) 
              && (this->active_regfiles[i].size() < this->max_num_regfile_per_lane)) 
      {
        this->active_regfiles[i].push_back(this->waiting_regfiles[i][0]);
        this->waiting_regfiles[i].erase(this->waiting_regfiles[i].begin());
        
      }
    }
    this->playback = true;
  }
}


/**
* @brief Activate the correct lane or a group of lanes
*/
template <class Back_End>
void Decoder<Back_End>::prepare_compute_config() {
  if (this->instr->command == "COMPUTE") {
    int lane_addr = (int) this->instr->compute_lane_id;
    size_t regfile_addr = this->instr->compute_regfile_id;


    this->backup_early_playback_regfiles[lane_addr].push_back(regfile_addr);

    // if the targeted lane is already full, need to wait, and playback is needed
    if (this->active_regfiles[lane_addr].size() == (int) this->max_num_regfile_per_lane) {
      if (this->playback_buffer_size == 0) {
        printf("ERROR: Decoder: playback feature is not allowed for buffer size 0 \n");
        exit(-1);
      }
      this->waiting_regfiles[lane_addr].push_back(regfile_addr);
    }

    // if there is space, put it in the active queue
    else {
      this->active_regfiles[lane_addr].push_back(regfile_addr);
    }
    this->state = DECODER_READY;
  }


  else if (this->instr->command == "COMPUTE_ALL") {
    size_t regfile_addr = this->instr->compute_regfile_id;
    for (size_t i = 0; i < this->num_lane; i+=1) {
      this->backup_early_playback_regfiles[i].push_back(regfile_addr);
      // if the targeted lane is already full, need to wait, and playback is needed
      if (this->active_regfiles[i].size() == this->max_num_regfile_per_lane) {
        if (this->playback_buffer_size == 0) {
          printf("ERROR: Decoder: playback feature is not allowed for buffer size 0 \n");
          exit(-1);
        }
        this->waiting_regfiles[i].push_back(regfile_addr);
      }
      // if there is space, put it in the active queue
      else {
        this->active_regfiles[i].push_back(regfile_addr);
      }
    }
    this->state = DECODER_READY;
  }
  else if (this->instr->command == "COMPUTE_DONE") {
    this->get_next_regfiles();
    this->playback_PC = 0;
    
    if (this->playback) {
      this->state = DECODER_PLAYBACK_FLUSH;
    }
    else {
      this->playback_buffer.clear();
      this->state = DECODER_READY;
      
      // restore the regfile queue if it was an early playback session
      if (early_playback) {
        this->early_playback = false;
        this->state = DECODER_EARLY_PLAYBACK_FLUSH;

        for (size_t i = 0; i < this->num_lane; i+= 1) {
          for (size_t j = 0; j < this->backup_early_playback_regfiles[i].size(); j+= 1) {
            size_t regfile_addr = this->backup_early_playback_regfiles[i][j];

            if (j < this->max_num_regfile_per_lane) {
              this->active_regfiles[i].push_back(regfile_addr);
            }
            else {
              this->waiting_regfiles[i].push_back(regfile_addr);
            }
          }
        }
      }
      else {
        for (size_t i = 0; i < this->num_lane; i+= 1) {
            this->backup_early_playback_regfiles[i].clear();
        }
      }
      
    }
  }
};

/**
* @brief Recieve the templated micro-op recipe of the instr from Recipe_Table
*/
template <class Back_End>
void Decoder<Back_End>::prepare_arithmetic() 
{
    // Get uOp template
    this->arith_template_queue = this->recipe_table->get_recipe(this->instr->command);
    this->state = DECODER_START;
};

/**
* @brief Notify the Controller that there is a control flow instruction  that
* change the behavior of the Node, so that the controller can handle it
*/

template <class Back_End>
void Decoder<Back_End>::prepare_cflow() {
  if (this->instr->command == "FLUSH") {
    this->state = DECODER_FLUSH;
  }
  else if (this->instr->command == "LFLUSH") {
    this->state = DECODER_LFLUSH;
  }
  else {
    if (this->playback) {
      this->state = DECODER_PLAYBACK; // JUMP_COND
    }
    else {
      this->state = DECODER_READY;
    }
  }
}


/**
* @brief Advance the state of the decoder by updating the decoder's FSM
*/
template <class Back_End>
void Decoder<Back_End>::tick() {
  bool track = false;

  if (this->check_stall()){this->stallCycles++;}

  if (!this->check_stall()) {
    switch (this->state) {
      case DECODER_READY: {
        if(this->show){cout << "Decoder: Ready" << endl;}
        this->state = DECODER_READY; // Only the controller can break this loop
        break;
      }

      case DECODER_PREP: {
        if(this->show){cout << "Decoder: Preparing: " << this->instr->raw << endl;}
        this->prepare_ctrl_flow();
        break;
      }

      case DECODER_START: { 
        if(this->show){cout << "Decoder: Constructing" << endl;}
        if(this->show){
          std::cout << "Decoder.tick.start.translate()" << std::endl;
        }
        this->translate();
        std::cout << "Decoder.translate()" << std::endl;
        break;
      }

      case DECODER_CONSTRUCT: {
        if(this->show){cout << "Decoder: Constructing" << endl;}

        if ( this->curIssueLane == 0)
        {
          this->translate();
          break;
        } 
        else 
        {
          break;
        }
      }

      case DECODER_FLUSH: {
        this->state = DECODER_FLUSH; // Only the controller can break this loop
        this->flushCycles++;
        break;
      }

      case DECODER_PLAYBACK: {
        if(this->show){cout << "Decoder: Getting instr from playback buffer" << endl;}

        // Safety check
        if ((int) this->playback_PC >= this->playback_buffer.size()) {
          cout << this->playback_buffer.size() << endl;
          cout << this->playback_PC << endl;
          cout << this->playback_buffer[this->playback_buffer.size() - 1]->raw << endl;
          printf("ERROR: Decoder: playback PC pointing to non-existing entry\n");
          exit(-1);
        }

        this->instr = this->playback_buffer[this->playback_PC];

        // Safety check
        if (!(this->instr->type == ARITHMETIC 
            || this->instr->type == BRANCH 
            || this->instr->type == NOP
            || this->instr->type == SUB 
            || this->instr->command == "JUMP_COND"
            || this->instr->command == "COMPUTE_DONE"
            || this->instr->command == "LFLUSH")) {
          printf("ERROR: Decoder: playback entry contains illegal instruction\n");
          cout << this->instr->raw <<endl;
          exit(-1);
        }

        if (this->instr->command == "JUMP_COND") {
          // Evaluate torus register
          bool loop = false;
          for (int i = 0; i < this->active_regfiles.size(); i+=1) {
            for (int j = 0; j < this->active_regfiles[i].size(); j+=1) 
            {
              loop |= !(this->fetch_torus_evaluation(i, (int) this->active_regfiles[i][j]));
              this->loop_eval_count += 1;
            }
          }
          if (loop) {
            this->playback_PC = this->instr->jump_addr;
          }
          else {
            this->playback_PC++;
          }
        }
        else {
          this->playback_PC++;
        }

        this->state = DECODER_PREP;
        break;
      }
      case DECODER_LFLUSH: {
        if(this->show){cout << "Decoder: Local Flushing" << endl;}
        this->flushCycles++;
        if (!this->is_connected_backend_active()) {
          if (this->playback) {
            this->state = DECODER_PLAYBACK;
          }
          else {
            this->state = DECODER_READY;
          }
        }
        else {
          this->state = DECODER_LFLUSH;
        }
        break;
      }
      case DECODER_PLAYBACK_FLUSH: {
        this->flushCycles++;
        if(this->show){cout << "Decoder: Flushing prior to playback" << endl;}
        if (!this->is_connected_backend_active()) {
          this->state = DECODER_PLAYBACK;
        }
        else {
          this->state = DECODER_PLAYBACK_FLUSH;
        }
        break;
      }
      
      case DECODER_EARLY_PLAYBACK_FLUSH: {
        this->flushCycles++;
        if(this->show){cout << "Decoder: Early Flushing prior to playback" << endl;}
        if (!this->is_connected_backend_active()) {
          this->state = DECODER_READY;
        }
        else {
          this->state = DECODER_EARLY_PLAYBACK_FLUSH;
        }
        break;
      }

      case DECODER_WAIT4MOVE: {
        this->state = DECODER_WAIT4MOVE; // Only the controller can break this loop
        break;
      }
      case DECODER_WAIT4MPI: {
        this->state = DECODER_WAIT4MPI; // Only the Node wrapper can break this loop
        break;
      }
      case DECODER_DONE: {
        break;
      }
    }
    // Issue micro-op to all activated lanes in the compute region
    if (this->state == DECODER_CONSTRUCT) {
      track = this->show;
      
      this->numUopIssuedDuringCycle = 0;
      if (this->curIssueLane > this->active_regfiles.size()){
        this->curIssueLane = 0;
      }
      for (uint32_t i = this->curIssueLane; i < this->active_regfiles.size(); i+=1) 
      {
        if (!this->active_regfiles[i].empty()) 
        {
          if(track)
          {
            std::cout << (this->arith_template_queue.empty() ? "Default: issue digital" : "Digi-Dispatch") << std::endl;
          }
          this->issue_to_backend(i);

          this->curIssueLane = i + 1;
          this->numUopIssuedDuringCycle++; // Issued a uop -> incr counter
        }

        if (i+1 >= this->active_regfiles.size())
        {
          this->curIssueLane= 0;
          break;
        }
        // Add a clause if there are no remaining active regfiles 
        bool skip = true;
        // loop through the remaining lanes. If no remaining lane has something to issue, reset and go next
        for (size_t remainingLanes = i + 1; remainingLanes < this->active_regfiles.size(); remainingLanes++){
          if (this->active_regfiles[remainingLanes].size() > 0){
            skip = false;
          }  
        }
        if (skip){
          this->curIssueLane=0;
          break;
        }

        if (this->numUopIssuedDuringCycle >= this->issueWidth)
        {
          break; // can not issue any more uops this cycle
        }
      }
    }
  }
}
#endif
