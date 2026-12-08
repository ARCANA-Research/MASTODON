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
    
    std::vector<int> numbers(array_size);
    for (size_t i = 0; i < array_size; ++i) 
        numbers[i] = i;

    std::shuffle(numbers.begin(), numbers.end(), generator);

    return {numbers[0], numbers[1], numbers[2]};
}

int main(int argc, char* argv[])
{
    if (argc < 6)
    {
        cout << "Usage: " << argv[0] << " <device_model> <wire_resistance> <V_MAGIC's start value> <V_MAGIC's end value> <V_MAGIC's step value>" << endl;
        return 0;
    }
    string device_model = argv[1];
    string wire_resistance_str = argv[2];
    string config_file_addr = "../config/minimum_MAGIC_voltage/" + device_model + "/" + device_model + "_" + wire_resistance_str + ".config";

    double V_MAGIC_start = stod(argv[3]);
    double V_MAGIC_end = stod(argv[4]);
    double V_MAGIC_step = stod(argv[5]);

    size_t array_size_start = 4, array_size_end = 256, array_size_step = 2;
    int num_trials = 10;
    bool minimum_voltage = true;
    bool enable_dynamic_stepping = util::general_config_parser("enable_dynamic_stepping", config_file_addr) == "true" ? true : false;

    mt19937 generator(0); 
    std::uniform_int_distribution<int> dist(0, 1);  // Generate 0s and 1s

    
    vector<pair<double, double>> voltage_combinations;
    pair<double, double> voltage_pair_MAGIC;
    bool pair_started = false;

    // Simulate
    for (size_t array_size = array_size_start; array_size <= array_size_end; array_size *= array_size_step)
    {
        Array_Interface* Array = new Array_Interface(config_file_addr, false, 0);
        voltage_combinations.clear();
        pair_started = false;

        // Initialize random initial states
        vector<vector<double>> initial_states(array_size, vector<double>(array_size, 0));
        vector<vector<double>> final_states = initial_states;

        if (array_size <= 4)
        {
            // Override for 4x4 array to test all input combinations
            initial_states = {{0, 0, 0, 1},
                              {0, 1, 1, 0},
                              {1, 0, 0, 1},
                              {1, 1, 1, 0}};
        }
        else
        {
            for (size_t r = 0; r < array_size; r++)
            {
                for (size_t c = 0; c < array_size; c++)
                {
                    initial_states[r][c] = dist(generator);
                }
            }
        } 

        for (double V_MAGIC = V_MAGIC_start; V_MAGIC <= V_MAGIC_end; V_MAGIC += V_MAGIC_step)
        {
            bool works_for_all_trials = true;
            for (int trial = 0; trial < num_trials; trial++)
            {
                Array->update_parameters(array_size, array_size, 0, 0, V_MAGIC, 0, 0);

                vector<int> cols = generate_random_column_indices(array_size, generator);
                int col_A = cols[0];
                int col_B = cols[1];
                int col_C = cols[2];
                
                Array->set_states(initial_states);

                if (!enable_dynamic_stepping)
                {
                    Array->SET_COLUMN(col_C);
                    Array->MAGIC_NOR(col_A, col_B, col_C, false);
                }
                else
                {
                    Array->SET_COLUMN_Dynamic_Stepping(col_C);
                    Array->MAGIC_NOR_Dynamic_Stepping(col_A, col_B, col_C, false);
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
                if (!pair_started)
                {
                    voltage_pair_MAGIC.first = V_MAGIC;
                    voltage_pair_MAGIC.second = V_MAGIC;
                    pair_started = true;
                }
                else
                {
                    // Continue the range
                    voltage_pair_MAGIC.second = V_MAGIC;
                }

                if (minimum_voltage)
                {
                    break;
                }
            }
            else if (pair_started)
            {
                voltage_combinations.push_back(voltage_pair_MAGIC);
                pair_started = false;
            }
        }
        if (pair_started)
        {
            voltage_combinations.push_back(voltage_pair_MAGIC);
            pair_started = false;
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
                cout << "\t\tMAGIC Voltage: " << voltage_pair.first << " V" << endl;
            }
            cout << "---------------------------------------------------------------------------" << endl;
        }

        delete Array;
    }

    return 0;
}