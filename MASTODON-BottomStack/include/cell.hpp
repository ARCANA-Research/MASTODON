#pragma once

#include <iostream>
#include <cmath>
#include <vector>
#include <string>

#include "selected_device_models.hpp"

/// @brief Result of simulating a cell for one time step, containing the device's state, the current through the device, and the device's resistance
struct CellResult
{
    /// @brief State of the device after simulating for one time step
    double state;
    /// @brief Current through the device during the time step
    double current;
    /// @brief Resistance of the device after simulating for one time step
    double resistance;
};

/**
 * @brief Cell defines the behavior of a memory cell including the underlying memory device
 */
class Cell
{
    public:
        /// @brief Vector to hold all ReRAM devices in a cell
        std::vector<Device_ReRAM*> devices_ReRAM;
        /// @brief Vector to hold all MTJ devices in a cell
        std::vector<Device_MTJ*> devices_MTJ;
        /// @brief Vector to hold all PCM devices in a cell
        std::vector<Device_PCM*> devices_PCM;

        /**
         * @brief Construct a new Cell object
         * 
         * @param initial_state_ Initial state of the device
         * @param R_wire_ Wire's parasitic resistance
         * @param C_wire_ Wire's parasitic capacitance
         * @param R_off_ Off resistance of the selector
         * @param memory_type_ Type of memory the cell comprises of
         * @param seed_ Seed for the generator used for device variation
         * @param enable_device_variation_ `true` if you want to enable device variation, `false` otherwise
         * @param set_CV_ CV in device's SET process (`V_SET`, `R_LRS`, etc)
         * @param reset_CV_ CV in device's RESET process (`V_RESET`, `R_HRS`, etc)
         */
        Cell(double initial_state_ = 0, 
             double R_off_ = 1e10, 
             std::string memory_type_ = "ReRAM", 
             int seed_ = 0, 
             bool enable_device_variation_ = false, 
             double set_CV_ = 0.0, 
             double reset_CV_ = 0.0);

        /**
         * @brief Destroy the Cell object
         */
        ~Cell();

        /**
         * @brief Simulate the Cell object and the underlying device for one time step
         * 
         * @param bitline_input_ Voltage to be applied at the terminal of the cell connected to the bitline
         * @param wordline_input_ Voltage to be applied at the terminal of the cell connected to the wordline
         * @param current_time_ Current simulation time (in seconds)
         * @param step_size_ Step size to be used for advancing the simulation of the cell
         * @param initial_step_ `true` if the Cell is being simualated for the first time; `false` thereafter
         * @param selector_ `true` if selector is turned on; `false` otherwise
         * @return `CellResult` Returns a struct containing the device's state, the current through the device, and the device's resistance
         */
        CellResult simulate(double bitline_input_, double wordline_input_, double current_time_, double step_size_, bool initial_step_, bool selector_);

        /**
         * @brief Calls pass_threshold function of the underlying device and check if the device's state is above/below the threshold based on the operation being simulated
         * 
         * @param threshold_ Threshold to be used to check if a device passes the threshold condition or not
         * @param operation_ Operation that is being simulated and checked for
         * @return `true` If the device has crossed the threshold for the given operation, `false` if the devie has not crossed the threshold for the given operation
         */
        bool get_passing_threshold(double threshold_, std::string operation_);

    private:
        /// @brief Off resistance of the selector device
        double R_off;
        /// @brief Type of memory device ("MTJ", "ReRAM", or "PCM")
        std::string memory_type;
        /// @brief Seed for the generator used for device variation
        int seed;
        /// @brief `true` if you want to enable device variation, `false` otherwise
        bool enable_device_variation;
        /// @brief Coefficient of variation (CV) in device's SET process (V_SET, R_LRS, etc) 
        double set_CV;
        /// @brief Coefficient of variation (CV) in device's RESET process (V_RESET, R_HRS, etc)
        double reset_CV;
};