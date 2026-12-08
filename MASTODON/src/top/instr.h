#ifndef Instr_H
#define Instr_H
#include <string>
#include <string.h>
#include <vector>
#include <iostream>
#include <fstream>
#include <sstream>
#include <stdio.h>
#include <map>
#include <set>

#include <algorithm>
#include <unordered_set>
#include <exception>
#include <cctype>

using namespace std;

/// Different type of RACER instr
enum instrType {
              ARITHMETIC, ///< Arithmetic, pipelined operations
              MOVE, ///< Data movement operations
              COMPUTE, ///< Lane activation operations
              BRANCH, ///< Branch operations
              CFLOW, ///< Control flow operations (e.g., FLUSH)
              MPI, ///< Inter-Node interface
              NOP, ///< NOP operation,
              REV, ///< pipelineReversalSwitch
              SUB ///< subroutine name
            };

class Instr
{
public:
  // General Info
  string raw;
  string command;
  vector <string> fields;
  size_t field_length;

  instrType type;

  // arithmetic instr fields
  size_t arith_opA;
  size_t arith_opB;
  size_t arith_opC;

  // COMPUTE fields
  size_t compute_lane_id;
  size_t compute_regfile_id;

  // BRANCH fields
  size_t mask_addr;

  // NOP fields
  size_t delay_cycle;

  // JUMP
  size_t jump_addr;

  // data movement fields
  // MEM_COPY
  size_t mov_src_lane;
  size_t mov_src_regfile_id;
  size_t mov_src_reg_addr;
  size_t mov_des_lane;
  size_t mov_des_regfile_id;
  size_t mov_des_reg_addr;
  size_t mov_src_elem_idx;
  size_t shift_amount;

  // Node interface fields
  size_t network_id;
  Instr (string raw_);
  Instr ();
	~Instr();
	void dump();

  static int var;

private:
  void check_field_length(string raw, size_t field_length, size_t expected_length);
};

#endif
