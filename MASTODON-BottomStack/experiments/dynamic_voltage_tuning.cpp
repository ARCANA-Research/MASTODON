#include <fstream>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <csignal>
#include <array>
#include <sys/stat.h>
#include <sys/types.h>
#include <omp.h>
#include "../include/array_interface.hpp"
#include "../include/config.h"

using namespace std;

using NestedMapType_LOGIC = map<string, map<string, map<string, map<string, vector<vector<string>>>>>>;
using NestedMapType_WRITE = map<string, map<string, map<string, vector<vector<string>>>>>;
using NestedMapType = tuple<NestedMapType_LOGIC*, NestedMapType_WRITE*, NestedMapType_WRITE*>;

struct BERStats {
  long long total_nors = 0;
  long long correct_input_and_output = 0;
  long long incorrect_input_correct_output = 0;
  long long correct_input_incorrect_output = 0;
  long long both_incorrect = 0;
  array<array<long long, 3>, 4> type_of_nor = {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}}};

  void accumulate(const BERStats& other)
  {
    total_nors += other.total_nors;
    correct_input_and_output += other.correct_input_and_output;
    incorrect_input_correct_output += other.incorrect_input_correct_output;
    correct_input_incorrect_output += other.correct_input_incorrect_output;
    both_incorrect += other.both_incorrect;
    for (size_t r = 0; r < 4; ++r)
    {
      for (size_t c = 0; c < 3; ++c)
      {
        type_of_nor[r][c] += other.type_of_nor[r][c];
      }
    }
  }

  long long correct_outputs() const
  {
    return correct_input_and_output + incorrect_input_correct_output;
  }

  long long incorrect_outputs() const
  {
    return correct_input_incorrect_output + both_incorrect;
  }

  long long incorrect_inputs() const
  {
    return incorrect_input_correct_output + both_incorrect;
  }

  long long total_incorrect() const
  {
    return incorrect_input_correct_output + correct_input_incorrect_output + both_incorrect;
  }
};

// Global flag for signal handling
volatile sig_atomic_t interrupt_flag = 0;

// Signal handler for Ctrl+C
void signal_handler(int signal) {
    interrupt_flag = 1;
}

BERStats calculate_BER(const vector<vector<double>>& old_states, const vector<vector<double>>& new_states, double state_threshold, size_t colA_addr, size_t colB_addr, size_t colC_addr) 
{
  BERStats stats;
  for (size_t r = 0; r < old_states.size(); r++)
  {
    bool input_1_initial_binary, input_2_initial_binary;
    bool input_1_final_binary, input_2_final_binary, output_final_binary;
    int index;
    if (old_states[r][colA_addr] < state_threshold)
      input_1_initial_binary = 0;
    else
      input_1_initial_binary = 1;

    if (old_states[r][colB_addr] < state_threshold)
      input_2_initial_binary = 0;
    else      
      input_2_initial_binary = 1;

    if (new_states[r][colA_addr] < state_threshold)
      input_1_final_binary = 0;
    else
      input_1_final_binary = 1;

    if (new_states[r][colB_addr] < state_threshold)
      input_2_final_binary = 0;
    else      
      input_2_final_binary = 1;

    if (new_states[r][colC_addr] < state_threshold)
      output_final_binary = 0;
    else
      output_final_binary = 1;

    if (input_1_initial_binary == 0 && input_2_initial_binary == 0)
    {
      index = 0;
    }
    else if (input_1_initial_binary == 1 && input_2_initial_binary == 0)
    {
      index = 1;
    }
    else if (input_1_initial_binary == 0 && input_2_initial_binary == 1)
    {
      index = 1;
    }
    else if (input_1_initial_binary == 1 && input_2_initial_binary == 1)
    {
      index = 2;
    }

    bool true_output_binary = ~ (input_1_initial_binary | input_2_initial_binary) & 1;
    stats.total_nors += 1;
    // Both the output and the inputs are correct
    if ((true_output_binary == output_final_binary) && (input_1_final_binary == input_1_initial_binary) && (input_2_final_binary == input_2_initial_binary))
    {
      stats.correct_input_and_output += 1;
      stats.type_of_nor[0][index] += 1;
    }
    // Just the output is incorrect
    else if ((true_output_binary != output_final_binary) && (input_1_final_binary == input_1_initial_binary) && (input_2_final_binary == input_2_initial_binary))
    {
      stats.correct_input_incorrect_output += 1;
      stats.type_of_nor[1][index] += 1;
    }
    // Just the inputs switched but the output is correct
    else if ((true_output_binary == output_final_binary) && ((input_1_final_binary != input_1_initial_binary) || (input_2_final_binary != input_2_initial_binary)))
    {
      stats.incorrect_input_correct_output += 1;
      stats.type_of_nor[2][index] += 1;
    }
    // Both the output is incorrect and the inputs are switched
    else if (true_output_binary != output_final_binary && ((input_1_final_binary != input_1_initial_binary) || (input_2_final_binary != input_2_initial_binary)))
    {
      stats.both_incorrect += 1;
      stats.type_of_nor[3][index] += 1;
    }
  }

  return stats;
}

int main(int argc, char* argv[])
{
    if (argc < 4)
    {
        cerr << "Usage: " << argv[0] << " <device_name> <sub_array_size> <variation>" << endl;
        return 1;
    }
    string device_name = argv[1];
    string sub_array_size = argv[2];
    string variation = argv[3];
    string config_file_addr = "../config/dynamic_voltage_tuning/" + device_name + "/" + sub_array_size + "_" + variation + ".config";
    double load_state = 0.0;
    int num_threads = 10;
    int update_freq = 1;
    int print_freq = 10;
    
    omp_set_num_threads(num_threads);
    
    size_t num_wordlines = stoul(util::general_config_parser("num_row", config_file_addr));
    size_t num_bitlines = stoul(util::general_config_parser("num_col", config_file_addr)) + stoul(util::general_config_parser("num_imm", config_file_addr));
    int num_cycles = stoi(util::general_config_parser("num_cycles", config_file_addr));
    bool enable_dynamic_stepping = util::general_config_parser("enable_dynamic_stepping", config_file_addr) == "true" ? true : false;
    bool enable_device_variation = util::general_config_parser("enable_device_variation", config_file_addr) == "true" ? true : false;
    bool enable_memoization = util::general_config_parser("enable_memoization", config_file_addr) == "true" ? true : false;
    bool enable_column_specific_voltages = util::general_config_parser("enable_column_specific_voltages", config_file_addr) == "true" ? true : false;
    double V_LOGIC_V_SET_fraction = stod(util::general_config_parser("V_LOGIC_V_SET_fraction", config_file_addr));
    double SET_variation = stod(util::general_config_parser("set_CV", config_file_addr));
    double RESET_variation = stod(util::general_config_parser("reset_CV", config_file_addr));
    int subarray_size = stoi(util::general_config_parser("subarray_size", config_file_addr));
    double cycle_time = stod(util::general_config_parser("second_cycle_time", config_file_addr));
    double base_step_size = stod(util::general_config_parser("second_base_step_size", config_file_addr));
    double max_step_size = stod(util::general_config_parser("second_max_step_size", config_file_addr));
    string logic_family = util::general_config_parser("logic_family", config_file_addr);
    string volt_OSCAR = util::general_config_parser("volt_OSCAR", config_file_addr);
    string volt_DELTA = util::general_config_parser("volt_DELTA", config_file_addr);
    string volt_MAGIC = util::general_config_parser("volt_MAGIC", config_file_addr);
    double state_threshold = stod(util::general_config_parser("state_threshold", config_file_addr));

    cout << "================= Simulation Parameters =================" << endl;
    cout << "Num Wordlines: " << num_wordlines << endl;
    cout << "Num Bitlines: " << num_bitlines << endl;
    cout << "Subarray Size: " << subarray_size << endl;
    cout << "Num Cycles: " << num_cycles << endl;
    cout << "Cycle Time (s): " << cycle_time << endl;
    cout << "Base Step Size (s): " << base_step_size << endl;
    cout << "Max Step Size (s): " << max_step_size << endl;
    cout << "Enable Dynamic Stepping: " << (enable_dynamic_stepping ? "True" : "False") << endl;
    cout << "Enable Device Variation: " << (enable_device_variation ? "True" : "False") << endl;
    if (enable_device_variation)
    {
      if (device_name.find("ReRAM") != string::npos)
      {
        cout << fixed << setprecision(2) << "\tV_SET_variation: " << SET_variation << endl;
        cout << fixed << setprecision(2) << "\tV_RESET_variation: " << RESET_variation << endl;
      }
      else if (device_name.find("MTJ") != string::npos)
      {
        cout << fixed << setprecision(2) << "\tR_LRS_variation: " << SET_variation << endl;
        cout << fixed << setprecision(2) << "\tR_HRS_variation: " << RESET_variation << endl;
      }
      else if (device_name.find("PCM") != string::npos)
      {
        cout << fixed << setprecision(2) << "\tR_LRS_variation: " << SET_variation << endl;
        cout << fixed << setprecision(2) << "\tR_HRS_variation: " << RESET_variation << endl;
      }
    }
    cout << "Enable Memoization: " << (enable_memoization ? "True" : "False") << endl;
    cout << "Enable Column Specific Voltages: " << (enable_column_specific_voltages ? "True" : "False") << endl;
    if (enable_column_specific_voltages)
        cout << "\tV_LOGIC_V_SET_fraction: " << V_LOGIC_V_SET_fraction << endl;
    cout << "Logic Family: " << logic_family << endl;
    if (logic_family == "OSCAR")
    {
        cout << "\tV_OSCAR: " << volt_OSCAR << ", V_DELTA: " << volt_DELTA << endl;
        cout << "\tLoad State: " << load_state << endl;
    }
    else if (logic_family == "MAGIC")
        cout << "\tV_MAGIC: " << volt_MAGIC << endl;
    cout << "Num Threads: " << num_threads << endl;
    cout << "=========================================================" << endl;

    // Register signal handler for graceful termination
    signal(SIGINT, signal_handler);

    mt19937 generator(0); 
    std::uniform_int_distribution<int> dist(0, 1);  // Generate 0s and 1s

    BERStats global_ber_stats;
    double total_energy = 0.0;
    
    // Shared counters for periodic BER reporting (across all threads)
    long long total_cycles_completed = 0;
    long long report_total = 0;
    long long report_input_incorrect = 0;
    long long report_output_incorrect = 0;
    long long report_total_incorrect = 0;
    long long last_reported = 0;
    
    // Calculate total work (cycles) and per-thread allocation
    int num_threads_openmp = num_threads;
    long long total_work = static_cast<long long>(num_cycles);
    long long cycles_per_thread = (total_work + num_threads_openmp - 1) / num_threads_openmp;  // Round up division
    
    // Shared progress array for all threads (each thread updates its own element)
    vector<int> progress(num_threads_openmp, 0);
    
    // Print progress header lines
    cout << "\n";  // Blank line before progress
    for (int i = 0; i < num_threads_openmp; i++)
    {
        cout << "Thread " << i << ": Cycle 0/" << cycles_per_thread << endl;
    }
    cout << "BER: pending" << endl;
    // Move cursor to the first thread line and save anchor position
    printf("\033[%dA", num_threads_openmp + 1);
    printf("\033[s");
    cout << flush;
    
    // Parallel simulation: split cycles across threads (single tile)
    #pragma omp parallel reduction(+:total_energy)
    {
        // Each thread creates its own array interface
      Array_Interface* Array = new Array_Interface(config_file_addr, true, omp_get_thread_num() + 1000);
      NestedMapType_LOGIC* memoised_table_LOGIC = new NestedMapType_LOGIC();
      NestedMapType_WRITE* memoised_table_SET = new NestedMapType_WRITE();
      NestedMapType_WRITE* memoised_table_RESET = new NestedMapType_WRITE();
      NestedMapType* memoised_tables = new NestedMapType(memoised_table_LOGIC, memoised_table_SET, memoised_table_RESET);
      int thread_id = omp_get_thread_num();
        
      // Thread-local variables
      mt19937 generator(thread_id); 
      std::uniform_int_distribution<int> dist(0, 1);
      vector<vector<double>> initial_states_local(num_wordlines, vector<double>(num_bitlines, load_state));
      vector<vector<double>> final_states(num_wordlines, vector<double>(num_bitlines, 0.0));
      std::vector<int> numbers(num_bitlines-1);
      for (size_t i = 0; i < num_bitlines-1; ++i) 
          numbers[i] = i;
      
      BERStats local_ber_stats;
      double local_energy = 0.0;
      long long local_cycle_count = 0;  // Count work units completed by this thread
      
      // Parallelize the cycle loop: distribute cycles statically among threads
      #pragma omp for schedule(static) nowait
      for (long long cycle = 0; cycle < total_work; cycle++)
      {
          // Check for interrupt signal - skip remaining work if interrupted
          if (interrupt_flag) {
              continue;
          }
          
          local_cycle_count++;
          // Initialize states for this cycle from file
          for (size_t r = 0; r < num_wordlines; r++)
          {
              for (size_t c = 0; c < num_bitlines-1; c++)
              {
                  initial_states_local[r][c] = dist(generator);
              }
          }
          Array->init_tile(initial_states_local);

          // Generate 3 random integers
          std::shuffle(numbers.begin(), numbers.end(), generator);
          int col_A = numbers[0];
          int col_B = numbers[1];
          int col_C = numbers[2];
          
          // Execute logic operation
          if (logic_family == "MAGIC")
          {
            if (!enable_dynamic_stepping && !enable_memoization)
            {
              Array->SET_COLUMN(col_C);
              Array->MAGIC_NOR(col_A, col_B, col_C, false);
            }
            else if (!enable_dynamic_stepping && enable_memoization)
            {
              Array->SET_COLUMN_Memoization(col_C, memoised_tables);
              Array->MAGIC_NOR_Memoization(col_A, col_B, col_C, memoised_tables, false);
            }
            else if (enable_dynamic_stepping && !enable_memoization)
            {
              Array->SET_COLUMN_Dynamic_Stepping(col_C);
              Array->MAGIC_NOR_Dynamic_Stepping(col_A, col_B, col_C, false);
            }
            else if (enable_dynamic_stepping && enable_memoization)
            {
              Array->SET_COLUMN_Dynamic_Stepping_with_Memoization(col_C, memoised_tables);
              Array->MAGIC_NOR_Dynamic_Stepping_with_Memoization(col_A, col_B, col_C, memoised_tables, false);
            }
          }
          else if (logic_family == "OSCAR")
          {
            if (!enable_dynamic_stepping && !enable_memoization)
            {
                Array->RESET_COLUMN(col_C);
                Array->OSCAR_NOR(col_A, col_B, col_C, num_bitlines-1, false);
            }
            else if (!enable_dynamic_stepping && enable_memoization)
            {
                Array->RESET_COLUMN_Memoization(col_C, memoised_tables);
                Array->OSCAR_NOR_Memoization(col_A, col_B, col_C, num_bitlines-1, memoised_tables, false);
            }
            else if (enable_dynamic_stepping && !enable_memoization)
            {
              Array->RESET_COLUMN_Dynamic_Stepping(col_C);
              if (!enable_column_specific_voltages)
              {
                Array->OSCAR_NOR_Dynamic_Stepping(col_A, col_B, col_C, num_bitlines-1, false);
              }
              else
              {
                Array->OSCAR_NOR_Voltage_Tuning_Using_Maximum_Dynamic_Stepping(col_A, col_B, col_C, num_bitlines-1, false);
              }
                
            }
            else if (enable_dynamic_stepping && enable_memoization)
            {
              Array->RESET_COLUMN_Dynamic_Stepping_with_Memoization(col_C, memoised_tables);
              Array->OSCAR_NOR_Dynamic_Stepping_with_Memoization(col_A, col_B, col_C, num_bitlines-1, memoised_tables, false);
            }
          }
          
          final_states = Array->get_states();
          local_energy += Array->get_energy();
          
          // Update shared progress array (no lock needed - each thread writes to its own index)
          progress[thread_id] = static_cast<int>(local_cycle_count);
          
          BERStats cycle_stats = calculate_BER(initial_states_local, final_states, state_threshold, col_A, col_B, col_C);
          local_ber_stats.accumulate(cycle_stats);
          long long cycle_input_incorrect = cycle_stats.incorrect_inputs();
          long long cycle_output_incorrect = cycle_stats.incorrect_outputs();
          long long cycle_total_incorrect = cycle_stats.total_incorrect();

          // Update shared reporting counters once per cycle
          #pragma omp atomic
          report_total += static_cast<long long>(num_wordlines);
          #pragma omp atomic
          report_output_incorrect += static_cast<long long>(cycle_output_incorrect);
          #pragma omp atomic
          report_input_incorrect += static_cast<long long>(cycle_input_incorrect);
          #pragma omp atomic
          report_total_incorrect += static_cast<long long>(cycle_total_incorrect);
          #pragma omp atomic
          total_cycles_completed += 1;

          // Print progress update (use critical section for thread-safe output)
          if (local_cycle_count % update_freq == 0)
          {
              #pragma omp critical
              {
                  // Restore anchor position (first thread line)
                  printf("\033[u");
                  // Move down to this thread's line and update it
                  if (thread_id > 0)
                  {
                      printf("\033[%dB", thread_id);
                  }
                  printf("\033[2K\r");
                  printf("Thread %d: Cycle %lld/%lld", thread_id, local_cycle_count, cycles_per_thread);

                  // Print BER every print_freq total cycles on the line below threads
                  while (total_cycles_completed - last_reported >= print_freq)
                  {
                      last_reported += print_freq;
                      printf("\033[u");
                      printf("\033[%dB", num_threads_openmp);
                      printf("\033[2K\r");
                      double output_ber = (report_total > 0) ? (double)report_output_incorrect / (double)report_total : 0.0;
                      double total_ber = (report_total > 0) ? (double)report_total_incorrect / (double)report_total : 0.0;
                      double input_ber = (report_total > 0) ? (double)report_input_incorrect / (double)report_total : 0.0;
                      printf("Input BER: %.9f | Output BER: %.9f | Total BER: %.9f (total cycles: %lld)", input_ber, output_ber, total_ber, last_reported);
                  }

                  // Restore anchor position for subsequent updates
                  printf("\033[u");
                  fflush(stdout);
              }
          }
      }
      
      #pragma omp critical
      {
        global_ber_stats.accumulate(local_ber_stats);
      }
      total_energy = local_energy;
      
      // Clean up thread-local array
      delete Array;
      delete memoised_tables;
      delete memoised_table_RESET;
      delete memoised_table_SET;
      delete memoised_table_LOGIC;
    }
    
    for (int i = 0; i < 100; i++) {
        cout << "\n";  // Move cursor down to avoid overwriting final results
    }
    // Move cursor below all progress lines and print final results
    printf("\033[u");
    printf("\033[2B\n");
    cout << "-------------- Final Results -----------" << endl;
    cout << "Total Cycles Completed: " << total_cycles_completed << endl;
        cout << "Total Operations: " << global_ber_stats.total_nors << endl;
        cout << "Correct Outputs: " << global_ber_stats.correct_outputs() << endl;
        cout << "Incorrect Outputs: " << global_ber_stats.incorrect_outputs() << endl;
        cout << "Input Bit Error Rate (BER): " << fixed << setprecision(9)
          << ((global_ber_stats.total_nors > 0) ? static_cast<double>(global_ber_stats.incorrect_inputs()) / static_cast<double>(global_ber_stats.total_nors) : 0.0)
          << endl;
        cout << "Output Bit Error Rate (BER): " << fixed << setprecision(9)
          << ((global_ber_stats.total_nors > 0) ? static_cast<double>(global_ber_stats.incorrect_outputs()) / static_cast<double>(global_ber_stats.total_nors) : 0.0)
          << endl;
        cout << "Total Bit Error Rate (BER): " << fixed << setprecision(9)
          << ((global_ber_stats.total_nors > 0) ? static_cast<double>(global_ber_stats.total_incorrect()) / static_cast<double>(global_ber_stats.total_nors) : 0.0)
          << endl;
        
          cout << "\nNOR Outcome Breakdown:" << endl;
        cout << "  Correct input + correct output: " << global_ber_stats.correct_input_and_output << endl;
        cout << "  Correct input + incorrect output: " << global_ber_stats.correct_input_incorrect_output << endl;
        cout << "  Incorrect input + correct output: " << global_ber_stats.incorrect_input_correct_output << endl;
        cout << "  Incorrect input + incorrect output: " << global_ber_stats.both_incorrect << endl;

        cout << "\nPer-input NOR counts [00, 01/10, 11]:" << endl;
        cout << fixed << setprecision(6) << "  Correct input + correct output:   ["
          << static_cast<double>(global_ber_stats.type_of_nor[0][0]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[0][1]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[0][2]) / global_ber_stats.total_nors << "]" << endl;
        cout << fixed << setprecision(6) << "  Incorrect input + correct output: ["
          << static_cast<double>(global_ber_stats.type_of_nor[2][0]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[2][1]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[2][2]) / global_ber_stats.total_nors << "]" << endl;
        cout << fixed << setprecision(6) << "  Correct input + incorrect output: ["
          << static_cast<double>(global_ber_stats.type_of_nor[1][0]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[1][1]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[1][2]) / global_ber_stats.total_nors << "]" << endl;
        cout << fixed << setprecision(6) << "  Incorrect input + incorrect output: ["
          << static_cast<double>(global_ber_stats.type_of_nor[3][0]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[3][1]) / global_ber_stats.total_nors << ", "
          << static_cast<double>(global_ber_stats.type_of_nor[3][2]) / global_ber_stats.total_nors << "]" << endl;
    cout << "Average Total Energy Consumption Per Cycle: " << fixed << setprecision(2) << total_energy/(1e-12*total_cycles_completed) << " pJ" << endl;


    return 0;
}