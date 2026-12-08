#include <fstream>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <numeric>
#include <cmath>

#include "../include/array_interface.hpp"
#include "../include/config.h"

using namespace std;

bool check_if_NOR_works(vector<vector<double>> &initial_states, vector<vector<double>> &final_states, size_t num_wordlines, size_t num_bitlines, int col_A, int col_B, int col_C)
{
    double input_1_initial, input_2_initial;
    double input_1_final, input_2_final, output_final;
    bool input_1_initial_binary, input_2_initial_binary;
    bool input_1_final_binary, input_2_final_binary, output_final_binary;

    double logic_0_threshold = 0.5;
    double logic_1_threshold = 0.5;
    for (size_t r = 0; r < num_wordlines; r++)
    {
        input_1_initial = initial_states[r][col_A];
        input_2_initial = initial_states[r][col_B];
        
        if (input_1_initial > logic_1_threshold)
            input_1_initial_binary = 1;
        else if (input_1_initial < logic_0_threshold)
            input_1_initial_binary = 0;
        if (input_2_initial > logic_1_threshold)
            input_2_initial_binary = 1;
        else if (input_2_initial < logic_0_threshold)
            input_2_initial_binary = 0;

        input_1_final = final_states[r][col_A];
        input_2_final = final_states[r][col_B];
        output_final = final_states[r][col_C];
        
        if (input_1_final > logic_1_threshold)
            input_1_final_binary = 1;
        else if (input_1_final < logic_0_threshold)
            input_1_final_binary = 0;
        if (input_2_final > logic_1_threshold)
            input_2_final_binary = 1;
        else if (input_2_final < logic_0_threshold)
            input_2_final_binary = 0;
        if (output_final > logic_1_threshold)
            output_final_binary = 1;
        else if (output_final < logic_0_threshold)
            output_final_binary = 0;

        bool true_output_binary = ~ (input_1_initial_binary | input_2_initial_binary) & 1;

        if (true_output_binary != output_final_binary || input_1_initial_binary != input_1_final_binary || input_2_initial_binary != input_2_final_binary)
        {
            return false;
        }
    }

    return true;
}

vector<int> generate_random_column_indices(size_t array_size, mt19937 &generator)
{
    if (array_size <= 4)
    {
        return {0, 1, 2}; // For 4x4 array, we can just use the first 3 columns
    }
    
    std::vector<int> numbers(array_size-1);
    for (size_t i = 0; i < array_size-1; ++i) 
        numbers[i] = i;

    std::shuffle(numbers.begin(), numbers.end(), generator);

    return {numbers[0], numbers[1], numbers[2]};
}

int main(int argc, char* argv[])
{
    if (argc < 10)
    {
        cout << "Usage: " << argv[0] << " <device_model> <wire_resistance> <load column's state> <V_OSCAR's start value> <V_OSCAR's end value> <V_OSCAR's step value> <V_DELTA's start value> <V_DELTA's end value> <V_DELTA's step value>" << endl;
        return 0;
    }
    string device_model = argv[1];
    string wire_resistance_str = argv[2];
    string config_file_addr = "../config/minimum_OSCAR_voltage/" + device_model + "/" + device_model + "_" + wire_resistance_str + ".config";
    
    double load_col_state = stod(argv[3]);
    double V_OSCAR_start = stod(argv[4]);
    double V_OSCAR_end = stod(argv[5]);
    double V_OSCAR_step = stod(argv[6]);
    double V_DELTA_start = stod(argv[7]);
    double V_DELTA_end = stod(argv[8]);
    double V_DELTA_step = stod(argv[9]);

    size_t array_size_start = 4, array_size_end = 256, array_size_step = 2;
    int num_trials = 10;
    bool minimum_voltage = true;
    bool enable_dynamic_stepping = util::general_config_parser("enable_dynamic_stepping", config_file_addr) == "true" ? true : false;

    mt19937 generator(0); 
    std::uniform_int_distribution<int> dist(0, 1);  // Generate 0s and 1s

    
    vector<pair<pair<double, double>, pair<double, double>>> voltage_combinations;
    pair<double, double> voltage_pair_OSCAR, voltage_pair_DELTA;

    int num_V_OSCAR_points = static_cast<int>(llround((V_OSCAR_end - V_OSCAR_start) / V_OSCAR_step)) + 1;
    int num_V_DELTA_points = static_cast<int>(llround((V_DELTA_end - V_DELTA_start) / V_DELTA_step)) + 1;
    int current_combination = 0;

    // Simulate different voltage combinations for each array size
    for (size_t array_size = array_size_start; array_size <= array_size_end; array_size *= array_size_step)
    {
        Array_Interface* Array = new Array_Interface(config_file_addr, false, 0);
        voltage_combinations.clear();
        current_combination = 0;
        bool found_pair_for_array = false;

        // Initialize random initial states
        vector<vector<double>> initial_states(array_size, vector<double>(array_size, load_col_state));
        vector<vector<double>> final_states = initial_states;

        if (array_size <= 4)
        {
            // Override for 4x4 array to test all input combinations
            initial_states = {{0, 0, 0, load_col_state},
                              {0, 1, 1, load_col_state},
                              {1, 0, 0, load_col_state},
                              {1, 1, 1, load_col_state}};
        }
        else
        {
            for (size_t r = 0; r < array_size; r++)
            {
                for (size_t c = 0; c < array_size-1; c++)
                {
                    initial_states[r][c] = dist(generator);
                }
            }
        }

        for (int oscar_idx = 0; oscar_idx < num_V_OSCAR_points; oscar_idx++)
        {
            double V_OSCAR = V_OSCAR_start + oscar_idx * V_OSCAR_step;
            for (int delta_idx = 0; delta_idx < num_V_DELTA_points; delta_idx++)
            {
                double V_DELTA = V_DELTA_start + delta_idx * V_DELTA_step;
                Array->update_parameters(array_size, array_size, V_OSCAR, V_DELTA, 0, 0, 0);
                ++current_combination;

                // Simulate multiple trials for each voltage combination to ensure robustness
                bool works_for_all_trials = true;
                for (int trial = 0; trial < num_trials; trial++)
                {
                    vector<int> cols = generate_random_column_indices(array_size, generator);
                    int col_A = cols[0];
                    int col_B = cols[1];
                    int col_C = cols[2];

                    Array->set_states(initial_states);

                    if (!enable_dynamic_stepping)
                    {
                        Array->RESET_COLUMN(col_C);
                        Array->OSCAR_NOR(col_A, col_B, col_C, array_size - 1, false);
                    }
                    else
                    {
                        Array->RESET_COLUMN_Dynamic_Stepping(col_C);
                        Array->OSCAR_NOR_Dynamic_Stepping(col_A, col_B, col_C, array_size - 1, false);
                    }

                    final_states = Array->get_states();
                    if (!check_if_NOR_works(initial_states, final_states, array_size, array_size, col_A, col_B, col_C))
                    {
                        works_for_all_trials = false;
                        break;
                    }
                }

                if (works_for_all_trials)
                {
                    voltage_pair_OSCAR = {V_OSCAR, V_OSCAR};
                    voltage_pair_DELTA = {V_DELTA, V_DELTA};
                    voltage_combinations.push_back({voltage_pair_OSCAR, voltage_pair_DELTA});
                    if (minimum_voltage)
                    {
                        found_pair_for_array = true;
                        break;
                    }
                }
            }
            if (minimum_voltage && found_pair_for_array)
                break;
        }

        if (voltage_combinations.empty())
        {
            cout << "\n---------------------------------------------------------------------------" << endl;
            cout << "\tNo Voltage Combinations Found that Work for Array Size " << array_size << "x" << array_size << endl;
            cout << "---------------------------------------------------------------------------" << endl;
        }
        else
        {
            cout << "\n---------------------------------------------------------------------------" << endl;
            cout << "\tVoltage Combinations that Work for Array Size " << array_size << "x" << array_size << endl;
            for (auto &voltage_pair : voltage_combinations)
            {
                cout << fixed << setprecision(1) << "\t\tOSCAR Voltage: " << voltage_pair.first.first << " V";
            }
            cout << "---------------------------------------------------------------------------" << endl;
        }

        delete Array;
    }

    return 0;
}