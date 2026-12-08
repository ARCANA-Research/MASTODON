#include "racer_decoder.h"

class PipelineReversalException : public exception{
private:
  std::string message;
public:
  PipelineReversalException (size_t lane)
    : message("Lane: " + std::to_string(lane) + " attempted to Reverse an active pipeline!! -> Try adding FLUSH before REV" )
  {
  }
  const char* what() const throw()
  {
    return message.c_str();
  }
};


Racer_Decoder::Racer_Decoder(size_t control_group_ID_,
                 size_t num_lane_,
                 size_t playback_buffer_size_,
                 size_t max_num_regfile_per_lane_,
                 PUMtech map_style_,
                 size_t granularity_) {
  this->control_group_ID = control_group_ID_;
  this->num_lane = num_lane_;
  this->issueWidth = num_lane_; // default: one uop per lane per cycle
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


/**
* @brief Create a sequence of micro-ops that will copy the bitmask stored in the
* shared torus buffer between the LSB and MSB tile into a column whose address is specified by the user.
*
* The sequence also propagate the mask from LSB to MSB so that all following instructions are predicated
*/
void Racer_Decoder::prepare_mask() {
  deque <string> tmp;
  if(this->instr->command == "GETMASK") {
    string mask_addr = to_string(this->instr->mask_addr);
    tmp.push_back("LOCK");
    tmp.push_back("BUF R r" + mask_addr);
    tmp.push_back("FILTER 0");
    tmp.push_back("BUF c0 R");
    tmp.push_back("UNFILTER");
    tmp.push_back("BUF r" + mask_addr + " L");
    tmp.push_back("RELEASE");
  }
  else if (this->instr->command == "SETMASK") {
    string mask_addr = to_string(this->instr->mask_addr);
    tmp.push_back("LOCK");
    tmp.push_back("NOP");
    tmp.push_back("FILTER 0");
    tmp.push_back("BUF r" + mask_addr + " R");
    tmp.push_back("UNFILTER");
    tmp.push_back("BUF R r" + mask_addr);
    tmp.push_back("BUF r" + mask_addr + " L");
    tmp.push_back("FILTER 0");
    tmp.push_back("BUF c0 R");
    tmp.push_back("UNFILTER");
    tmp.push_back("MASK r" + mask_addr);
    tmp.push_back("NOP");
    tmp.push_back("RELEASE");
  }
  else {
    tmp.push_back("UNMASK");
  }
  this->arith_template_queue = tmp;
  this->state = DECODER_START;
}

void Racer_Decoder::issue_to_backend(size_t lane_idx) {
	this->lanes[lane_idx]->receive(this->active_regfiles[lane_idx], this->uop_to_be_issued);
  this->uopsIssued++;
}


void Racer_Decoder::issueReverseSignal(size_t lane_idx, bool direction){
  if (this->show){
    std::cout << "Racer Decoder: Digital Reverse Pipelines" << std::endl;
    std::cout << "Lane: " << lane_idx << " | uOp_Q.isActive(): " << this->lanes[lane_idx]->is_active() << std::endl;
  }
  if (!this->lanes[lane_idx]->is_active()){
    this->lanes[lane_idx]->uop_queue->setPipelineDirection(direction);
  } else {
    throw PipelineReversalException(lane_idx);
  }
}

/**
* @brief Create a sequence of micro-ops that will make the LSB tile execute NOP
* for a number of cycle specified by the programmer
*/
void Racer_Decoder::prepare_nop() {
  deque <string> tmp;
  tmp.push_back("FILTER 0");
  for (size_t i = 0; i < this->instr->delay_cycle; i++) {
    tmp.push_back("NOP");
  }
  tmp.push_back("UNFILTER");
  this->arith_template_queue = tmp;
  this->state = DECODER_START;
}

void Racer_Decoder::connect_lanes(vector <Cluster*> lanes_) {
  this->lanes = lanes_;
}

bool Racer_Decoder::check_stall() {
  bool stall = false;
  for (size_t i = 0; i < this->active_regfiles.size(); i+=1) {
    if (!this->active_regfiles[i].empty()) {
      stall |= this->lanes[i]->uop_queue->system_stall;
    }
  }
  return stall;
}

bool Racer_Decoder::is_connected_backend_active() {
  bool active = false;
  for (size_t i = 0; i < this->active_regfiles.size(); i+=1) {
    if (!this->active_regfiles[i].empty()) {
      active |= this->lanes[i]->uop_queue->is_active();
    }
  }
  return active;
}

string Racer_Decoder::show_uop_to_be_issued() {
  return this->uop_to_be_issued.raw;
}

/**
* @brief Replace the templated addresses with real address
*
* The function will also merge RELEASE and LOCK psuedo-micro-op with with the previous/next
* micro-op by specifying the packet_signal
*/

void Racer_Decoder::translate() {
  if (this->arith_template_queue.empty())
  {
    if (this->playback || this->early_playback) {
        this->state = DECODER_PLAYBACK;
    }
    // or signal the frontend that decoder is ready for new instruction
    else {
        this->state = DECODER_READY;
    }
  } else {
    // Preprocessing: check for LOCK merging -----------------------------------

    this->state = DECODER_CONSTRUCT;
    string temp = this->arith_template_queue.front();
    this->arith_template_queue.pop_front();
    std::string packetSignal= "";


    // If template uop is LOCK, don't actually send it to backend
    // set the packet_signal of the next instruction accordingly
    if (temp == "LOCK") {
      temp = this->arith_template_queue.front();
      this->arith_template_queue.pop_front();
      packetSignal = "LOCK";
    }

    //Constructor to parse/replace registers
    // This is equivalent to converting from a general Instr to a RACER-specific instr
    Racer_Uop uop = Racer_Uop(temp, this->instr->arith_opA, this->instr->arith_opB, this->instr->arith_opC, packetSignal, this->lanes[0]->uop_queue->getStartTile(), this->lanes[0]->uop_queue->getEndTile());

    // Postprocessing: Check if STALL and RELEASE should be add to the micro-op

    // set stall signal so the next arithmetic instruction has to slow down
    if (this->arith_template_queue.empty()) {
      uop.stall_signal = "STALL";
    }
    else {
      // If this is the final uop in the packet, set the packet_signal to release
      if (this->arith_template_queue.front() == "RELEASE"){
         // pop the sudo micro-op RELEASE out for merge, and check if it is empty for stall again
        this->arith_template_queue.pop_front();
        uop.packet_signal = "RELEASE";
        if (this->arith_template_queue.empty()) {
          uop.stall_signal = "STALL";
        }
      }
    }

    // optimization: PREDICATE type micro-op don't really need stall since no WAR hazard possible
    // so set back to None
    if (uop.type == PREDICATE) {
      uop.stall_signal = "";
    }
    this->uop_to_be_issued = uop;
  }
}

bool Racer_Decoder::fetch_torus_evaluation(int lane, int regfile) {
  bool ret = true;
  size_t granularity = this->lanes[lane]->granularity;
  Column * T_reg = this->lanes[lane]->pipelines[regfile]->buffers[granularity - 1];
  for (int i = 0; i < T_reg->field.size(); i+=1) {
    ret &= (T_reg->field[i] == 1);
  }
  return ret;
}

