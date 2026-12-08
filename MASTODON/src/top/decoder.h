#ifndef DECODER_H
#define DECODER_H

#include "sst_enable_flag.h"
#include "instr.h"
#include "../bottom/recipe_table.h"
#include "data_mover.h"

#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <queue>
#include <deque>
#include <vector>
#include "pugixml.hpp"

#include <exception>

#if SST_ENABLED
#include "../sst/mpi_server.h"
using namespace Mastodon;
#endif
using namespace std;

/// Finite State Machine (FSM) of the decoder
enum decoderState {
DECODER_READY, ///< The idle state, changed by the Controller
DECODER_PREP, ///< The preping stage that fetch the micro-op template or activate the correct lane
DECODER_START, ///< Issue the first micro-op to backend, immediately goes to DECODER_CONSTRUCT
DECODER_CONSTRUCT, ///< Issue micro-ops to backend, goes to DECODER_READY after done
DECODER_FLUSH, ///< Enter a sync stage where the decoder wont accept new instruction until the Uop_Queue is flushed
DECODER_LFLUSH,
DECODER_PLAYBACK, ///< Enter playback loop
DECODER_PLAYBACK_FLUSH, ///< Flush the content of uop queue before playback can begin
DECODER_EARLY_PLAYBACK_FLUSH,
DECODER_WAIT4MOVE, ///< Enter wait stage where decoder wait for the data mover to be done reorganizing data inside the Node
DECODER_WAIT4MPI, ///< Enter wait stage where decoder wait for the data mover to be done reorganizing data inside the Node
DECODER_DONE // DECODER given EOF
};



template <class Back_End>
class Decoder
{
public:
  // General Info
  size_t control_group_ID;
  size_t num_lane;
  size_t loop_eval_count;
  PUMtech map_style;
  decoderState state;

  Instr * instr;

  vector <vector <size_t> > active_regfiles; // fixed length
  vector <vector <size_t> > waiting_regfiles;

  vector <vector <size_t> > backup_early_playback_regfiles; // log all regfiles in compute regions in case of early playback

  
  Data_Mover<Back_End> * mover;

#if SST_ENABLED
  MPI_Server * mpi_server;
#endif

  // Member Functions
  Decoder( size_t control_group_ID_,
           size_t num_lane,
           size_t playback_buffer_size_,
           size_t max_num_regfile_per_lane_,
           PUMtech map_style_,
           size_t granularity_);
           
  Decoder(){};

  uint32_t remainingLanesPerUop = -1; // How many lanes need the uop still

  int get_instruction(string entry, size_t PC); // can modify this function to hold a queue of instr instead of 1
  void show_log(bool show_);
  void record_log(bool record_);
  void set_log_node(pugi::xml_node parent_node_);

  bool is_playback();
  void disable_buffer(bool flag);
  void tick();

  RecipeTable * recipe_table;
  // Track which lanes have been issued
  uint32_t curIssueLane = 0;
  uint32_t numUopIssuedDuringCycle = 0;
  // Max uops issued per cycle; defaults to num_lane, overridable from the command line
  uint32_t issueWidth = 0;

  // arithmetic related
  deque <string> arith_template_queue;

  // playback related
  vector <Instr *> playback_buffer;
  size_t playback_buffer_size;
  size_t max_num_regfile_per_lane;
  size_t playback_PC;
  size_t global_PC_offset;
  size_t flushCycles = 0;
  size_t stallCycles = 0;
  size_t notStallCycles = 0; // Cycles we did something
  bool playback;
  bool early_playback;
  bool buffer_disabled;

  // Member functions
  void prepare_ctrl_flow();
  void prepare_arithmetic();
  void prepare_compute_config();
  void prepare_mover();
  void prepare_cflow();
  void prepareReversal(bool direction);

  std::string getState();
#if SST_ENABLED
  void prepare_mpi();
#endif
  bool is_valid(size_t addr);
  string vec2str(vector<string> input);
  
  void get_next_regfiles();
  bool show;
  bool record;
  // Overwrite with microarchitecture-specific backend. General description is as follow:
  // Show case what uop is being issued this cycle
  virtual string show_uop_to_be_issued() = 0;
  // Give the lane pointers to the decoder
  virtual void connect_lanes(vector<Back_End *> lanes) = 0;
  // translate backend related instructions (usually arithmetic or intra-regfile data movement)
  virtual void translate() = 0;
  // fetch the torus register to bring it to the frontend. The torus register is a special register that
  // comparison instructions' results is stored
  virtual bool fetch_torus_evaluation(int lane, int regfile) = 0;
  // check if the active lanes connected to this decoder is stalling (see controller.cpp to see how stalling routine is used)
  virtual bool check_stall() = 0;
  // check if the active lanes connected to this doecder is active. Active means the decoder can still issue new micro-op
  // to the lanes, stalling means no micro-op can be issued. Active lanes can be either active, idle (not active), or stalling (but active)
  virtual bool is_connected_backend_active() = 0;
  // process NOP type instructions
  virtual void prepare_nop() = 0;
  // process predicated intructions
  virtual void prepare_mask() = 0;
  // issue new micro-op to active backends
  virtual void issue_to_backend(size_t lane_idx) = 0;
  virtual void issueReverseSignal(size_t lane_idx, bool direction) = 0;
};

#include "decoder.cpp"
#endif

