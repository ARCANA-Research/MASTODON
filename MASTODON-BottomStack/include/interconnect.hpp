#pragma once

#include <iostream>
#include <cmath>
#include <vector>
#include <algorithm>

/**
 * @brief Interconnect class defines the behavior of wires in a crossbar array including the wire parasitic resistance and capacitance.
 * 
 */
class Interconnect
{
    public:
        /// @brief Holds the voltage at each of the nodes in the bitlines
        std::vector<std::vector<double>> bitline_node_voltages;
        /// @brief Holds the voltage at each of the nodes in the wordlines
        std::vector<std::vector<double>> wordline_node_voltages;
        /// @brief Change in voltage at each of the nodes in the bitlines
        std::vector<std::vector<double>> bitline_node_voltage_changes;
        /// @brief Change in voltage at each of the nodes in the wordlines
        std::vector<std::vector<double>> wordline_node_voltage_changes;
        /// @brief Voltage drop across the bitline wire segment
        std::vector<std::vector<double>> bitline_segment_voltages;
        /// @brief Voltage drop across the wordline wire segment
        std::vector<std::vector<double>> wordline_segment_voltages;

        /**
         * @brief Construct a new Interconnect object
         * 
         * @param num_wordlines_ Number of wordlines in a crossbar array
         * @param num_bitlines_ Number of bitlines in a crossbar array
         * @param R_ Wire's parasitic resistance
         * @param C_ Wire's parasitic capacitance
         * @param R_off_ Off resistance of the selector
         */
        Interconnect(size_t num_wordlines_ = 2, size_t num_bitlines_ = 2, double R_ = 0.2, double C_ = 1e-15, double R_off_ = 1e10);

        /**
         * @brief Update the voltages at every node along each of the bitlines
         * 
         * @param bitline_input_voltages_ Applied voltage at each of the bitlines
         * @param step_sizes_ Step size used to update each cell connected at the bitline node
         * @param device_resistances_ Resistance of each device in the crossbar array
         * @param update_node_voltage_ 2D vector representing whether to update the voltage at the bitline node or not
         * @param selector_ 2D vector representing whether the selector is on/off for each cell in the crossbar array
         */
        void update_bitline_node_voltages(const std::vector<double>& bitline_input_voltages_,
                                          const std::vector<std::vector<double>>& step_sizes_,
                                          const std::vector<std::vector<double>>& device_resistances_,
                                          const std::vector<std::vector<bool>>& update_node_voltage_,
                                          const std::vector<std::vector<bool>>& selector_);

        /**
         * @brief Update the voltages at every node along each of the wordlines
         * 
         * @param wordline_input_voltages_ Applied voltage at each of the wordlines
         * @param step_sizes_ Step size used to update each cell connected at the bitline node
         * @param device_resistances_ Resistance of each device in the crossbar array
         * @param update_node_voltage_ 2D vector representing whether to update the voltage at the wordline node or not
         * @param selector_ 2D vector representing whether the selector is on/off for each cell in the crossbar array
         */
        void update_wordline_node_voltages(const std::vector<double>& wordline_input_voltages_,
                                           const std::vector<std::vector<double>>& step_sizes_,
                                           const std::vector<std::vector<double>>& device_resistances_,
                                           const std::vector<std::vector<bool>>& update_node_voltage_,
                                           const std::vector<std::vector<bool>>& selector_);

    private:
        /// @brief Number of wordlines in a crossbar array
        size_t num_wordlines;
        /// @brief Number of bitlines in a crossbar array 
        size_t num_bitlines;
        /// @brief Wire's parasitic resistance
        double R;
        /// @brief Wire's parasitic capacitance
        double C;
        /// @brief Off resistance of the selector used in Cell
        double R_off;
        /// @brief 1D vector to hold matrix B for bitline nodes
        std::vector<double> B_BL;
        /// @brief 1D vector to hold matrix B for wordline nodes
        std::vector<double> B_WL;
        /// @brief 1D vector to hold the lower diagonal of the LHS matrix A for the Thomas algorithm
        std::vector<double> lower_diagonal;
        /// @brief 1D vector to hold the main diagonal of the LHS matrix A for the Thomas algorithm
        std::vector<double> main_diagonal;
        /// @brief 1D vector to hold the upper diagonal of the LHS matrix A for the Thomas algorithm
        std::vector<double> upper_diagonal;
        /// @brief 1D vector to hold the RHS matrix D for the Thomas algorithm
        std::vector<double> RHS;
        /// @brief 1D vector to hold the solution vector x for the Thomas algorithm
        std::vector<double> solution;
        /// @brief 1D vector to hold c' for the Thomas algorithm
        std::vector<double> c_prime;
        /// @brief 1D vector to hold d' for the Thomas algorithm
        std::vector<double> d_prime;
        /**
         * @brief Solve a tridiagonal system of equations (Ax = D) using Thomas algorithm where A is a trigonal 2D matrix
         * 
         * @param n_ Size of the system of equations
         */
        void thomas_algorithm(size_t n_);
};