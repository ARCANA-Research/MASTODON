#pragma once

#include <iostream>
#include <map>
#include <string>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <random>
#include <vector>
#include <chrono>

#include "array.hpp"
#include "reconfig_sense_amp.hpp"
#include "config.h"
#include "parse_config.hpp"
#include "interconnect.hpp"

using NestedMapType_LOGIC = map<string, map<string, map<string, map<string, vector<vector<string>>>>>>;
using NestedMapType_WRITE = map<string, map<string, map<string, vector<vector<string>>>>>;
using NestedMapType = tuple<NestedMapType_LOGIC*, NestedMapType_WRITE*, NestedMapType_WRITE*>;

class Array_Interface
{
    private:
        /// @brief Seed of the generator used to generate seeds for each cell in the crossbar array
        int array_seed;
        /// @brief Generator used to pick among memoized outcomes; seeded from array_seed for reproducibility
        std::mt19937 memo_generator;
        /// @brief Underlying memory technology of the crossbar array
        string memory_type;
        /// @brief Number of wordlines in a crossbar array
        size_t num_wordlines;
        /// @brief Number of bitlines in a crossbar array
        size_t num_bitlines;
        /// @brief Magnitude of voltage used for SET operation
        double V_SET;
        /// @brief Magnitude of voltage used for RESET operation
        double V_RESET;
        /// @brief Magnitude of voltage used for READ operation
        double V_READ;
        /// @brief Magnitude of voltage used for MAGIC operation
        double V_MAGIC;
        /// @brief Magnitude of voltage used for OSCAR operation
        double V_OSCAR;
        /// @brief Magnitude of voltage used for OSCAR operation
        double V_DELTA;
        /// @brief Magnitude of voltage used for the inputs in MAJ operation
        double V_MAJ;
        /// @brief Magnitude of voltage used for the output in MAJ operation
        double V_OUT;
        /// @brief Magnitude of isolation voltage used for SET operation
        double V_ISOLATE_SET;
        /// @brief Magnitude of isolation voltage used for RESET operation
        double V_ISOLATE_RESET;
        /// @brief Magnitude of isolation voltage used for MAGIC operation
        double V_ISOLATE_MAGIC;
        /// @brief Magnitude of isolation voltage used for OSCAR operation
        double V_ISOLATE_OSCAR;
        /// @brief Magnitude of ground voltage
        double GND;
        /// @brief Cycle time duration, defined as the time for which a particular set of voltages are applied to the bitlines and wordlines
        double cycle_time;
        /// @brief Reset cycle time
        double reset_cycle_time;
        /// @brief Base step size of the simulation
        double base_step_size;
        /// @brief Wire's parasitic resistance
        double R_wire;
        /// @brief Wire's parasitic capacitance
        double C_wire;
        /// @brief Threshold at which a device is considered in logic 1 state; otherwise the device is regarded as logic 0
        double state_threshold;
        /// @brief Operation for which yield is being calculated
        string operation;
        /// @brief Total energy of the crossbar array since the start of simulation
        double total_energy;
        /// @brief Precision of the saved memoized value
        int precision;
        /// @brief Threshold after which memoization should switch from exploring phase to lookup phase
        int memoization_threshold;
        /// @brief Number of bins for row parameter
        int num_bins_rows;
        /// @brief Number of bins for isolated cells parameter
        int num_bins_iso_cells;
        /// @brief Number of bins for device state parameter
        int num_bins_state;
        /// @brief Multiplicative factor used to increase the step size
        double factor;
        /// @brief Epsilon value used to decide when to increase the step size
        double epsilon;
        /// @brief Maximum value of device's resistance (corresponds to logic 0)
        double R_HRS;
        /// @brief Minimum value of device's resistance (corresponds to logic 1)
        double R_LRS;
        /// @brief Off resistance of the selector
        double R_off;
        /// @brief Maximum allowed step size during dynamic time stepping
        double max_step_size;
        /// @brief Energy of each row in the crossbar array per cycle
        vector<double> perCycle_rowWise_energy;
        /// @brief State of each cell in the crossbar array
        vector<vector<double>> array_states;
        /// @brief Seed of each cell in the crossbar array
        vector<vector<int>> seeds;
        /// @brief Variable to keep track if `array` points to a valid Array object
        bool array_exists = false;
        /// @brief `true` if device variation is enabled; `false` otherwise
        bool enable_device_variation;
        /// @brief `true` if yield calculation is enabled; `false` otherwise
        bool enable_calculate_yield;
        /// @brief Ratio of V_LOGIC (V_OSCAR or V_MAGIC) to device's V_SET
        double V_LOGIC_V_SET_ratio;
        /// @brief Size of the subarray in voltage tuning
        size_t subarray_size;
        /// @brief CV in device's SET process (`V_SET`, `R_LRS`, etc)
        double set_CV;
        /// @brief CV in device's RESET process (`V_SET`, `R_LRS`, etc)
        double reset_CV;
        /// @brief Interval (in seconds) at which the yield is printed to the console
        double print_yield_interval;
        /// @brief Pointer to the Interconnect object
        Interconnect* interconnect;
        /// @brief Pointer to the Array object
        Array* array = nullptr;
        /// @brief Vector of pointers to ReconfigSenseAmp, one for each bitline
        vector<ReconfigSenseAmp*> sense_amps;
        /// @brief Number of devices that crossed the threshold at a given simulation time
        std::map<double, int> yield_count;

        /**
         * @brief Format the result to the specific precision
         * 
         * @param value_ Value that needs to be truncated to the specific precision
         * @return `std::string` containing the value truncated to the specific precision 
         */
        std::string roundToBin(double value_);

        /**
         * @brief Generate the key that is used to index into the memoized table
         * 
         * @param value_ Value of the parameter that needs to be converted into the key 
         * @param type_ Type of the parameter (row, state, isolated_cells_rows)
         * @return `double` containing the generated key 
         */
        double generate_key(double value_, 
                            const std::string& type_);
        
        /**
         * @brief Split a scientific notation number into mantissa and exponent
         * 
         * @param value_ Number that needs to be separated into mantissa and exponent 
         * @return `std::pair<std::string, std::string>` containing the mantissa and exponent as `string` each
         */
        std::pair<std::string, std::string> split_scientific(double value_);

        /**
         * @brief For a key combination, get the frequency from the WRITE memoization table
         * 
         * @param memoized_table_WRITE_ Pointer to the SET memoized table
         * @param key1_ First key for the memoized table
         * @param key2_ Second key for the memoized table
         * @param key3_ Third key for the memoized table
         * @return `vector<int>` containing the different count frequencies for the given key combination
         */
        vector<int> WRITE_frequency(NestedMapType_WRITE* memoized_table_WRITE_, 
                                    const string& key1_, 
                                    const string& key2_, 
                                    const string& key3_);

        /**
         * @brief For a key combination, get the frequency from the LOGIC memoization table
         * 
         * @param memoized_table_LOGIC_ Pointer to the LOGIC memoized table
         * @param key1_ First key for the memoized table
         * @param key2_ Second key for the memoized table
         * @param key3_ Third key for the memoized table
         * @param key4_ Fourth key for the memoized table
         * @return `vector<int>` containing the different count frequencies for the given key combination
         */
        vector<int> LOGIC_frequency(NestedMapType_LOGIC* memoised_table_LOGIC_, 
                                             const string& key1_, 
                                             const string& key2_, 
                                             const string& key3_, 
                                             const string& key4_);

        /**
         * @brief Selects a memoized outcome index using weighted random sampling.
         *
         * Returns a 1-based index chosen proportionally to the values in weights_.
         * 
         * @param weights_ The weights for each candidate outcome.
         * @return `int` representing a 1-based index chosen proportionally to the provided weights.
         */
        int pick_weighted_memoization_index(const vector<int>& weights_); 

        /**
         * @brief Searches the WRITE memoization table for a matching value under the given keys.
         *
         * @param memoized_table_WRITE_ The WRITE memoization table to search.
         * @param key1_ The first-level key.
         * @param key2_ The second-level key.
         * @param key3_ The third-level key.
         * @param value_ The value to match in the stored entries.
         * @return The 1-based index of the matching entry if found, -1 if the keys exist but the value is not found, or -2 if the table or any key is missing.
         */
        int find_key_in_WRITE_memoized_table(NestedMapType_WRITE* memoized_table_WRITE_, 
                                             const string& key1_, 
                                             const string& key2_, 
                                             const string& key3_,
                                             const string value_);
        
        /**
         * @brief Searches the LOGIC memoization table for a matching entry under the given keys.
         *
         * @param memoized_table_LOGIC_ The LOGIC memoization table to search.
         * @param key1_ The first-level key.
         * @param key2_ The second-level key.
         * @param key3_ The third-level key.
         * @param key4_ The fourth-level key.
         * @param input_1_ The stored value to match for input 1.
         * @param input_2_ The stored value to match for input 2.
         * @param output_ The stored value to match for the output.
         * @return The 1-based index of the matching entry if found, -1 if the keys exist but the value is not found, or -2 if the table or any key is missing.
         */
        int find_key_in_LOGIC_memoized_table(NestedMapType_LOGIC* memoized_table_LOGIC_,
                                             const string& key1_, 
                                             const string& key2_, 
                                             const string& key3_,
                                             const string& key4_,
                                             const string input_1_,
                                             const string input_2_,
                                             const string output_);
    public:
        /**
         * @brief Construct a new Array_Interface object
         * 
         * @param config_file_addr_ Address of the config file containing the parameters for simulation
         * @param load_tile_ `true` if you want to initialize the array witj all zeros; `false` otherwise
         * @param array_seed_ Seed of the generator used to generate seeds for each cell in the crossbar array
         */
        Array_Interface(const string& config_file_addr_, 
                        bool load_tile_, 
                        int array_seed_);
        
        /**
         * @brief Destroy the Array_Interface object
         */
        ~Array_Interface();

        /**
         * @brief Creates an Array object with the given states
         * 
         * @param initial_states_ Initial state of each cell in the crossbar array
         */
        void init_tile(const vector<vector<double>>& initial_states_);

        /**
         * @brief Reads the parameter from the config file
         * 
         * @param config_file_addr_ Address of the config file containing the parameters for simulation
         */
        void read_from_config(const string& config_file_addr_);

        /**
         * @brief Delete the underlying Array object
         */
        void delete_array();

        /**
         * @brief Get the state of each cell in the crossbar array
         * 
         * @return `vector<vector<double>>` representing the state of each cell in the crossbar array 
         */
        vector<vector<double>> get_states();

        /**
         * @brief Set the `array_states` variable to the given new states
         * 
         * @param new_states_ 2D vector representing the new value of states that you want to `array_states` to
         */
        void set_states(const vector<vector<double>>& new_states_);

        /**
         * @brief Get the state of each cell in the crossbar array as either 0 or 1
         * 
         * @return `vector<string>` where each string represents the state (as `0` or `1`) along a column 
         */
        vector<string> get_binary_states();

        /**
         * @brief Get the total energy consumption since the creation of `Array_Interface` object
         * 
         * @return `double` representing the total energy consumed 
         */
        double get_energy();

        /**
         * @brief Returns the yield count map
         * 
         * @return `map<double, int>` mapping each time step to an yield count 
         */
        map<double, int> get_yield_count();

        /**
         * @brief Prints the yield count map from a specific simulation time onwards
         * 
         * @param starting_time_ Simulation time from which yield count map should be printed
         */
        void print_yield_count(double starting_time_);

        /**
         * @brief Updates a few parameters that were initially read from the config file
         * 
         * @param num_wordlines_ New value for number of wordlines
         * @param num_bitlines_ New value for number of bitlines
         * @param V_OSCAR_ New value for `V_OSCAR`
         * @param V_DELTA_ New value for `V_DELTA`
         * @param V_MAGIC_ New value for `V_MAGIC`
         * @param V_MAJ_ New value for `V_MAJ`
         * @param V_OUT_ New value for `V_OUT`
         */
        void update_parameters(size_t num_wordlines_, size_t num_bitlines_, double V_OSCAR_, double V_DELTA_, double V_MAGIC_, double V_MAJ_, double V_OUT_);

        /**
         * @brief Calculates the yield count at the given time and stores it in the yield map
         * 
         * @param time_ Simulation time at which `calculate_yield` is called
         * @return `true` if yield has crossed 99.99%; otherwise `false`
         */
        bool calculate_yield(double time_);
        
        /**
         * @brief Reads a row of data from the crossbar array without dynamic time stepping
         * 
         * @param row_index_ Index of the row that needs to be read
         * @return `vector<int>` representing the read data 
         */
        vector<int> READ_ROW(size_t row_index_);

        /**
         * @brief Reads a row of data from the crossbar array with dynamic time stepping
         * 
         * @param row_index_ Index of the row that needs to be read
         * @return `vector<int>` representing the read data 
         */
        vector<int> READ_ROW_Dynamic_Stepping(size_t row_index_);

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on a row in the crossbar array without dynamic stepping
         * 
         * @param row_index_ Index of the row that needs to be written
         */
        void SET_ROW(size_t row_index_);

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on a row in the crossbar array with dynamic stepping
         * 
         * @param row_index_ Index of the row that needs to be written
         */
        void SET_ROW_Dynamic_Stepping(size_t row_index_);

        /**
         * @brief Simulates the RESET operation (i.e, write logic 0) on a row in the crossbar array without dynamic stepping
         * 
         * @param row_index_ Index of the row that needs to be written
         */
        void RESET_ROW(size_t row_index_);

        /**
         * @brief Simulates the RESET operation (i.e, write logic 1) on a row in the crossbar array with dynamic stepping
         * 
         * @param row_index_ Index of the row that needs to be written
         */
        void RESET_ROW_Dynamic_Stepping(size_t row_index_);

        /**
         * @brief Simulates the WRITE operation on a row in the crossbar array without dynamic stepping
         * 
         * @param row_index_ Index of the row that needs to be written
         * @param write_state_ Row data that needs to be written
         */
        void WRITE_ROW(size_t row_index_, 
                       const vector<int>& write_state_);

        /**
         * @brief Simulates the WRITE operation on a row in the crossbar array with dynamic stepping
         * 
         * @param row_index_ Index of the row that needs to be written
         * @param write_state_ Row data that needs to be written
         */
        void WRITE_ROW_Dynamic_Stepping(size_t row_index_, 
                                        const vector<int>& write_state_);

        /**
         * @brief Simulates the MRIMA logic family without dynamic time stepping
         * 
         * @param input_1_index_ Index of the input 1 in the crossbar array
         * @param input_2_index_ Index of the input 2 in the crossbar array
         * @param output_index_ Index of the input 3 in the crossbar array (only applicable for three input Boolean logic like OR3, AND3, and MAJ)
         * @param logic_ Boolean logic operation to be simulated
         * @return `vector<int>` representing the output of the operation that is stored in the reconfigurable sense amplifiers
         */
        vector<int> MRIMA(size_t input_1_index_, 
                          size_t input_2_index_, 
                          size_t output_index_, 
                          const string& logic_);
        
        /**
         * @brief Simulates the MRIMA logic family with dynamic time stepping
         * 
         * @param input_1_index_ Index of the input 1 in the crossbar array
         * @param input_2_index_ Index of the input 2 in the crossbar array
         * @param output_index_ Index of the input 3 in the crossbar array (only applicable for three input Boolean logic like OR3, AND3, and MAJ)
         * @param logic_ Boolean logic operation to be simulated
         * @return `vector<int>` representing the output of the operation that is stored in the reconfigurable sense amplifiers
         */
        vector<int> MRIMA_Dynamic_Stepping(size_t input_1_index_, 
                                           size_t input_2_index_, 
                                           size_t output_index_, 
                                           const string& logic_);

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on a column in the crossbar array without dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         */
        void SET_COLUMN(size_t input_index_);

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on all columns in the crossbar array simultaneously without dynamic stepping
         */
        void SET_ALL_COLUMNS();

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on a column in the crossbar array with dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         */
        void SET_COLUMN_Dynamic_Stepping(size_t input_index_);

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on a column in the crossbar array simultaneously with memoization without dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         * @param memoized_table_ Pointer to the memoized table
         */
        void SET_COLUMN_Memoization(size_t input_index_, 
                                    NestedMapType* memoized_table_);

        /**
         * @brief Simulates the SET operation (i.e, write logic 1) on a column in the crossbar array simultaneously with memoization with dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         * @param memoized_table_ Pointer to the memoized table
         */
        void SET_COLUMN_Dynamic_Stepping_with_Memoization(size_t input_index_, 
                                                          NestedMapType* memoized_table_);

        /**
         * @brief Simulates the RESET operation (i.e, write logic 0) on a column in the crossbar array without dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         */
        void RESET_COLUMN(size_t input_index_);

        /**
         * @brief Simulates the RESET operation (i.e, write logic 0) on all columns in the crossbar array simultaneously without dynamic stepping
         */
        void RESET_ALL_COLUMNS();

        /**
         * @brief Simulates the RESET operation (i.e, write logic 0) on a column in the crossbar array with dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         */
        void RESET_COLUMN_Dynamic_Stepping(size_t input_index_);

        /**
         * @brief Simulates the RESET operation (i.e, write logic 0) on a column in the crossbar array simultaneously with memoization without dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         * @param memoized_table_ Pointer to the memoized table
         */
        void RESET_COLUMN_Memoization(size_t input_index_, 
                                      NestedMapType* memoized_table_);

        /**
         * @brief Simulates the RESET operation (i.e, write logic 0) on a column in the crossbar array simultaneously with memoization with dynamic stepping
         * 
         * @param input_index_ Index of the column in the crossbar array
         * @param memoized_table_ Pointer to the memoized table
         */
        void RESET_COLUMN_Dynamic_Stepping_with_Memoization(size_t input_index_, 
                                                            NestedMapType* memoized_table_);

        /**
         * @brief Simulates the MAGIC NOR operation between two input columns and one output column without dynamic time stepping
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param perform_set_ `true` if you want to simulate SET operation on the output column before simulating MAGIC NOR
         */
        void MAGIC_NOR(size_t input_1_index_, 
                       size_t input_2_index_, 
                       size_t output_index_,
                       bool perform_set_);

        /**
         * @brief Simulates the MAGIC NOR operation between two input columns and one output column with dynamic time stepping
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param perform_set_ `true` if you want to simulate SET operation on the output column before simulating MAGIC NOR
         */
        void MAGIC_NOR_Dynamic_Stepping(size_t input_1_index_, 
                                        size_t input_2_index_, 
                                        size_t output_index_,
                                        bool perform_set_);

        /**
         * @brief Simulates the MAGIC NOR operation between two input columns and one output column without dynamic time stepping with memoization
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param memoized_table_ Pointer to the memoized table
         * @param perform_set_ `true` if you want to simulate SET operation on the output column before simulating MAGIC NOR
         */
        void MAGIC_NOR_Memoization(size_t input_1_index_, 
                                   size_t input_2_index_, 
                                   size_t output_index_,
                                   NestedMapType* memoized_table_,
                                   bool perform_set_);

        /**
         * @brief Simulates the MAGIC NOR operation between two input columns and one output column with dynamic time stepping with memoization
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param memoized_table_ Pointer to the memoized table
         * @param perform_set_ `true` if you want to simulate SET operation on the output column before simulating MAGIC NOR
         */
        void MAGIC_NOR_Dynamic_Stepping_with_Memoization(size_t input_1_index_, 
                                                         size_t input_2_index_, 
                                                         size_t output_index_,
                                                         NestedMapType* memoized_table_,
                                                         bool perform_set_);  
        
        /**
         * @brief Simulates the OSCAR OR operation between two columns without dynamic time stepping
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column which will be overwritten with the output value
         */
        void OSCAR_OR(size_t input_1_index_, 
                      size_t input_2_index_);

        /**
         * @brief Simulates the OSCAR OR operation between two columns with dynamic time stepping
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column which will be overwritten with the output value
         */
        void OSCAR_OR_Dynamic_Stepping(size_t input_1_index_, 
                                       size_t input_2_index_);

        /**
         * @brief Simulates the OSCAR NOR operation between two input columns, one output column and one load column without dynamic time stepping
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR(size_t input_1_index_, 
                       size_t input_2_index_, 
                       size_t output_index_,
                       size_t load_index_,
                       bool perform_reset_);

        /**
         * @brief Simulates the OSCAR NOR operation between two input columns, one output column and one load column with dynamic time stepping
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Dynamic_Stepping(size_t input_1_index_, 
                                        size_t input_2_index_, 
                                        size_t output_index_,
                                        size_t load_index_,
                                        bool perform_reset_);

        /**
         * @brief Simulates the OSCAR NOR operation between two input columns, one output column and one load column without dynamic time stepping with memoization
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Memoization(size_t input_1_index_, 
                                   size_t input_2_index_, 
                                   size_t output_index_,
                                   size_t load_index_,
                                   NestedMapType* memoized_table_,
                                   bool perform_reset_);
        
        /**
         * @brief Simulates the OSCAR NOR operation between two input columns, one output column and one load column with dynamic time stepping with memoization
         * 
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Dynamic_Stepping_with_Memoization(size_t input_1_index_, 
                                                         size_t input_2_index_, 
                                                         size_t output_index_,
                                                         size_t load_index_,
                                                         NestedMapType* memoized_table_,
                                                         bool perform_reset_);

        /**
         * @brief Simulates the OSCAR NOR operation without dynamic time stepping using the voltage tuning methodology proposed in the MASTODON paper 
         * 
         * This functions uses the average value of the V_SET for the input and output columns in order to calibrate V_OSCAR.
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Voltage_Tuning_Using_Average(size_t input_1_index_, 
                                                    size_t input_2_index_, 
                                                    size_t output_index_, 
                                                    size_t load_index_, 
                                                    bool perform_reset_);

        /**
         * @brief Simulates the OSCAR NOR operation with dynamic time stepping using the voltage tuning methodology proposed in the MASTODON paper 
         * 
         * This functions uses the average value of the V_SET for the input and output columns in order to calibrate V_OSCAR.
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Voltage_Tuning_Using_Average_Dynamic_Stepping(size_t input_1_index_, 
                                                                     size_t input_2_index_, 
                                                                     size_t output_index_, 
                                                                     size_t load_index_, 
                                                                     bool perform_reset_);

        /**
         * @brief Simulates the OSCAR NOR operation with dynamic time stepping using the voltage tuning methodology proposed in the MASTODON paper 
         * 
         * This functions uses the minimum value of V_SET for the input columns and average value of V_SET for the output column in order to calibrate V_OSCAR.
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Voltage_Tuning_Using_Minimum_Dynamic_Stepping(size_t input_1_index_, 
                                                                     size_t input_2_index_, 
                                                                     size_t output_index_, 
                                                                     size_t load_index_, 
                                                                     bool perform_reset_);

        /**
         * @brief Simulates the OSCAR NOR operation with dynamic time stepping using the voltage tuning methodology proposed in the MASTODON paper 
         * 
         * This functions uses the maximum value of V_SET for the input columns and average value of V_SET for the output column in order to calibrate V_OSCAR.
         * @param input_1_index_ Index of the first input column
         * @param input_2_index_ Index of the second input column
         * @param output_index_ Index of the output column
         * @param load_index_ Index of the load column
         * @param perform_reset_ `true` if you want to simulate RESET operation on the output column before simulating OSCAR NOR
         */
        void OSCAR_NOR_Voltage_Tuning_Using_Maximum_Dynamic_Stepping(size_t input_1_index_, 
                                                                     size_t input_2_index_, 
                                                                     size_t output_index_, 
                                                                     size_t load_index_, 
                                                                     bool perform_reset_);

        void MAGIC_MAJ(size_t input_1_index_,
                       size_t input_2_index_,
                       size_t input_3_index_,
                       size_t output_index_);

        void MAGIC_MAJ_Dynamic_Stepping(size_t input_1_index_,
                                        size_t input_2_index_,
                                        size_t input_3_index_,
                                        size_t output_index_);

        void OSCAR_MAJ(size_t input_1_index_, 
                                size_t input_2_index_, 
                                size_t input_3_index_,
                                size_t output_index_,
                                size_t load_index_);

        void OSCAR_MAJ_Dynamic_Stepping(size_t input_1_index_, 
                                       size_t input_2_index_, 
                                       size_t input_3_index_,
                                       size_t output_index_,
                                       size_t load_index_);
};