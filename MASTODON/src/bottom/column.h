#ifndef COLUMN_H
#define COLUMN_H
#include <vector>
#include <iostream>
#include <string>
#include <bitset>
#include <stdio.h>
#include <map>
#include <cstdint>

const int MAX_COL_SIZE=4096;

using namespace std;

class Column
{
public:
  // General Info
  size_t col_size;
  string raw;
  vector <int> field;
  size_t binary;

  void write(size_t binary_); // writing in binary with different length is dangerous
  void write(string raw_);
  void write(vector <int> field_);
  void reset();
  Column(string raw, int col_size_);
  Column(vector <int> field, int col_size_);
  Column(size_t binary, int col_size_); // only use internally by operand overloading
  void copy(Column * src);
  void maj3(Column * src1, Column * src2);
  void writeBit(size_t row, uint8_t bit);

  // Operator overloading
  // Boolean OR
  Column operator + (Column & obj);
  // Boolean AND
  Column operator * (Column & obj);
  // Boolean NOR
  Column operator | (Column & obj);
  // Boolean NAND
  Column operator & (Column & obj);
  // Boolean NOT
  Column operator ~ ();
  // Boolean XNOR
  Column operator ^ (Column & obj);

  Column operator = (Column result);

  int operator [] (size_t idx);
  friend ostream & operator << (ostream & os, Column const & col);
  size_t ID;
};
#endif
