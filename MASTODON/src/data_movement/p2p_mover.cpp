#ifndef P2P_MOVER_CPP
#define P2P_MOVER_CPP
#include "p2p_mover.h"
#include <cassert>


// Declaring these as static initialization-defined. 
// Currently no plan to support heterogenous digital pipelines
static uint32_t rowMask;
static uint32_t byteMask;

template <class Back_End>
P2P_Mover<Back_End>::P2P_Mover(size_t mover_COPY_lat_, size_t mover_SETUP_lat_)
             :Data_Mover<Back_End>(mover_COPY_lat_, mover_SETUP_lat_)
{
  this->busy = false;
  this->show = false;
  this->request_timer = 0;
  this->setup_timer = 0;
  this->mover_COPY_lat = mover_COPY_lat_;
  this->mover_SETUP_lat = mover_SETUP_lat_;
};

template <class Back_End>
void P2P_Mover<Back_End>::get_instruction(Instr entry)
{
  this->requests.push(entry);
  this->busy = true;
};

template <class Back_End>
void P2P_Mover<Back_End>::get_src_des(size_t mov_src_lane_, size_t mov_des_lane_) {
  pair <size_t, size_t> new_pair(mov_src_lane_, mov_des_lane_);
  this->src_des_pairs.push_back(new_pair);
  this->setup_timer += this->mover_SETUP_lat;
};

template <class Back_End>
void P2P_Mover<Back_End>::erase_src_des() {
  vector <pair <size_t, size_t> > empty1;
  swap(this->src_des_pairs, empty1);
};

template <class Back_End>
bool P2P_Mover<Back_End>::is_active()
{
  return this->busy;
};

template <class Back_End>
void P2P_Mover<Back_End>::connect_lanes(vector <Back_End *> lanes_)
{
  this->lanes = lanes_;
  // Mask used to select the bits that correspond to the data rows (mem model)
  switch (this->lanes[0]->pipelines[0]->num_row){
    case 2:
      rowMask = 0x1;
    case 4:
      rowMask = 0x3;
    case 8:
      rowMask = 0x7;
      break;
    case 16:
      rowMask = 0xF;
      break;
    case 32:
      rowMask = 0x1F;
      break;
    case 64:
      rowMask = 0x3f;
      break;
    case 128:
      rowMask = 0x7F;
      break;
    case 256:
      rowMask = 0xFF;
      break;
    case 512:
      rowMask = 0x1FF;
      break;
    case 1024:
      rowMask = 0x3FF;
      break;
    case 2048:
      rowMask = 0x7FF;
      break;
    case 4096:
      rowMask = 0xFFF;
      break;
    default:
      throw std::range_error("Unsupported num_rows for masking: " + std::to_string(this->lanes[0]->pipelines[0]->num_row));
  }
      
  switch (this->lanes[0]->pipelines[0]->granularity){
    case 8:
      byteMask = 0x0;
      break;
    case 16:
      byteMask = 0x1;
      break;
    case 32:
      byteMask = 0x2;
      break;
    case 64:
      byteMask = 0x3;
      break;
  }
      
};

template <class Back_End>
void P2P_Mover<Back_End>::checkAddrSpace(){
  uint32_t src = this->src_des_pairs[0].first;
  uint32_t dst = this->src_des_pairs[0].second;
}

template <class Back_End>
AddrBlock P2P_Mover<Back_End>::calcAddr(uint32_t addr, uint32_t regFileSize, \
  uint32_t numRows, uint32_t numRegs, uint32_t granularity, bool print){
      uint32_t bytePerRow = granularity / 8;
      uint32_t regFile2load, row2load, reg2load, byte2load;
  // Calc the addr:
      regFile2load = addr / regFileSize;
      uint32_t regFileAddr = (addr % regFileSize); // low-order non-regFile bits;
      reg2load = (regFileAddr)  / (numRows * bytePerRow); 
      uint32_t rowAddr = (regFileAddr >> byteMask) & rowMask;
      row2load = rowAddr;
      byte2load = (addr % (bytePerRow));
      if (print){
        std::cout << " \n-------------- START CALC ADDR ---------------" << std::endl;
        std::cout << "rowMask: " << rowMask << std::endl; 
        std::cout << "byteMask: " << byteMask << std::endl;
        std::cout << std::dec;
        std::cout << "NumRows * bytePerRow: " << numRows << " * " << bytePerRow << " = " << (numRows*bytePerRow) << std::endl;
        std::cout << "Address: " << addr << std::endl;
        std::cout << "RegFile: " << regFile2load << std::endl;
        std::cout << "RegFileAddr: " << regFileAddr << std::endl;
        std::cout << "Reg: " << reg2load << std::endl;
        std::cout << "Row: " << row2load << std::endl;
        std::cout << "Byte: " << byte2load << std::endl;
        std::cout << std::hex;
        std::cout << " \n-------------- END CALC ADDR ---------------" << std::endl;
      }
       regFile2load = 1;
      AddrBlock myAddrBlk = AddrBlock(addr, regFileAddr, regFile2load, reg2load, row2load, byte2load);

    return myAddrBlk;
}

template <class Back_End>
void P2P_Mover<Back_End>::service_new_request() {
  this->checkAddrSpace();

  // INTEGRATION NOTICE: Add your micro-arch-specific data movement routine here
  // RACER backend
    Instr request = this->requests.front();
    // loops through all the <pairs> in the activated MOVE region
    for (unsigned int j = 0; j < this->src_des_pairs.size(); j+=1) {
      // Service request
      if (request.command == "MEM_COPY") {
        for (size_t i = 0; i < this->lanes[0]->granularity; i+=1) {
          Column * src = this->lanes[this->src_des_pairs[j].first]->fetch_regular_register(request.mov_src_regfile_id, request.mov_src_reg_addr, i);
          Column * des = this->lanes[this->src_des_pairs[j].second]->fetch_regular_register(request.mov_des_regfile_id, request.mov_des_reg_addr, i);

          des->copy(src);
        }
        this->write_to_node("Lane_Addr", "From lane " + to_string(this->src_des_pairs[j].first) + " to " + to_string(this->src_des_pairs[j].second));
        this->write_to_node("Request", request.raw.substr(0, request.raw.length() - 1));

        this->busy = true;
        this->request_timer = this->mover_COPY_lat;
      }
      else if (request.command == "MEM_COPY_RSHIFT") {
        for (size_t i = 0; i < this->lanes[0]->granularity; i+=1) {
          if (i < request.shift_amount) {
          	continue;
          }
          Column * src = this->lanes[this->src_des_pairs[j].first]->fetch_regular_register(request.mov_src_regfile_id, request.mov_src_reg_addr, i);
          Column * des = this->lanes[this->src_des_pairs[j].second]->fetch_regular_register(request.mov_des_regfile_id, request.mov_des_reg_addr, i - request.shift_amount);
          des->copy(src);
        }
        this->write_to_node("Lane_Addr", "From lane " + to_string(this->src_des_pairs[j].first) + " to " + to_string(this->src_des_pairs[j].second));
        this->write_to_node("Request", request.raw.substr(0, request.raw.length() - 1));

        this->busy = true;
        this->request_timer = this->mover_COPY_lat;
      }
      
      else if (request.command == "MEM_BCAST") {
        for (size_t i = 0; i < this->lanes[0]->granularity; i+=1) {
          Column * src = this->lanes[this->src_des_pairs[j].first]->fetch_regular_register(request.mov_src_regfile_id, request.mov_src_reg_addr, i);
          Column * des = this->lanes[this->src_des_pairs[j].second]->fetch_regular_register(request.mov_des_regfile_id, request.mov_des_reg_addr, i);
          char elem_val = src->raw[request.mov_src_elem_idx];
          string broadcasted_val(this->lanes[0]->num_row, elem_val);
          des->write(broadcasted_val);
        }

        this->write_to_node("Lane_Addr", "From lane " + to_string(this->src_des_pairs[j].first) + " to " + to_string(this->src_des_pairs[j].second));
        this->write_to_node("Request", request.raw.substr(0, request.raw.length() - 1));

        this->busy = true;
        this->request_timer = this->mover_COPY_lat;
      }
      else if(request.command == "LB"){
        // 1) Read the value from the register 
        // 2) Decode what reg to read first
        uint32_t reg = request.mov_src_reg_addr;
        uint32_t srcLane = this->src_des_pairs[j].first;
        uint32_t dstLane = this->src_des_pairs[j].second;
        uint32_t srcRegFile = request.mov_src_regfile_id;
        uint32_t dstRegFile = request.mov_des_regfile_id;
        uint32_t srcReg = request.mov_src_reg_addr;
        uint32_t dstReg = request.mov_des_reg_addr;
        
        uint32_t srcNumRows = this->lanes[srcLane]->num_row;
        uint32_t srcNumRegs = this->lanes[srcLane]->num_col;
        uint32_t srcNumPipelines = this->lanes[dstLane]->num_pipeline;
        assert (srcLane == dstLane);

        // Compute the Addr Space of a Full lane
        // Compute the Size of a regfile
        uint32_t laneSize = this->lanes[srcLane]->getAddrSpace(); 
        uint32_t regFileSize = laneSize/srcNumPipelines;
        uint32_t regFile2load, reg2load, row2load, byte2load;
        uint32_t addr;

        if (this->show){
          std::cout << "laneSize: " << laneSize << std::endl;
          std::cout << "regFileSize: " << laneSize << std::endl;
          std::cout << "srcNumRows: " << srcNumRows << std::endl;
          
          std::cout << "SRC - RegFile: " <<  srcRegFile << std::endl;
          std::cout << "SRC - Register: " <<  srcReg << std::endl;
          std::cout << "DST - RegFile: " << dstRegFile << std::endl;
          std::cout << "DST - Register: " << dstReg  << std::endl;
        }

        for (uint32_t rowItr = 0; rowItr < srcNumRows; rowItr++){
          for (uint32_t byte = 0; byte < (this->lanes[0]->granularity/8); byte+=1){
            // rowItr needed
            // col == srcReg
            // calc addr
            addr = (uint32_t)this->lanes[srcLane]->pipelines[srcRegFile]->getByte(rowItr, srcReg, byte);
            if (this->show){
              std::cout << std::hex << "Byte: " << byte << " | val: " << addr  << std::endl;
            }
            AddrBlock myAddrBlk = calcAddr(addr, regFileSize, srcNumRows, srcNumRegs, this->lanes[0]->granularity, this->show);
            // Read from addr
            uint8_t byteRD = this->lanes[srcLane]->pipelines[myAddrBlk.getRegFile2Load()]->getByte(myAddrBlk.getRow2Load(), myAddrBlk.getReg2Load(), myAddrBlk.getByte2Load());
            if (this->show){
              std::cout << "LoadByte[" << myAddrBlk.getAddr() << "] = " << static_cast<uint32_t>(byteRD) << std::endl;
              std::cout << "Write: Lane(" << dstLane << ").Pipeline(" << dstRegFile << ").writeByte(" << rowItr << ", " << dstReg << ", " << byte << ", " << static_cast<uint32_t>(byteRD) << ")" << std::endl;
              this->lanes[dstLane]->pipelines[dstRegFile]->writeByte(rowItr, dstReg, byte, byteRD);
              std::cout << "write complete" << std::endl;
            }
          }
        }
        this->busy = true;
        // Timing on this is 1 cycle to move from tiles to buffers 
        // +1 cycle to read 1 row for first and last op
        // +1 cycle to write the last row
        // Multiply by 4 to account for 4 reads/4B word (1B addr)
        this->request_timer = (4 * this->lanes[0]->num_row) + 3;
      }

      else {
        cout << "ERROR: MOVER: request type not supported: " << request.raw << endl;
        exit(-1);
      }
    }
    this->requests.pop();
};

template <class Back_End>
void P2P_Mover<Back_End>::tick()
{
  if (this->setup_timer != 0) {
    this->write_to_node("Setup_Timer", to_string(this->setup_timer));
    this->setup_timer -= 1;
  }
  else if (this->busy) {
    // If it is time to service new request
    if (this->request_timer == 0 && !(this->requests.empty())) {
      this->service_new_request();
      if (this->show) {cout << "Intra-Mover: starting new request sequence" << endl;}
    }
    // If it is time to retire the data mover
    else if (this->request_timer == 0 && (this->requests.empty())) {
      if (this->show) {cout << "Intra-Mover: shutdown" << endl;}
      this->busy = false;
      this->setup_timer = 0;
      this->request_timer = 0;
    }
    // Mover is busy with a request
    else {
      this->request_timer -= 1;
      this->write_to_node("Request_Timer", to_string(this->request_timer));
    }
  }

  // if at anytime event timer is less than 0, thats wrong
  if (this->request_timer < 0 || this->setup_timer < 0) {
    cout << "ERROR: Data Mover: event timer is less than 0" << endl;
    exit(-1);
  }
};

#endif
