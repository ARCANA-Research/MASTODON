#ifndef CLUSTER_H
#define CLUSTER_H
#include "bit_pipeline.h"
#include "uop_queue.h"
#include "../bottom/column.h"
#include "pugixml.hpp"
#include <vector>
#include <sstream>
#include "config.h"
#include <string>
#include <exception>


using namespace std;

class Cluster
{
public:
  size_t granularity;
  size_t num_pipeline;
  size_t num_col;
  size_t num_row;
  size_t num_imm;
  size_t num_mask;
  size_t queue_size;
  size_t read_latency;
  size_t write_latency;
  size_t ID;
  vector < Bit_Pipeline * > pipelines;
  Uop_Queue * uop_queue;
  size_t numUopsReceived = 0; // This is backend stat to track how many cycles that a cluster received an instruction (i.e., made it busy)

  size_t getAddrSpace();

  Cluster(string config_file_addr_, size_t ID_);
	~Cluster();
  void tick();
  void write_data(size_t pipeline_idx, vector <vector <string> > data);
  void display_data(size_t pipeline_idx);
  void show_log(bool show_);
  void toggle_backend(bool disable_signal);
  void record_log(bool record_);
  void set_log_node(pugi::xml_node parent_node_);
  void receive(vector<size_t> active_regfiles, Racer_Uop uOp);
  
  bool is_active();
  float report_activity_factor();

  uint8_t getByte(size_t pipeline_idx, size_t bg, size_t row, size_t col);
  void writeByte(size_t pipeline_idx, size_t bg, size_t row, size_t col, uint8_t data);

  map <string, size_t> report_primitive_op_count();

  // Data movement related
  Column * fetch_torus_register(int pipeline_idx);
  Column * fetch_regular_register(int pipeline_idx, int reg_idx, int bit_pos);


private:
  pugi::xml_node this_node;
  pugi::xml_node parent_node;
  map <string, size_t> primitive_op_count;
};
#endif
