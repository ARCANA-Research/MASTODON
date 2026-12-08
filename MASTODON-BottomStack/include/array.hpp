#pragma once

#include <iostream>
#include <vector>
#include <iomanip>
#include <algorithm>

#include "interconnect.hpp"
#include "cell.hpp"

/**
 * @brief Voltage applied to a bitline or wordline terminal of a crossbar array: a value in volts or floating 
 */
struct Voltage
{
    /// @brief Applied voltage (V)
    double value;
    /// @brief `true` if the voltage is floating; `false` otherwise
    bool is_floating;

    Voltage(double value_ = 0.0) : value(value_), is_floating(false) {}
    /// @brief A floating terminal
    static Voltage floating()
    {
        Voltage v;
        v.is_floating = true;
        return v;
    }
};

class Array
{
    public:
        /// @brief 2D vector to hold pointer to each cell in the crossbar array
        std::vector<std::vector<Cell*>> cells;

        /**
         * @brief Construct a new Array object
         * 
         * @param num_wordlines_ Number of wordlines in a crossbar array
         * @param num_bitlines_ Number of bitlines in a crossbar array
         * @param R_ Wire's parasitic resistance
         * @param C_ Wire's parasitic capacitance
         * @param R_off_ Off resistance of the selector
         * @param interconnect_ Pointer to Interconnect object
         * @param base_step_size_ Base step size of the simulation
         * @param initial_states_ Initial state of each device in the crossbar array
         * @param memory_type_ Underlying memory technology of the crossbar array
         * @param seeds_ 2D vector representing the seed value used for device variation
         * @param enable_variation_ `true` if you want to enable device variation; `false` otherwise
         * @param set_CV_ CV in device's SET process (`V_SET`, `R_LRS`, etc)
         * @param reset_CV_ CV in device's RESET process (`V_RESET`, `R_HRS`, etc)
         */
        Array(size_t num_wordlines_ = 2, 
              size_t num_bitlines_ = 2, 
              double R_ = 0.2, 
              double C_ = 1e-15, 
              double R_off_ = 1e10, 
              Interconnect* interconnect_ = nullptr, 
              double base_step_size_ = 1e-12, 
              const std::vector<std::vector<double>>& initial_states_ = {{0.0, 0.0}, {0.0, 0.0}}, 
              std::string memory_type_ = "ReRAM", 
              const std::vector<std::vector<int>>& seeds_ = {{1, 2}, {3, 4}}, 
              bool enable_variation_ = false,
              double set_CV_ = 0.0,
              double reset_CV_ = 0.0);
              
        /**
         * @brief Destroy the Array object
         */
        ~Array();

        /**
         * @brief Simulate the Array object and the underlying cells for one time step without dynamic time stepping
         * 
         * @param bitline_input_voltages_ Applied voltage at the input bitline terminals
         * @param wordline_input_voltages_ Applied voltage at the input wordline terminals
         * @param selector_ 2D vector representing the status (enable/disable) of the selector for each cell
         */
        void simulate(const std::vector<Voltage>& bitline_input_voltages_, 
                      const std::vector<Voltage>& wordline_input_voltages_, 
                      const std::vector<std::vector<bool>>& selector_);

        /**
         * @brief Simulate the Array object and the underlying cells for one time step using dynamic time stepping
         * 
         * @param bitline_input_voltages_ Applied voltage at the input bitline terminals
         * @param wordline_input_voltages_ Applied voltage at the input wordline terminals
         * @param selector_ 2D vector representing the status (enable/disable) of the selector for each cell
         * @param cycle_time_ Cycle time defined as the time for which the input bitline and wordline voltages are applied
         * @param factor_ Multiplicative factor used to increase the step size
         * @param max_step_size_ Upper limit on the step size
         * @param epsilon_ Epsilon value used to decide when to increase the step size
         */
        void simulate_dynamic_stepping(const std::vector<Voltage>& bitline_input_voltages_, 
                                       const std::vector<Voltage>& wordline_input_voltages_, 
                                       const std::vector<std::vector<bool>>& selector_,
                                       double cycle_time_, 
                                       double factor_, 
                                       double max_step_size_, 
                                       double epsilon_);

        /**
         * @brief Get a state of each cell in the crossbar array
         * 
         * @return `std::vector<std::vector<double>>` containing the state of each cell in the crossbar array
         */
        std::vector<std::vector<double>> get_states();

        /**
         * @brief Get the total energy of the crossbar array after simulating it
         * 
         * @return `double` representing the total energy of the crossbar array
         */
        double get_energy();

        /**
         * @brief Get the row-wise energy of the crossbar array
         * 
         * @return `std::vector<double>` representing the energy of each row of the crossbar array 
         */
        std::vector<double> get_row_wise_energy();

        /**
         * @brief Get a 2D vector representing which cells have crossed the threshold for the given operation
         * 
         * @param threshold_ Threshold to be used to check if a device passes the threshold condition or not
         * @param operation_ Operation that is being simulated and checked for
         * @return `std::vector<std::vector<bool>>` representing which cells have crossed the threshold for the given operation 
         */
        std::vector<std::vector<bool>> get_passing_threshold(double threshold_, std::string operation_);

        /**
         * @brief Get a particular device's current
         * 
         * @param r_ Wordline index
         * @param c_ Bitline index
         * @return `double` representing the device's current 
         */
        double get_device_current(size_t r_, size_t c_);

        /**
         * @brief Get a particular bitline's current
         * 
         * @param c_ Bitline index
         * @return `double` representing the bitline's current 
         */
        double get_bitline_current(size_t c_);

        /**
         * @brief Get a particular wordline's current
         * 
         * @param r_ Wordline index
         * @return `double` representing the wordline's current 
         */
        double get_wordline_current(size_t r_);

    private:
        /// @brief Number of wordlines in a crossbar array
        size_t num_wordlines;
        /// @brief Number of bitlines in a crossbar array
        size_t num_bitlines;
        /// @brief Wire's parasitic resistance
        double R;
        /// @brief Wire's parasitic capacitance
        double C;
        /// @brief Off resistance of the selector
        double R_off;
        /// @brief Pointer to Interconnect object
        Interconnect* interconnect;
        /// @brief Base step size of the simulation
        double base_step_size;
        /// @brief State of each cell in the crossbar array
        std::vector<std::vector<double>> states;
        /// @brief Energy of the crossbar array
        double array_energy;
        /// @brief Total simulation time since the creation of Array object
        std::vector<std::vector<double>> total_time;
        /// @brief Energy of each cell in the crossbar array
        std::vector<std::vector<double>> cells_energy;
        /// @brief Energy of each row in the crossbar array
        std::vector<double> row_wise_energy;
        /// @brief Resistance of each device inside each cell in the crossbar array
        std::vector<std::vector<double>> device_resistances;
        /// @brief Current flowing through each wordline in the crossbar array
        std::vector<double> wordline_currents;
        /// @brief Current flowing through each bitline in the crossbar array
        std::vector<double> bitline_currents;
        /// @brief Current flowing through each device in the crossbar array
        std::vector<std::vector<double>> device_currents;
        /// @brief Step size of every cell
        std::vector<std::vector<double>> step_sizes;
        /// @brief Simulate cell flag for every cell in the crossbar array
        std::vector<std::vector<bool>> simulate_cells;
        /// @brief Bitline input voltages in double format
        std::vector<double> bitline_input_voltages_double;
        /// @brief Wordline input voltages in double format
        std::vector<double> wordline_input_voltages_double;

        /**
         * @brief Calculates the voltage at the floating wordline
         * 
         * @param resistances_ Resistance of each device in the floating wordline
         * @param bitline_node_voltages_ Voltage at each bitline node in the floating wordline
         * @param selector_ State of each selector in the floating wordline
         * @return double representing the voltage value of the floating wordline
         */
        double calculate_floating_wordline_voltage(const std::vector<double>& resistances_, 
                                                   const std::vector<double>& bitline_node_voltages_, 
                                                   const std::vector<bool>& selector_);
};