#ifndef CONTROLLER_CPP
#define CONTROLLER_CPP
#include "controller.h"

class UnhandledStateException : public exception{
private:
  std::string message;
public:
  UnhandledStateException (const std::string& sFetch, const std::string& sDecode)
    : message("Invalid State Combination: Fetcher " + sFetch  
   + " Decoder: " + sDecode)
  {
  }
  const char* what() const throw()
  {
    return message.c_str();
  }
};


/**
* @brief Constructor for the Controller class
*
* This is an independent module with its own tick() function that update every
* clock cycle. This class is stimulated/called by the Node class. The class has
* two main functions: (1) fetch an entry from the binary storage; (2) decode and issue
* micro-ops to the backend
*
* @param control_group_ID_ a unique ID (number) associated with the controller
* @param num_lane_ the number of processing lanes that the controller can send micro-ops to
* @param granularity the operating precision of the node
* @param the number of queue entry in the micro-op queue
* @param map_style_ different types of instr-to-micro-op recipe style (e.g., MAGIC vs. OSCAR)
*/
template <class Back_End, class Decoder_Type>
Controller<Back_End, Decoder_Type>::Controller( size_t control_group_ID_,
                        size_t num_lane_,
                        size_t granularity_,
                        size_t playback_buffer_size_, 
                        size_t max_num_regfile_per_lane_,
                        size_t num_thread_,
                        PUMtech map_style_)
{
  this->control_group_ID = control_group_ID_;
  this->PC = 0;
  this->loop_eval_count = 0;
  this->stamp_name = "";
  this->return_PC = 0;
  this->num_lane = num_lane_;
  this->show = false;
  this->record = false;
  this->outer_most_loop_addr = 0;
  this->num_thread = num_thread_;

  for (size_t t = 0; t < this->num_thread; t+=1) {
      this->thread_list.push_back(new Decoder_Type(t, num_lane_, playback_buffer_size_, max_num_regfile_per_lane_, map_style_, granularity_));
  }
  this->decoder = thread_list[0];

  this->active_thread_ID = 0;

  this->fetcher = new Fetcher();
};

/**
* @brief Connect a controller to a Binary_Storage object for fetching
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::connect_binary_storage(Binary_Storage* binary_storage)
{
  this->connected_bin = binary_storage;
  this->fetcher->connect_binary_storage(binary_storage);
};

/**
* @brief Connect a controller to different processing lanes
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::connect_lanes(vector <Back_End *> lanes_) {
  this->lanes = lanes_;
  for (size_t t = 0; t < this->num_thread; t+=1) {
    this->thread_list[t]->connect_lanes(lanes_);
  }

};

/**
* @brief Connect a controller to the data moving engine
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::connect_mover(Data_Mover<Back_End> * mover_) {
  this->mover = mover_;
  this->decoder->mover = mover_;
};

/**
* @brief Connect a controller to the mpi server
*/
#if SST_ENABLED
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::connect_mpi_service(MPI_Server * mpi_server_) {
  this->mpi_server = mpi_server_;
  this->decoder->mpi_server = mpi_server_;
};
#endif
/**
* @brief Set the show flag used to printout to terminal
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::show_log(bool show_) {
  this->show = show_;
}

/**
* @brief Set the record flag used to record in an XML file
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::record_log(bool record_) {
  this->record = record_;
}

/**
* @brief Create xml node to use for record and to send to all child nodes
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::set_log_node(pugi::xml_node parent_node_) {
  this->parent_node = parent_node_;
  this->this_node = this->parent_node.append_child(("Controller_" + to_string(this->control_group_ID)).c_str());
}

/**
* @brief Write message to xml node
*/
template <class Back_End, class Decoder_Type>
void Controller<Back_End, Decoder_Type>::write_to_node(string key, string value) {
  if (this->record == true) {
    this->this_node.append_child(key.c_str()).text() = value.c_str();
  }
}

/**
* @brief Check if any of the processing lanes are being stalled
*
* If one or more lanes are stalled, then stall the entire node. This function is called
* every cycle, and assume that there is no stall to begin with, then check each lane for
* system_stall signal correction
*/
template <class Back_End, class Decoder_Type>
bool Controller<Back_End, Decoder_Type>::check_stall() {
  return this->decoder->check_stall();
}

template <class Back_End, class Decoder_Type>
bool Controller<Back_End, Decoder_Type>::is_backend_active() {
  for (size_t i = 0; i < this->num_lane; i+=1) {
    bool laneActive = this->lanes[i]->is_active();;
    if (this->lanes[i]->is_active()) {
        return true;
    }
  }
  return false;
}

template <class Back_End, class Decoder_Type>
float Controller<Back_End, Decoder_Type>::report_activity_factor() {
  float total = 0.0;
  for (size_t i = 0; i < this->num_lane; i+=1) {
    total += this->lanes[i]->report_activity_factor();
  }
  return total / (float) this->num_lane;
}

template <class Back_End, class Decoder_Type>
size_t Controller<Back_End, Decoder_Type>::report_loop_eval_count() {
  size_t decoder_loop_eval_count = 0;
  for (unsigned int i = 0; i < this->thread_list.size(); i+=1) {
    decoder_loop_eval_count += thread_list[i]->loop_eval_count;
  }
  return this->loop_eval_count + decoder_loop_eval_count;
}


template <class Back_End, class Decoder_Type>
bool Controller<Back_End, Decoder_Type>::fetch_torus_evaluation(int lane, int regfile) 
{
  bool ret = true;

  Column * T_reg = this->lanes[lane]->fetch_torus_register(regfile);
  for (int i = 0; i < T_reg->field.size(); i+=1) {
    ret &= (T_reg->field[i] == 1);
  }
  this->loop_eval_count += 1;
  return ret;
}


/**
* @brief Advance the state of the controller by one cycle
*
* In each cycle, the controller does the following sequentially: (1) check for
* stall; (2) if the system is not stalled, then advance the fetcher and decdoer;
(3) manage the fetcher states; (4) manage the decoder states.
* The fetcher management is as follow: if the fetch is idle, then fetch a new instruction.
* Otherwise, if the fetcher has an instruction ready to be decode, then check the decoder.
* If the decoder is busy decoding something else, just wait. If the decoder is idle, then
* send the fetched entry to be decoded.
* The decoder management is as follow: If the decoder just output a new micro-op, issue it to the
* correct lanes. The decoder also tells the controller which lanes should be active.
*/
template <class Back_End, class Decoder_Type>
int Controller<Back_End, Decoder_Type>::tick()
{
  if (this->check_stall()){this->stallCycles++;}

  this->stamp_name = "";
  this->mover->tick(); // system stall due to harzard does not affect mover, since MOVE and MOVE_DONE protects movement

  // decoders do their own stall checking, all decoders should be tick(), including ones that are running in background (playback)
  // This is the replacement for ticking each decoder individually. 
  for (size_t t = 0; t < this->num_thread; t+=1) {
    this->thread_list[t]->tick();
  }
  
  // System will stall to prevent a new instruction from crashing (using the micro-op queues) into a previous instruction
  // Stall only happen because of WAR hazzard, and is usually small, so no context switch needed
  if (!this->check_stall()) {
    this->fetcher->tick();
    // ===================================== Manage Fetcher's states =====================================
    // If fetcher is ready to fetch new instruction (i.e., it has sucessfully fetched an instruction)
    if (this->fetcher->state == FETCHER_READY) {
      this->fetcher->fetch_attempt(this->PC);

      this->write_to_node("Fetch", to_string(this->PC).c_str());
      if (this->show) {cout << "Controller: fetching: PC = " << to_string(this->PC) << endl;}
    else if (this->interupt_request_queue.size() != 0) {
    	if (this->decoder->state == DECODER_READY) {
    		this->decoder->get_instruction(this->interupt_request_queue.front().raw, 0); // send instruction to decoder
    		this->interupt_request_queue.pop();
    	}
    }

    }
    // Else if fetcher is waiting to issue current instruction to decoder and this is not the last instruction (i.e., EOF)
    else if ((   this->fetcher->state == FETCHER_FETCHED 
              || this->fetcher->state == FETCHER_WAIT_DECODER))
    {
      // Can the fetcher send the instruction to decoder?
      if ((this->decoder->state == DECODER_READY) && (this->fetcher->state != FETCHER_DONE)) {
        this->decoder->get_instruction((string)(this->fetcher->fetched_entry.data), this->PC); // send instruction to decoder
        if ((string)this->fetcher->fetched_entry.data == "EOF"){
          std::cout << "FETCHER DONE" << std::endl;
          this->fetcher->state = FETCHER_DONE;
        } else {
          this->fetcher->state = FETCHER_READY; // sucessfully sent, ready to fetch a new instruction
        }

        // controller need to self-decode for jump instructions
        Instr * instr = new Instr((string)(this->fetcher->fetched_entry.data));
        if (instr->command == "JUMP") {
          this->return_PC = this->PC + 1;
          this->PC = instr->jump_addr;
        } else if (instr->command == "JUMP_COND") {
          // Evaluate torus register
          bool loop = false;
          for (int i = 0; i < this->decoder->active_regfiles.size(); i+=1) {
            for (int j = 0; j < this->decoder->active_regfiles[i].size(); j+=1) {
              loop |= !(this->fetch_torus_evaluation(i, this->decoder->active_regfiles[i][j]));
            }
          }
          if (loop) {
            this->decoder->disable_buffer(true); // previous instructions already loaded
            this->PC = instr->jump_addr;
            if (this->outer_most_loop_addr == 0) {
            	this->outer_most_loop_addr = instr->jump_addr;
            }
          } else {
            if (this->outer_most_loop_addr == instr->jump_addr) {
            	this->decoder->disable_buffer(false); // resume buffer loading once the outer most loop exit
            	this->outer_most_loop_addr = 0;
            }
            this->PC++;
          }
        } else if (instr->command == "RETURN") {
          this->PC = this->return_PC;
        } else {
          this->PC++;
        }

        if (this->show) {cout << "Controller: decoding: " << (string) this->fetcher->fetched_entry.data << endl;}

        string fetched_string = this->fetcher->fetched_entry.data;
        this->write_to_node("Decode", fetched_string.erase(fetched_string.length() - 1));
      } else if ((this->decoder->state == DECODER_CONSTRUCT || this->decoder->state == DECODER_FLUSH) && (this->fetcher->state != FETCHER_DONE)){
        this->fetcher->state = FETCHER_WAIT_DECODER; // Fetcher stalled waiting to send entry to decoder
      } else if (this->fetcher->state == FETCHER_FETCHED && this->decoder->state == DECODER_WAIT4MOVE)
      {
        ;
      } 
      else if (this->fetcher->state == FETCHER_FETCHED && this->decoder->state == DECODER_LFLUSH)
      {
        this->fetcher->state = FETCHER_WAIT_DECODER;
        ; 
      } 
      else if (this->fetcher->state == FETCHER_WAIT_DECODER && this->decoder->state == DECODER_LFLUSH)
      {
        ; //loop and wait for decoder
      } 
      else if (this->fetcher->state == FETCHER_WAIT_DECODER && this->decoder->state == DECODER_PLAYBACK)
      {
      } 
      else if (this->fetcher->state == FETCHER_WAIT_DECODER && this->decoder->state == DECODER_PREP)
      {
      } 
      else if (this->fetcher->state == FETCHER_WAIT_DECODER && this->decoder->state == DECODER_START)
      {
      } 
      else if (this->fetcher->state == FETCHER_WAIT_DECODER && this->decoder->state == DECODER_EARLY_PLAYBACK_FLUSH)
      {
      } 
      else if (this->fetcher->state == FETCHER_WAIT_DECODER && this->decoder->state == DECODER_PLAYBACK_FLUSH)
      {
      } 
      else if (this->fetcher->state == FETCHER_FETCHED && this->decoder->state == DECODER_PLAYBACK_FLUSH)
      {
      } 
      else if (this->fetcher->state == FETCHER_FETCHED && this->decoder->state == DECODER_PLAYBACK)
      {
      } 
      else if (this->fetcher->state == FETCHER_FETCHED && this->decoder->state == DECODER_PREP)
      {
      } 
      else if (this->fetcher->state == FETCHER_FETCHED && this->decoder->state == DECODER_START)
      {
      } 
      else {
        throw UnhandledStateException(this->fetcher->getState(), this->decoder->getState()); 
      }
    }
    // Else, wait for the decoder to be done
    else if (this->fetcher->state == FETCHER_DONE){
        NULL;
    } else {
      this->fetcher->state = FETCHER_WAIT_DECODER;
    }
    // ===================================== Manage Decoder's states =====================================
    if (this->decoder->state == DECODER_CONSTRUCT) {
      if (this->show) {cout << "Controller: issuing uop: " << this->decoder->show_uop_to_be_issued() << " to backend"<< endl;}
      this->write_to_node("Issue", this->decoder->show_uop_to_be_issued());
      if (this->decoder->is_playback()) {
        this->write_to_node("Idle", "Playback_Useful");
      }
      else {
        this->write_to_node("Issue", this->decoder->show_uop_to_be_issued());
      }
    }
    if (this->decoder->state == DECODER_FLUSH) {
      // only resume all activities when the micro-op queue is empty for RACER microarchitecture
      if (!this->is_backend_active()) {
        this->decoder->state = DECODER_READY;
      }

      if (this->show) {cout << "Controller: Flushing!" << endl;}
      this->write_to_node("Idle", "Flush");
    }

    if (this->decoder->state == DECODER_LFLUSH) {
      if (this->show) {cout << "Controller: Flushing!" << endl;}
      this->write_to_node("Idle", "Flush");
    }

    if (this->decoder->state == DECODER_WAIT4MOVE) {
      if (!this->mover->is_active()) {
        this->mover->erase_src_des();
        this->decoder->state = DECODER_READY;
      }

      if (this->show) {cout << "Controller: Waiting for Mover!" << endl;}
      this->write_to_node("Idle", "Intra-Node");
    }
#if SST_ENABLED
    if (this->decoder->state == DECODER_WAIT4MPI) {
      this->write_to_node("Idle", "Inter-Node");
    }
#endif
  } 
  else if (this->decoder->state == DECODER_PLAYBACK || this->decoder->state == DECODER_PLAYBACK_FLUSH) 
  {
    // This has to be managed last, since this->decoder can change
      // Begin context switch sequence if there is another compute region
      if ((this->fetcher->state == FETCHER_FETCHED 
          || this->fetcher->state == FETCHER_WAIT_DECODER)
          && ((string)(this->fetcher->fetched_entry.data) != "EOF\n"))
      {
        this->active_thread_ID += 1;
        if (this->active_thread_ID == this->num_thread) {
          this->active_thread_ID = 0;
        }
        this->decoder = this->thread_list[this->active_thread_ID];

        if (this->show) {cout << "Controller: Switching context" << endl;};
      }
      this->write_to_node("Idle", "Playback_Useless");
  } else {
    if (this->show) {cout << "Controller: Stalling!" << endl;}
    this->write_to_node("Idle", "Stall");
  }

  if ((this->decoder->state == DECODER_DONE) && (this->fetcher->state == FETCHER_DONE)){
    return 1;
  } else {
    return 0;
  }
}
#endif
