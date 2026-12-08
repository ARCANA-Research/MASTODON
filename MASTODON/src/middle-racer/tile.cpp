#include "tile.h"
/**
* @brief Constructor for the Tile class
*
* The constructor casts several Column objects into different things: group of addressable columns
* intermediate columns, constant columns and mask columns. 
*
* @param num_mask_ number of mask columns
* @param num_imm_ number of intermediate columns
* @param num_col_ number of regular columns in a tile
* @param num_row_ number of rows. All columns will have the same number of rows
* @param left_buffer_ pointer to the left buffer, which is also a column. It will be connected by the Bit_Pipeline class
* @param right_buffer_ pointer to the right buffer, which is also a column. It will be connected by the Bit_Pipeline class
*/
Tile::Tile(size_t tile_id_,
           size_t num_mask_,
           size_t num_imm_,
           size_t num_col_,
           size_t num_row_,
           Column * left_buffer_,
           Column * right_buffer_)
{
  this->tile_id = tile_id_;
  this->num_mask = num_mask_;
  this->num_imm = num_imm_;
  this->num_col = num_col_;
  this->num_row = num_row_;
  this->left_buffer = left_buffer_;
  this->right_buffer = right_buffer_;

  this->primitive_op_count.insert({"AND", 0});
  this->primitive_op_count.insert({"NAND", 0});
  this->primitive_op_count.insert({"OR", 0});
  this->primitive_op_count.insert({"NOR", 0});
  this->primitive_op_count.insert({"XOR", 0});
  this->primitive_op_count.insert({"NOT", 0});
  this->primitive_op_count.insert({"COPY", 0});
  this->primitive_op_count.insert({"FA", 0});

  for (size_t i = 0; i < this->num_col; i+=1) {
    Column col (0, this->num_row);
    col.ID = i;
    this->columns.push_back(col);
  }

  for (size_t i = 0; i < this->num_imm; i+=1) {
    Column col (0, this->num_row);
    col.ID = i;
    this->immediates.push_back(col);
  }

  for (size_t i = 0; i < this->num_mask; i+=1) {
    Column col (0, this->num_row);
    col.ID = i;
    this->masks.push_back(col);
  }

  string all_zeros(this->num_row, '0');
  string all_ones(this->num_row, '1');

  this->constants.push_back(Column(all_zeros, this->num_row));
  this->MSB_tile = false;
  this->reset();
}

map <string, size_t> Tile::report_primitive_op_count() 
{
  return this->primitive_op_count;
}

/**
* @return true if this tile is MSB
* @return false if this tile is not MSB
*/
bool Tile::is_MSB() {
  return MSB_tile;
}

/**
* @brief Function called by Bit_Pipeline to set a tile to be MSB for using the torus network
*/
void Tile::set_MSB(bool MSBtile_) {
  this->MSB_tile = MSBtile_;
}


/**
* @brief Reset the tile to all 0
*/
void Tile::reset() {
  for (size_t i = 0; i < this->num_col; i+=1) {
    this->columns[i].reset();
  }
  for (size_t i = 0; i < this->num_imm; i+=1) {
    this->immediates[i].reset();
  }
  for (size_t i = 0; i < this->num_mask; i+=1) {
    this->masks[i].reset();
  }
  deactivate_predication();
}

/**
* @brief Decode a column name
*
* All columns are prefixed by either "r", "i", "m", or "c", corresponding to
* regular, intermediate, mask, or constant columns respectively. This is followed
* by the index of the column (e.g., r32 refers to regular column number 33 ... we start from r0)
*
* The function can also return the L - left buffer or R - right buffer. The T bufer is the
* special buffer shared by LSB and MSB tile.
*
* @return the pointer to the correct column
*/
Column * Tile::select_column(string column_name) {
  char type = column_name[0];

  if (type == 'L') {
    if (MSB_tile == true) {
      return NULL;
    }
    return this->left_buffer;
  }
  else if (type == 'T') { // torus register
    return this->left_buffer;
  }
  else if (type == 'R') {
    return this->right_buffer;
  }

  size_t addr = stoi(column_name.substr(1, column_name.size() - 1));
  if (type == 'r') {
    return &(this->columns[addr]);
  }
  else if (type == 'c') {
    return &(this->constants[addr]);
  }
  else if (type == 'm') {
    return &(this->masks[addr]);
  }
  else if (type == 'i') {
    return &(this->immediates[addr]);
  }
  return NULL;
}

/**
* @brief Execute a micro-op using the correct columns
*
* The predicated execution is internally realized as a MUX in the simulation.
* The tile uses different Boolean operators ~, |, &, ^, *, + to perform the in-memory primitives
*/
void Tile::execute(Racer_Uop uop) {
  if (uop.type == BOOLEAN) {

    Column * colA = select_column(uop.fields[1]);
    Column * colB = select_column(uop.fields[2]);
    Column * colC = select_column(uop.fields[3]);
    
    // For Full-adder primitive
    Column * colCARRY = select_column("R");

    if (colA == NULL || colB == NULL || colC == NULL) {
      return;
    }

    // Execute command
    if (this->predicated) {
      Column * M = this->active_mask;
      Column Mnot = ~(*(M));
      Column not_taken = Mnot * *(colC);
      if (uop.command == "NOR"){
        Column tmp0 = *(colA) | *(colB);
        Column taken = *(M) * tmp0;
        *(colC) = taken + not_taken;

        this->primitive_op_count["NOR"] += 1;
      }
      else if (uop.command == "NAND"){
        Column tmp0 = *(colA) & *(colB);
        Column taken = *(M) * tmp0;
        *(colC) = taken + not_taken;

        this->primitive_op_count["NAND"] += 1;
      }
      else if (uop.command == "OR"){
        Column tmp0 = *(colA) + *(colB);
        Column taken = *(M) * tmp0;
        *(colC) = taken + not_taken;

        this->primitive_op_count["OR"] += 1;
      }
      else if (uop.command == "AND"){
        Column tmp0 = *(colA) * *(colB);
        Column taken = *(M) * tmp0;
        *(colC) = taken + not_taken;

        this->primitive_op_count["AND"] += 1;
      }
      else if (uop.command == "XOR"){
        Column tmp0 = *(colA) ^ *(colB);
        Column taken = *(M) * tmp0;
        *(colC) = taken + not_taken;

        this->primitive_op_count["XOR"] += 1;
      }
      else if (uop.command == "FA") {
      	Column tmp0 = *(colA) ^ *(colB);
      	Column tmp1 = *(colA) * *(colB);
      	Column tmp2 = *(colCARRY) * tmp0;
      	Column tmp3 = tmp0 ^ *(colCARRY); // Sum
      	Column tmp4 = tmp1 + tmp2; // Carry
      	
      	Column taken_sum = *(M) * tmp3;
      	Column taken_carry = *(M) * tmp4;
      	Column not_taken_carry = Mnot * *(colCARRY);
      	
      	*(colC) = taken_sum + not_taken;
      	*(colCARRY) = taken_carry + not_taken_carry;

        this->primitive_op_count["FA"] += 1;
      }
    }
    else 
    { // regular execution
      if (uop.command == "NOR"){
        *(colC) = *(colA) | *(colB);
        this->primitive_op_count["NOR"] += 1;
      }
      else if (uop.command == "NAND"){
        *(colC) = *(colA) & *(colB);
        this->primitive_op_count["NAND"] += 1;
      }
      else if (uop.command == "OR"){
        *(colC) = *(colA) + *(colB);
        this->primitive_op_count["OR"] += 1;
      }
      else if (uop.command == "AND"){
        *(colC) = *(colA) * *(colB);
        this->primitive_op_count["AND"] += 1;
      }
      else if (uop.command == "XOR"){
        *(colC) = *(colA) ^ *(colB);
        this->primitive_op_count["XOR"] += 1;
      }
      else if (uop.command == "FA") {
      	Column tmp0 = *(colA) ^ *(colB);
      	Column tmp1 = *(colA) * *(colB);
      	Column tmp2 = *(colCARRY) * tmp0;
      	*(colC) = tmp0 ^ *(colCARRY);
      	*(colCARRY) = tmp1 + tmp2;
        this->primitive_op_count["FA"] += 1;
      }
    }
  }

  else if (uop.type == TRANSFER) {
    Column * src = select_column(uop.fields[1]);
    Column * des = select_column(uop.fields[2]);

    if (src == NULL || des == NULL) {
      return;
    }

    // Transfer
    if (this->predicated) {
      Column * M = this->active_mask;
      Column Mnot = ~(*(M));
      Column not_taken = Mnot * *(des);
      Column tmp0 = *(src);
      Column taken = *(M) * tmp0;
      *(des) = taken + not_taken;
      this->primitive_op_count["COPY"] += 1;
    }
    else 
    {
      des->copy(src);
    }
  }

  else if (uop.type == PREDICATE) {
    if (uop.command == "UNMASK") {
      this->deactivate_predication();
    }
    else {
      this->activate_predication(uop.fields[1]);
    }
  }
}

/**
* @brief write data to a tile
* @param data is a 2D object, each column in the object is one column in the tile
*/
void Tile::write_data(vector <string> data) {
  if (data.size() != this->num_col) {
    printf("TILE: ERROR: loading data size different from no. column\n");
    exit(-1);
  }

  for (size_t i = 0; i < this->num_col; i+=1) {
    this->columns[i].write(data[i]);
  }
}

/**
* @brief activate predication in the tile
* @param mask_id the address of the column where the bit mask is located
*/
void Tile::activate_predication(string mask_id) {
  this->active_mask = select_column(mask_id);
  this->predicated = true;
}

/**
* @brief deactivate predication in the tile
*/
void Tile::deactivate_predication() {
  this->active_mask = &(this->constants[1]); // just in case
  this->predicated = false;
}

/**
* @brief Display the tile data for debugging
*
* From left to right, it will display regular columns, intermediate columns, mask columns, and the right buffer
*/
void Tile::display_data() 
{
  for (size_t r = 0; r < this->num_row; r+=1) 
  {
    for (size_t c = 0; c < this->num_col; c+=1) 
    {
      cout << this->columns[c].field[r] << " ";
    }

    cout << " | ";

    for (size_t i = 0; i < this->num_imm; i+=1) 
    {
      cout << this->immediates[i].field[r] << " ";
    }

    cout << " | ";

    for (size_t i = 0; i < this->num_mask; i+=1) 
    {
      cout << this->masks[i].field[r] << " ";
    }

    cout << " | ";
    cout << this->right_buffer->field[r] << " ";
    cout << endl;
  }
}

/**
* @brief Get one single bit from the tile
*
* @param row row coordinate of the bit
* @param col col coordinate of the bit
*/
uint8_t Tile::getBit(size_t row, size_t col)
{
  return this->columns[col].field[row];
};

void Tile::writeBit(size_t row, size_t col, uint8_t bit)
{
  this->columns[col].writeBit(row, bit);
};
