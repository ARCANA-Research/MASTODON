#pragma once

#include <cstddef>
#include <string>

/**
 * @brief Every simulation parameter, parsed and checked once from a config file
 */
struct SimConfig
{
    // Array
    std::string memory_type;
    size_t num_rows, num_cols, num_imm;
    double R_wire, C_wire, R_off, R_HRS, R_LRS;

    // Voltages
    double V_SET, V_RESET, V_READ, V_GND;
    double V_MAGIC, V_OSCAR, V_DELTA, V_MAJ, V_OUT;
    double V_ISO_SET, V_ISO_RESET, V_ISO_MAGIC, V_ISO_OSCAR;

    // Timing
    double cycle_time, reset_cycle_time, base_step_size, max_step_size;

    // Dynamic stepping
    bool enable_dynamic_stepping;
    double factor, epsilon;

    // Memoization
    bool enable_memoization;
    int precision, num_bins_rows, num_bins_iso_cells, num_bins_state, memoization_threshold;

    // Device variation
    bool enable_device_variation;
    double set_CV, reset_CV;

    // Voltage tuning
    bool enable_column_specific_voltages;
    double V_LOGIC_V_SET_ratio;
    size_t subarray_size;

    // Yield
    bool enable_calculate_yield;
    double print_yield_interval;
    std::string operation;
    double state_threshold;

    // Experiment-level settings
    std::string logic_family;
    int num_tiles, num_pipelines, num_cycles;

    /// @brief Parses and validates a config file; exits listing every error if the file is invalid
    static SimConfig load(const std::string& path_);
};
