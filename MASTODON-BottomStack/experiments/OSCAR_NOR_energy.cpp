#include <fstream>
#include <chrono>
#include <iomanip>
#include <chrono>

#include "../include/array_interface.hpp"
#include "../include/config.h"

using namespace std;

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        cout << "Usage: " << argv[1] << " <path to the config file>" << endl;
        return 0;
    }

    auto start = chrono::high_resolution_clock::now();
    string config_file_addr = argv[1];  // Get the path to the configuration file from command line arguments
    Array_Interface* Array = new Array_Interface(config_file_addr, false, 0);

    size_t num_wordlines = stoul(util::general_config_parser("num_row", config_file_addr));
    size_t num_bitlines = stoul(util::general_config_parser("num_col", config_file_addr)) + stoul(util::general_config_parser("num_imm", config_file_addr));
    double step_size = stod(util::general_config_parser("second_base_step_size", config_file_addr));
    double cycle_time = stod(util::general_config_parser("second_cycle_time", config_file_addr));
    cout << "--------------------------SIM PARAMETERS FROM THE CONFIG FILE--------------------------" << endl;
    cout << "Cycle Time (ns): " << fixed << setprecision(2) << cycle_time/1e-9 << endl;
    cout << "Step Size (ps): " << fixed << setprecision(2) << step_size/1e-12 << endl;
    cout << "Number of Bitlines: " << num_bitlines << endl;
    cout << "Number of Wordlines: " << num_wordlines << endl;

    vector<vector<double>> initial_states(num_wordlines, vector<double>(num_bitlines, 0));
    std::mt19937 gen(0);  // Fixed seed for reproducibility
    std::uniform_int_distribution<> dis(0, 1);

    for (size_t r = 0; r < num_wordlines; r++)
    {
        for (size_t c = 0; c < num_bitlines-1; c++)
        {
            initial_states[r][c] = dis(gen);  // Randomly initialize states to 0 or 1
        }
    }

    vector<vector<double>> final_states = initial_states;
    Array->init_tile(initial_states);

    Array->OSCAR_NOR(0, num_bitlines/3, num_bitlines*2/3, num_bitlines-1, true);

    double energy = Array->get_energy();

    auto stop = chrono::high_resolution_clock::now();
    auto duration = chrono::duration_cast<std::chrono::milliseconds>(stop - start);

    cout << "--------------------------FINAL RESULTS--------------------------" << endl;
    cout << fixed << setprecision(5) << "Energy consumed for OSCAR_NOR: " << energy/1e-9 << " nJ" << endl;
    cout << fixed << setprecision(3) << "Execution time: " << duration.count()/1e3 << " s" << std::endl;


    return 0;
}