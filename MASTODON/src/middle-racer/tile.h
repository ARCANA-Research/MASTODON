#ifndef TILE_H
#define TILE_H
#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include "pugixml.hpp"
#include "../bottom/column.h"
#include "racer_uop.h"
using namespace std;

class Tile
{
public:
  // General Info
  size_t num_col;
  size_t num_imm;
  size_t num_mask;
  size_t num_row;
  size_t tile_id;

  Tile(size_t tile_id, size_t num_mask_, size_t num_imm_, size_t num_col_, size_t num_row_, Column * left_buffer_, Column * right_buffer_);

  Column * select_column(string column_name);
  void execute(Racer_Uop uop);
  map <string, size_t> primitive_op_count;
  map <string, size_t> report_primitive_op_count();
  void reset();

  void write_data(vector <string> data);
  void activate_predication(string mask_id);
  void deactivate_predication();
  void display_data();
  bool is_MSB();
  void set_MSB(bool MSBtile_);
  uint8_t getBit(size_t row, size_t col);
  void writeBit(size_t row, size_t col, uint8_t bit);

  bool predicated;
  bool MSB_tile;
  vector <Column> columns;
  vector <Column> immediates;
  vector <Column> masks;
  vector <Column> constants;
  Column * active_mask;
  Column * left_buffer;
  Column * right_buffer;
};
#endif
