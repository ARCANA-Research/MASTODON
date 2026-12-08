#include "node.h"
#include "init.h"
#include "pretty.h"
#include "config.h"

#include <iostream>
#include <vector>
#include <sstream>
#include <cstdlib>


int main(int argc, char const *argv[]) {
  // Usage: mastodon <config> <program> [issue_width]
  // issue_width defaults to the number of lanes in the config
  string config_file, microkernel;
  long issue_width_arg = 0; // 0 = not given
  if (argc == 3 || argc == 4){
    config_file = argv[1];
    microkernel = argv[2];
    std::cout << "Config: " << config_file << std::endl;
    std::cout << "Program: " << microkernel << std::endl;
    if (argc == 4){
      char *end = nullptr;
      issue_width_arg = std::strtol(argv[3], &end, 10);
      if (*argv[3] == '\0' || *end != '\0' || issue_width_arg <= 0){
        std::cerr << "Invalid issue width: " << argv[3] << " (expected a positive integer)" << std::endl;
        return 1;
      }
    }
  } else {
    if (argc == 2){
      std::cout << "No Program to Run Provided" << std::endl;
    } else {
      std::cout << "Wrong number of arguments: received: " << (argc - 1) << " Expected: 2 or 3" << std::endl;
    }
    std::cout << "Usage: " << argv[0] << " <config> <program> [issue_width]" << std::endl;
  }
  // Instantiate a mastodon node
  Node<Cluster, Racer_Decoder> node(0, config_file);
  if (issue_width_arg > 0){
    node.controller->decoder->issueWidth = issue_width_arg;
  }
  std::cout << "Issue Width: " << node.controller->decoder->issueWidth
            << (issue_width_arg > 0 ? " (command line)" : " (default: num_lane)") << std::endl;
  
  // Instantiate runtime variables 
  size_t clk = 0;
  size_t max_idle = stoull(util::general_config_parser("cycle_max_idle", config_file));

  // Turn on display flags
  string show_config = util::general_config_parser("show", config_file);
  cout << show_config << endl;
  node.set_show(true, show_config);
  node.set_record(true, "all");
  
  // Optionally load user-defined data into lanes of the node
  string data_source = util::general_config_parser("data_source", config_file);
  if (data_source != "none") {
    cout << "LoadInFile" << std::endl;
  	util::read_data_from_file(node.lanes, data_source, 2);
  }
  
  // Load binary
  node.load_to_bin(microkernel);

  std::cout << "----------------------SIM START-----------------------\n" << std::endl;


  // Simulation main loop
  while (node.tick()) 
  {
    if (clk % 1000 == 0){cout << std::dec << "============== CYCLE:" << clk << " ==============" << endl;}
    clk ++;
  }
  
  // Perform final report
  util::printCluster(node.lanes[0]);
  std::cout << std::dec << std::endl;

  // FE/BE Cycle stats:
  std::cout << "Front-End Stall Cycles: " << std::endl;
  std::cout << "\tController Stall Cycles: " << node.controller->stallCycles << std::endl;
  std::cout << "\tDecoder Stall Cycles: " << node.controller->decoder->stallCycles << std::endl;
  std::cout << "\tDecoder Flush Cycles: " << node.controller->decoder->flushCycles << std::endl;
  std::cout << "\tDecoder uops Issued: " << node.controller->decoder->uopsIssued << std::endl;
  std::cout << "\tISSUE_WIDTH = " << node.controller->decoder->issueWidth << std::endl;
  std::cout << "Back-End Stall Cycles: " << (clk - node.lanes[0]->numUopsReceived) << std::endl;
  std::cout << "Back-End Instr Received Cycles: " << (node.lanes[0]->numUopsReceived) << std::endl;

  // End stats
  std::cout << "Config: " << config_file << std::endl;
  std::cout << "Program: " << microkernel << std::endl;
  util::report_microkernel_node(&node, clk - max_idle, config_file);

  return 0;
}
