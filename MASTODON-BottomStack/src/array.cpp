#include <vector>

#include "../include/array.hpp"

Array::Array(size_t num_wordlines_, 
             size_t num_bitlines_, 
             double R_, 
             double C_,
             double R_off_,
             Interconnect* interconnect_,
             double base_step_size_, 
             const vector<vector<double>>& initial_states_,
             string memory_type_,
             const vector<vector<int>>& seeds_,
             bool enable_variation_,
             double set_CV_,
             double reset_CV_) : 
             num_wordlines(num_wordlines_),
             num_bitlines(num_bitlines_),
             R(R_),
             C(C_),
             R_off(R_off_),
             interconnect(interconnect_),
             base_step_size(base_step_size_),
             states(initial_states_)
{
    this->total_time = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->cells_energy = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->row_wise_energy = vector<double>(this->num_wordlines, 0);
    this->bitline_currents = vector<double>(this->num_bitlines, 0);
    this->wordline_currents = vector<double>(this->num_wordlines, 0);
    this->array_energy = 0;

    this->device_resistances = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    this->device_currents = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));

    this->step_sizes = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, this->base_step_size));
    this->simulate_cells = vector<vector<bool>>(this->num_wordlines, vector<bool>(this->num_bitlines, true));
    this->bitline_input_voltages_double = vector<double>(this->num_bitlines, 0);
    this->wordline_input_voltages_double = vector<double>(this->num_wordlines, 0);

    // Initializing array
    for (size_t r = 0; r < this->num_wordlines; r += 1)
    {
        vector<Cell*> cells_in_a_row;
        for (size_t c = 0; c < this->num_bitlines; c += 1)
        {
            Cell* cell = new Cell(this->states[r][c], this->R_off, memory_type_, seeds_[r][c], enable_variation_, set_CV_, reset_CV_);
            this->total_time[r][c] += this->base_step_size; 
            CellResult result = cell->simulate(0.01, 0, this->total_time[r][c], this->base_step_size, true, true);
            this->device_currents[r][c] = result.current;
            this->device_resistances[r][c] = result.resistance;
            cells_in_a_row.push_back(cell);
        }
        this->cells.push_back(cells_in_a_row);
    }
}

Array::~Array() 
{
    for (size_t r = 0; r < this->cells.size(); r++) 
    {
        for (size_t c = 0; c < this->cells[r].size(); c++) 
            delete this->cells[r][c];
    }
    this->cells.clear();    
}

void Array::simulate(const vector<Voltage>& bitline_input_voltages_, 
                     const vector<Voltage>& wordline_input_voltages_,
                     const vector<vector<bool>>& selector_)
{
    fill(this->bitline_currents.begin(), this->bitline_currents.end(), 0.0);
    fill(this->wordline_currents.begin(), this->wordline_currents.end(), 0.0);

    //Convert the input bitline voltages from string to double
    for (size_t c = 0; c < this->num_bitlines; c++)
        this->bitline_input_voltages_double[c] = bitline_input_voltages_[c].value;

    this->interconnect->update_bitline_node_voltages(this->bitline_input_voltages_double, this->step_sizes, this->device_resistances, this->simulate_cells, selector_);
        
    //Convert the input wordline voltages from string to double
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        if (wordline_input_voltages_[r].is_floating)
            this->wordline_input_voltages_double[r] = this->calculate_floating_wordline_voltage(this->device_resistances[r], this->interconnect->bitline_node_voltages[r], selector_[r]);
        else
            this->wordline_input_voltages_double[r] = wordline_input_voltages_[r].value;
    }

    this->interconnect->update_wordline_node_voltages(this->wordline_input_voltages_double, this->step_sizes, this->device_resistances, this->simulate_cells, selector_);

    //Traverse through each wordline of the tile
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        //Traverse through each bitline of the wordline
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            this->total_time[r][c] += this->step_sizes[r][c];
            CellResult result = this->cells[r][c]->simulate(this->interconnect->bitline_node_voltages[r][c], this->interconnect->wordline_node_voltages[r][c], this->total_time[r][c], this->step_sizes[r][c], false, selector_[r][c]);

            // Calculate the energy consumed by the cell (parasitic resistor, capacitor and device)
            double device_energy, resistor_energy, capacitor_energy;
            // Device energy (trapezoid rule)
            double cell_voltage = abs(this->interconnect->bitline_node_voltages[r][c] - this->interconnect->wordline_node_voltages[r][c]);
            double power_end = abs(result.current) * cell_voltage;
            double power_start = power_end; // Unselected cells conduct through R_off, which does not change
            if (selector_[r][c])
                power_start = pow(cell_voltage, 2) / this->device_resistances[r][c]; // device_resistances still holds the previous step's resistance
            device_energy = 0.5 * (power_start + power_end) * this->step_sizes[r][c];
            capacitor_energy = this->C * (this->interconnect->bitline_node_voltages[r][c] * this->interconnect->bitline_node_voltage_changes[r][c] + this->interconnect->wordline_node_voltages[r][c] * this->interconnect->wordline_node_voltage_changes[r][c]);
            resistor_energy = ((pow(this->interconnect->bitline_segment_voltages[r][c],2) + pow(this->interconnect->wordline_segment_voltages[r][c],2))/this->R)*this->step_sizes[r][c];

            this->cells_energy[r][c] += device_energy + resistor_energy + capacitor_energy;
            this->states[r][c] = result.state;
            this->device_currents[r][c] = result.current;
            this->bitline_currents[c] += result.current;
            this->wordline_currents[r] += result.current;
            this->device_resistances[r][c] = result.resistance;
        }
    }
}

void Array::simulate_dynamic_stepping(const vector<Voltage>& bitline_input_voltages_, 
                                      const vector<Voltage>& wordline_input_voltages_,
                                      const vector<vector<bool>>& selector_,
                                      double cycle_time_,
                                      double factor_,
                                      double max_step_size_,
                                      double epsilon_)
{
    for (auto& row : this->step_sizes)
        fill(row.begin(), row.end(), this->base_step_size);
    for (auto& row : this->simulate_cells)
        fill(row.begin(), row.end(), true);

    vector<vector<double>> per_cycle_time = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));

    // Variables to store the previous states and first derivatives of the cells
    vector<vector<double>> previous_states = this->states;
    vector<vector<double>> states_first_deriv(this->num_wordlines, vector<double>(this->num_bitlines, 0));  
    vector<vector<double>> states_prev_first_deriv = states_first_deriv;

    // Variables to store the previous step's bitline voltage and its derivative 
    vector<vector<double>> previous_bitline_node_voltages = this->interconnect->bitline_node_voltages;
    vector<vector<double>> bitline_first_deriv(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    vector<vector<double>> bitline_prev_first_deriv = bitline_first_deriv;

    // Variables to store the previous step's wordline voltage and its derivative 
    vector<vector<double>> previous_wordline_node_voltages = this->interconnect->wordline_node_voltages;
    vector<vector<double>> wordline_first_deriv(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    vector<vector<double>> wordline_prev_first_deriv = wordline_first_deriv;

    double max_simulated_time = -1;
    double previous_completed_time = 0;
    int step = 0;
    bool simulate_array = true;

    vector<double> voltages, time_temp;

    //Convert the input bitline voltages from string to double
    for (size_t c = 0; c < this->num_bitlines; c++)
        this->bitline_input_voltages_double[c] = bitline_input_voltages_[c].value;

    while (simulate_array)
    {
        simulate_array = false;
        fill(this->bitline_currents.begin(), this->bitline_currents.end(), 0.0);
        fill(this->wordline_currents.begin(), this->wordline_currents.end(), 0.0);

        this->interconnect->update_bitline_node_voltages(this->bitline_input_voltages_double, this->step_sizes, this->device_resistances, this->simulate_cells, selector_);

        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            if (wordline_input_voltages_[r].is_floating)
                this->wordline_input_voltages_double[r] = this->calculate_floating_wordline_voltage(this->device_resistances[r], this->interconnect->bitline_node_voltages[r], selector_[r]);
            else
                this->wordline_input_voltages_double[r] = wordline_input_voltages_[r].value;
        }

        this->interconnect->update_wordline_node_voltages(this->wordline_input_voltages_double, this->step_sizes, this->device_resistances, this->simulate_cells, selector_);

        //Traverse through each wordline of the tile
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            //Traverse through each bitline of the wordline
            for (size_t c = 0; c < this->num_bitlines; c++)
            {
                //Simulate cell
                if (this->simulate_cells[r][c])
                { 
                    this->total_time[r][c] += this->step_sizes[r][c];
                    per_cycle_time[r][c] += this->step_sizes[r][c];

                    CellResult result = this->cells[r][c]->simulate(this->interconnect->bitline_node_voltages[r][c], this->interconnect->wordline_node_voltages[r][c], this->total_time[r][c], this->step_sizes[r][c], false, selector_[r][c]);

                    if (per_cycle_time[r][c] > max_simulated_time)
                    {
                        max_simulated_time = per_cycle_time[r][c];
                    }
                        
                    // Calculate the energy consumed by the cell (parasitic capacitor and device). The wire energy is added once all cells are simulated
                    double device_energy, capacitor_energy;
                    // Device energy (trapezoid rule)
                    double cell_voltage = abs(this->interconnect->bitline_node_voltages[r][c] - this->interconnect->wordline_node_voltages[r][c]);
                    double power_end = abs(result.current) * cell_voltage;
                    double power_start = power_end; // Unselected cells conduct through R_off, which does not change
                    if (selector_[r][c])
                        power_start = pow(cell_voltage, 2) / this->device_resistances[r][c]; // device_resistances still holds the previous step's resistance
                    device_energy = 0.5 * (power_start + power_end) * this->step_sizes[r][c];
                    capacitor_energy = this->C * (this->interconnect->bitline_node_voltages[r][c] * this->interconnect->bitline_node_voltage_changes[r][c] + this->interconnect->wordline_node_voltages[r][c] * this->interconnect->wordline_node_voltage_changes[r][c]);
                    
                    this->cells_energy[r][c] += device_energy + capacitor_energy;
                    this->states[r][c] = result.state;
                    this->device_currents[r][c] = result.current;
                    this->device_resistances[r][c] = result.resistance;
                }
                this->bitline_currents[c] += this->device_currents[r][c];
                this->wordline_currents[r] += this->device_currents[r][c];
            }
        }
        double completed_time = per_cycle_time[0][0];
        for (const auto& row : per_cycle_time)
            completed_time = min(completed_time, *min_element(row.begin(), row.end()));
        double wire_time = completed_time - previous_completed_time;
        previous_completed_time = completed_time;
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            for (size_t c = 0; c < this->num_bitlines; c++)
            {
                this->cells_energy[r][c] += ((pow(this->interconnect->bitline_segment_voltages[r][c],2) + pow(this->interconnect->wordline_segment_voltages[r][c],2))/this->R)*wire_time;
            }
        }
        step++;

        // Check if all the cells have been simulated to the maximum simulated time. If yes, then all the cells are simulated in the next time step. If no, then only the cells that have not been simulated to the maximum simulated time are simulated in the next time step.
        bool all_times_equal = true;
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            for (size_t c = 0; c < this->num_bitlines; c++)
            {
                if (per_cycle_time[r][c] != max_simulated_time)
                {
                    all_times_equal = false;
                    break;
                }
            }
        }

        for (size_t r = 0; r < this->num_wordlines; r++)
        {        
            for (size_t c = 0; c < this->num_bitlines; c++)
            {    
                if (per_cycle_time[r][c] < cycle_time_)
                {
                    if (all_times_equal)
                    {
                        this->simulate_cells[r][c] = true;
                        simulate_array = true;
                    }
                    else
                    {
                        if (per_cycle_time[r][c] < max_simulated_time)
                        {
                            this->simulate_cells[r][c] = true;
                            simulate_array = true;
                        }
                        else
                            this->simulate_cells[r][c] = false;
                    }
                }
                else
                    this->simulate_cells[r][c] = false;

                // Dynamically adjusting the step size of the cell for next time step
                if (this->simulate_cells[r][c])
                {
                    if (step == 1)
                    {
                        states_first_deriv[r][c] = (this->states[r][c] - previous_states[r][c]); 
                        bitline_first_deriv[r][c] = (this->interconnect->bitline_node_voltages[r][c] - previous_bitline_node_voltages[r][c]); 
                        wordline_first_deriv[r][c] = (this->interconnect->wordline_node_voltages[r][c] - previous_wordline_node_voltages[r][c]); 
                    }
                    else if (step > 1)
                    {
                        states_first_deriv[r][c] = (this->states[r][c] - previous_states[r][c]); 
                        bitline_first_deriv[r][c] = (this->interconnect->bitline_node_voltages[r][c] - previous_bitline_node_voltages[r][c]);
                        wordline_first_deriv[r][c] = (this->interconnect->wordline_node_voltages[r][c] - previous_wordline_node_voltages[r][c]);

                        double states_second_deriv = (states_first_deriv[r][c] - states_prev_first_deriv[r][c]);
                        double bitline_second_deriv = (bitline_first_deriv[r][c] - bitline_prev_first_deriv[r][c]);
                        double wordline_second_deriv = (wordline_first_deriv[r][c] - wordline_prev_first_deriv[r][c]);

                        // Condition to increase the step size
                        if (abs(states_second_deriv) < epsilon_ && abs(bitline_second_deriv) < epsilon_ && abs(wordline_second_deriv) < epsilon_)
                        {
                            if (step_sizes[r][c] * factor_ > max_step_size_)
                            {
                                step_sizes[r][c] = max_step_size_;
                            }
                            else
                            {
                                step_sizes[r][c] *= factor_;
                            }
                        }
                        else
                        {
                            step_sizes[r][c] = this->base_step_size;
                        }

                        // If the step size is greater than the remaining time to simulate, then set the step size to the remaining time to simulate
                        if (per_cycle_time[r][c] + step_sizes[r][c] > cycle_time_)
                        {
                            step_sizes[r][c] = cycle_time_ - per_cycle_time[r][c];
                        }
                    }
                }
            }
        }
        previous_states = this->states;
        previous_bitline_node_voltages = this->interconnect->bitline_node_voltages;
        previous_wordline_node_voltages = this->interconnect->wordline_node_voltages;
        states_prev_first_deriv = states_first_deriv;
        bitline_prev_first_deriv = bitline_first_deriv;
        wordline_prev_first_deriv = wordline_first_deriv;
    }

    for (auto& row : this->step_sizes)
        fill(row.begin(), row.end(), this->base_step_size);
    for (auto& row : this->simulate_cells)
        fill(row.begin(), row.end(), true);
}

vector<vector<double>> Array::get_states()
{
    return this->states;
}

double Array::get_energy()
{
    this->array_energy = 0; // Reset total tile energy
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        this->row_wise_energy[r] = 0; // Reset row-wise energy for each row
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            this->array_energy += this->cells_energy[r][c];
            this->row_wise_energy[r] += this->cells_energy[r][c];
            this->cells_energy[r][c] = 0; // Reset cell energy after adding to tile energy
        }
    }
    return this->array_energy;
}

vector<double> Array::get_row_wise_energy()
{
    return this->row_wise_energy;
}

vector<vector<bool>> Array::get_passing_threshold(double threshold_, 
                                                  string operation_)
{
    vector<vector<bool>> passing_threshold = vector<vector<bool>>(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            passing_threshold[r][c] = this->cells[r][c]->get_passing_threshold(threshold_, operation_);
        }
    }
    return passing_threshold;
}

double Array::get_device_current(size_t r_,
                                 size_t c_)
{
    return this->device_currents[r_][c_];
}

double Array::get_bitline_current(size_t c_)
{
    return this->bitline_currents[c_];
}

double Array::get_wordline_current(size_t r_)
{
    return this->wordline_currents[r_];
}

double Array::calculate_floating_wordline_voltage(const vector<double>& resistances_, 
                                                  const vector<double>& bitline_node_voltages_,
                                                  const vector<bool>& selector_)
{
    double V_FLOAT = 0;
    double num = 0, den = 0;
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        if (selector_[c])
        {
            num += bitline_node_voltages_[c] / resistances_[c];
            den += 1 / resistances_[c];
        }
        else
        {
            num += bitline_node_voltages_[c] / this->R_off;
            den += 1 / this->R_off;
        }
    }

    V_FLOAT = num / den;
    return V_FLOAT;
}