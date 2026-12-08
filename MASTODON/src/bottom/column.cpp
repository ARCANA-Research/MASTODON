#include "column.h"
/**
* @brief Constructor of Column that cast a raw binary string to a column
*/
Column::Column(string raw_, int col_size_) {
  this->field.clear();
  if (col_size_ > MAX_COL_SIZE) {
    printf("Column: ERROR: initiating column larger than MAX_COL_SIZE: %zu > %d \n" , col_size, MAX_COL_SIZE);
  }
  this->col_size = col_size_;
  this->raw = raw_;
  this->binary = stoul(raw_, 0, 2);
  std::string A;
  std::string B;
  for (auto ch : raw_){
    this->field.push_back(ch);
  }
}

/**
* @brief Constructor of Column that cast an unsigned char word into a binary column
*/
Column::Column(size_t binary_, int col_size_) {
  this->field.clear();
  if (col_size_ > MAX_COL_SIZE) {
    printf("Test:\n" );
    printf("Column: ERROR: initiating column larger than MAX_COL_SIZE\n");
  }
  this->col_size = col_size_;
  this->binary = binary_;

  this->raw = bitset<MAX_COL_SIZE>(binary_).to_string();
  this->raw = this->raw.substr(this->raw.size() - this->col_size, this->col_size); // string conversion
  for (size_t i = 0; i < this->raw.size(); i+=1) {
    if (this->raw[i] == '0'){
      this->field.push_back(0);
    }
    else if (this->raw[i] == '1') {
      this->field.push_back(1);
    }
    else {
      printf("Column: ERROR: Attempting to store non-binary \n");
      exit(-1);
    }
  }
}

/**
* @brief Constructor of Column that cast a vector of binary 0 or 1 integer into a column
*/
Column::Column(vector<int> field_, int col_size_) {
  this->field.clear();
  if (col_size_ > MAX_COL_SIZE) {
    printf("Column: ERROR: initiating column larger than MAX_COL_SIZE\n");
  }
  this->col_size = col_size_;
  this->raw = "";
  for (size_t i = 0; i < field_.size(); i+=1) {
    this->raw.append(to_string(field_[i]));
  }
  this->binary = stoul(this->raw, 0, 2);

  this->field = field_;
}

/**
* @brief write a vector of 0 or 1 integer into the column
*/
void Column::write(vector<int> field_) {
  this->field.clear();
  this->raw = "";
  for (size_t i = 0; i < field_.size(); i+=1) {
    this->raw.append(to_string(field_[i]));
  }
  this->binary = stoul(this->raw, 0, 2);
  this->field = field_;
}

/**
* @brief write a binary string into the column
*/
void Column::write(string raw_) {
  this->field.clear();
  this->raw = raw_;
  this->binary = 0;
  for (size_t i = 0; i < raw_.size(); i+=1) {
    if (raw_[i] == '0'){
      this->field.push_back(0);
    }
    else if (raw_[i] == '1') {
      this->field.push_back(1);
    }
    else {
      printf("Column: ERROR: Attempting to store non-binary \n");
      exit(-1);
    }
  }
}

/**
* @brief write an unsigned char word into the column
*/
void Column::write(size_t binary_) {
  this->field.clear();
  this->binary = binary_;
  this->raw = bitset<MAX_COL_SIZE>(binary_).to_string();
  this->raw = this->raw.substr(this->raw.size() - this->col_size, this->col_size); // string conversion
  for (size_t i = 0; i < this->raw.size(); i+=1) {
    if (this->raw[i] == '0'){
      this->field.push_back(0);
    }
    else if (this->raw[i] == '1') {
      this->field.push_back(1);
    }
    else {
      printf("Column: ERROR: Attempting to store non-binary \n");
      exit(-1);
    }
  }
}

void Column::writeBit(size_t row, uint8_t bit){
  //binary[0] refers to the nth bit; binary[num_row] refers to 0th row
  //binary is a literal representation of the field_vector, which field[0] == MSB binary
  std::cout << "Row: " << row << std::endl;
  this->field[row] = bit; //override the bit_vector
  std::cout << "A: " << row << std::endl;
  size_t bitPos = row;
  std::cout << "B: " << row << std::endl;
  size_t tmp = bit << (col_size-row-1);
  std::cout << "C: " << row << std::endl;
  size_t zeroOff = ~(0x00000001 << (col_size-row-1)); // shift a 1 to the bit pos, then complement
  std::cout << "D: " << row << std::endl;
  this->binary = this->binary & zeroOff; // set row-th bit to 0
  this->binary = this->binary | tmp; // OR with new bit
  this->raw = bitset<MAX_COL_SIZE>(this->binary).to_string();
  this->raw = this->raw.substr(this->raw.size() - this->col_size, this->col_size); // string conversion
}

/**
* @brief write 0s column
*/
void Column::reset() {
  this->write(0);
}

/**
* @brief Binary operator overloading: Boolean OR
*/
Column Column::operator + (Column & obj) {
  Column ret (this->binary | obj.binary, this->col_size);

  return ret;
}

/**
* @brief Binary operator overloading: Boolean AND
*/
Column Column::operator * (Column & obj) {
  Column ret (this->binary & obj.binary, this->col_size);

  return ret;
}

/**
* @brief Binary operator overloading: Boolean NOR
*/
Column Column::operator | (Column & obj) {
  Column ret (~(this->binary | obj.binary), this->col_size);

  return ret;
}

/**
* @brief Binary operator overloading: Boolean NAND
*/
Column Column::operator & (Column & obj) {
  Column ret (~(this->binary & obj.binary), this->col_size);

  return ret;
}

/**
* @brief Uniary operator overloading: Boolean NOT
*/
Column Column::operator ~ () {
  Column ret (~(this->binary), this->col_size);

  return ret;
}

/**
* @brief Binary operator overloading: Boolean XOR
*/
Column Column::operator ^ (Column & obj) {
  Column ret (this->binary ^ obj.binary, this->col_size);

  return ret;
}

/**
* @brief Uniary operator overloading: copy
*/
Column Column::operator = (Column result) {
  this->write(result.binary);
  return *this;
}

/**
* @brief Index operator overloading: return a single bit in a column
*/
int Column::operator [] (size_t idx) {
  return this->field[idx];
}

/**
* @brief Stream operator overloading: print out the column
*/
ostream & operator << (ostream & os, Column const & col) {
  os << col.raw.substr(MAX_COL_SIZE - col.col_size, col.col_size);
  return os;
}

void Column::copy(Column * src)
{
  this->write(src->binary);
};

void Column::maj3(Column * src1, Column * src2) {
  size_t tmp0 = this->binary & src1->binary;
  size_t tmp1 = src1->binary & src2->binary;
  size_t tmp2 = this->binary & src2->binary;

  size_t maj3_res = tmp0 | tmp1 | tmp2;
  this->write(maj3_res);
  src1->write(maj3_res);
  src2->write(maj3_res);
};
