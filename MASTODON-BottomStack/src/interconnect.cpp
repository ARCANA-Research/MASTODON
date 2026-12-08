#include <vector>

#include "../include/interconnect.hpp"

using namespace std;

Interconnect::Interconnect(size_t num_wordlines_,
                           size_t num_bitlines_,
                           double R_, 
                           double C_,
                           double R_off_) :
                           num_wordlines(num_wordlines_),
                           num_bitlines(num_bitlines_),
                           R(R_),
                           C(C_),
                           R_off(R_off_)
{
    this->B_BL = vector<double>(num_wordlines, 0);
    this->B_WL = vector<double>(num_bitlines, 0);

    this->B_BL[0] = 1/(this->R*this->C);
    this->B_WL[0] = 1/(this->R*this->C);

    this->bitline_node_voltages  = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->wordline_node_voltages = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->bitline_node_voltage_changes  = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->wordline_node_voltage_changes = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->bitline_segment_voltages      = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->wordline_segment_voltages     = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));

    size_t max_nodes     = max(this->num_wordlines, this->num_bitlines);
    this->lower_diagonal = vector<double>(max_nodes, 0);
    this->main_diagonal  = vector<double>(max_nodes, 0);
    this->upper_diagonal = vector<double>(max_nodes, 0);
    this->RHS            = vector<double>(max_nodes, 0);
    this->solution       = vector<double>(max_nodes, 0);
    this->c_prime        = vector<double>(max_nodes, 0);
    this->d_prime        = vector<double>(max_nodes, 0);
}

void Interconnect::thomas_algorithm(size_t n_)
{
    if (n_ == 1)
    {
        this->solution[0] = this->RHS[0]/this->main_diagonal[0];
        return;
    }

    this->c_prime[0] = this->upper_diagonal[0]/this->main_diagonal[0];
    this->d_prime[0] = this->RHS[0]/this->main_diagonal[0];
    for (size_t i = 1; i < n_; i++)
    {
        double denom = this->main_diagonal[i] - this->lower_diagonal[i-1]*this->c_prime[i-1];
        if (i < n_ - 1)
        {
            this->c_prime[i] = this->upper_diagonal[i]/denom;
        }
        this->d_prime[i] = (this->RHS[i] - this->lower_diagonal[i-1]*this->d_prime[i-1])/denom;
    }

    this->solution[n_-1] = this->d_prime[n_-1];
    for (int i = n_-2; i >= 0; i--)
    {
        this->solution[i] = this->d_prime[i] - this->c_prime[i]*this->solution[i+1];
    }

    return;
}

void Interconnect::update_bitline_node_voltages(const std::vector<double>& bitline_input_voltages_,
                                                const std::vector<std::vector<double>>& step_sizes_,
                                                const std::vector<std::vector<double>>& device_resistances_,
                                                const std::vector<std::vector<bool>>& update_node_voltage_,
                                                const std::vector<std::vector<bool>>& selector_)
{
    // Bitline interconnect network
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        // Solving the system of equations
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            double R_cell = selector_[r][c] ? device_resistances_[r][c] : this->R_off;
            double neighbors = (r < this->num_wordlines - 1) ? 2.0 : 1.0; // Number of neighboring nodes (2 for internal nodes, 1 for edge nodes)

            this->RHS[r] = this->bitline_node_voltages[r][c] + step_sizes_[r][c] * (this->B_BL[r] * bitline_input_voltages_[c] + this->wordline_node_voltages[r][c]/(R_cell*this->C));
            this->main_diagonal[r] = 1 - step_sizes_[r][c]*(-neighbors/(this->R*this->C) - 1/(R_cell*this->C));

            if (r > 0)
                this->lower_diagonal[r-1] = -step_sizes_[r][c]*1/(this->R*this->C);
            if (r < this->num_wordlines-1)
                this->upper_diagonal[r] = -step_sizes_[r][c]*1/(this->R*this->C);
        }
        
        this->thomas_algorithm(this->num_wordlines);

        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            this->bitline_segment_voltages[r][c] = this->solution[r] - ((r == 0) ? bitline_input_voltages_[c] : this->solution[r-1]);
            if (update_node_voltage_[r][c])
            {
                this->bitline_node_voltage_changes[r][c] = this->solution[r] - this->bitline_node_voltages[r][c];
                this->bitline_node_voltages[r][c] = this->solution[r];
            }
        }
    }
}

void Interconnect::update_wordline_node_voltages(const std::vector<double>& wordline_input_voltages_,
                                                 const std::vector<std::vector<double>>& step_sizes_,
                                                 const std::vector<std::vector<double>>& device_resistances_,
                                                 const std::vector<std::vector<bool>>& update_node_voltage_,
                                                 const std::vector<std::vector<bool>>& selector_)
{
    // Wordline interconnect network
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        // Solving the system of equations
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            double R_cell = selector_[r][c] ? device_resistances_[r][c] : this->R_off;
            double neighbors = (c < this->num_bitlines - 1) ? 2.0 : 1.0; // Number of neighboring nodes (2 for internal nodes, 1 for edge nodes)

            this->RHS[c] = this->wordline_node_voltages[r][c] + step_sizes_[r][c] * (this->B_WL[c] * wordline_input_voltages_[r] + this->bitline_node_voltages[r][c]/(R_cell*this->C));
            this->main_diagonal[c] = 1 - step_sizes_[r][c]*(-neighbors/(this->R*this->C) - 1/(R_cell*this->C));

            if (c > 0)
                this->lower_diagonal[c-1] = -step_sizes_[r][c]*1/(this->R*this->C);
            if (c < this->num_bitlines-1)
                this->upper_diagonal[c] = -step_sizes_[r][c]*1/(this->R*this->C);
        }

        this->thomas_algorithm(this->num_bitlines);

        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            this->wordline_segment_voltages[r][c] = this->solution[c] - ((c == 0) ? wordline_input_voltages_[r] : this->solution[c-1]);
            if (update_node_voltage_[r][c])
            {
                this->wordline_node_voltage_changes[r][c] = this->solution[c] - this->wordline_node_voltages[r][c];
                this->wordline_node_voltages[r][c] = this->solution[c];
            }
        }
    }
}