#ifndef Node_H
#define Node_H

#include "controller.h"
#include "binary_storage.h"
//INTEGRATION NOTICE: Add your lane class and decoder class here
#include "cluster.h"
#include "racer_decoder.h"

#include "data_mover.h"
#include "serial_mover.h"
#include "ring_mover.h"
#include "p2p_mover.h"
#include "init.h"
#include "config.h"
#include <iostream>
#include <vector>
#include <deque>
#include <sstream>
#include <type_traits>
#include "pugixml.hpp"
#include "stdarg.h"

#define BIN_ENTRY_SIZE 64 // unit is character

using namespace std;

template <class Back_End, class Decoder_Type>
class Node
{
public:
  size_t control_group_ID;
  vector <Back_End *> lanes; // lanes are always accessible for data movement and initialization
  size_t idle_counter;

  Binary_Storage * bin;
  Controller<Back_End, Decoder_Type> * controller;
  Data_Mover<Back_End> * mover;

  // Runtime config Constructor
  Node(size_t control_group_ID_, string config_file_addr);
  int load_to_bin(string binary_file);
  void set_record(bool flag, string fields);
  void set_show(bool flag, string fields);
  void set_log_node(pugi::xml_node node);
  uint64_t tick();

  // Report functions
  float report_activity_factor(size_t num_clock_cycle);
  map <string, size_t> report_primitive_op_count();

  // Controller config
  size_t num_lane;
  PUMtech map_style;
  bool disable_signal;
  
  string config_file_addr;

  // Binary storage config
  size_t total_entries;
  size_t output_latency;
  size_t input_latency;
  bool loading_bin;
  FILE * opened_bin_file;
  char entry_to_store [BIN_ENTRY_SIZE + 1];
  const size_t data_size = sizeof(char) * BIN_ENTRY_SIZE;

  // Lane config
  size_t granularity;
  size_t num_regfile;
  size_t num_col;
  size_t num_row;
  size_t num_imm;
  size_t num_mask;

  // Playback config
  size_t playback_buffer_size;
  size_t max_num_regfile_per_lane;

  // Hyper-threading config
  size_t num_thread;

  // Mover config
  DataMoverType mover_type;
  size_t mover_COPY_lat;
  size_t mover_SETUP_lat;

  // Performance
  float activity_factor;
  map <string, size_t> primitive_op_count;

  void setup(size_t random_bit_pos);
};

#include "node.cpp"
#endif
