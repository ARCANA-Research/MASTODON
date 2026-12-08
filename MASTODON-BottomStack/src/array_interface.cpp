#include "../include/array_interface.hpp"

Array_Interface::Array_Interface(const string& config_file_addr_, 
                                 bool load_array_,
                                 int array_seed_)
{
    this->read_from_config(config_file_addr_);
    vector<vector<double>> initial_states(this->num_wordlines, vector<double>(this->num_bitlines, 0));
    
    // Generate a 2D array of random integers to be used as seed by each cell
    this->array_seed = array_seed_;
    std::seed_seq memo_seed{array_seed_, 1};        
    this->memo_generator.seed(memo_seed);
    std::mt19937 generator(this->array_seed);
    std::uniform_int_distribution<int> int_distribution;
    this->seeds = vector<vector<int>>(this->num_wordlines, vector<int>(this->num_bitlines, 0));
    
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            // Generate a random seed for each cells
            this->seeds[r][c] = int_distribution(generator);
        }
    }

    this->interconnect = new Interconnect(this->num_wordlines, this->num_bitlines, this->R_wire, this->C_wire, this->R_off);

    if (load_array_)
    {
        this->init_tile(initial_states);
    }
    else
    {
        this->array = nullptr;
        this->array_exists = false;
        this->array_states = initial_states;
    }

    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        this->sense_amps.push_back(new ReconfigSenseAmp(this->V_READ, this->R_LRS, this->R_HRS));
    }

    this->total_energy = 0;
    this->perCycle_rowWise_energy = vector<double>(this->num_wordlines, 0);
}

Array_Interface::~Array_Interface()
{
    delete this->array;
    delete this->interconnect;
    for (auto& sense_amp : this->sense_amps)
    {
        delete sense_amp;
    }
    this->sense_amps.clear();
    this->array = nullptr;
    this->array_exists = false;
}

void Array_Interface::delete_array()
{
    if (this->array != nullptr)
    {
        delete this->array;
        this->array = nullptr;
        this->array_exists = false;
    }
}

void Array_Interface::init_tile(const vector<vector<double>>& initial_states_)
{
    if (this->array_exists)
    {
        delete this->array;
        this->array = nullptr;
    }
    this->array = new Array(this->num_wordlines, this->num_bitlines, this->R_wire, this->C_wire, this->R_off, this->interconnect, this->base_step_size, initial_states_, this->memory_type, this->seeds, this->enable_device_variation, this->set_CV, this->reset_CV);
    this->array_states = initial_states_;
    this->array_exists = true;
}

void Array_Interface::read_from_config(const string& config_file_addr_)
{
    SimConfig config = SimConfig::load(config_file_addr_);

    this->memory_type = config.memory_type;
    this->num_wordlines = config.num_rows;
    this->num_bitlines = config.num_cols + config.num_imm;
    this->V_SET = config.V_SET;
    this->V_RESET = config.V_RESET;
    this->V_READ = config.V_READ;
    this->V_MAGIC = config.V_MAGIC;
    this->V_OSCAR = config.V_OSCAR;
    this->V_DELTA = config.V_DELTA;
    this->V_MAJ = config.V_MAJ;
    this->V_OUT = config.V_OUT;
    this->V_ISOLATE_SET = config.V_ISO_SET;
    this->V_ISOLATE_RESET = config.V_ISO_RESET;
    this->V_ISOLATE_MAGIC = config.V_ISO_MAGIC;
    this->V_ISOLATE_OSCAR = config.V_ISO_OSCAR;
    this->GND = config.V_GND;
    this->cycle_time = config.cycle_time;
    this->reset_cycle_time = config.reset_cycle_time;
    this->base_step_size = config.base_step_size;
    this->max_step_size = config.max_step_size;
    this->R_wire = config.R_wire;
    this->C_wire = config.C_wire;
    this->state_threshold = config.state_threshold;
    this->operation = config.operation;
    this->precision = config.precision;
    this->memoization_threshold = config.memoization_threshold;
    this->num_bins_rows = config.num_bins_rows;
    this->num_bins_iso_cells = config.num_bins_iso_cells;
    this->num_bins_state = config.num_bins_state;
    this->factor = config.factor;
    this->epsilon = config.epsilon;
    this->R_HRS = config.R_HRS;
    this->R_LRS = config.R_LRS;
    this->R_off = config.R_off;
    this->enable_device_variation = config.enable_device_variation;
    this->set_CV = config.set_CV;
    this->reset_CV = config.reset_CV;
    this->V_LOGIC_V_SET_ratio = config.V_LOGIC_V_SET_ratio;
    this->subarray_size = config.subarray_size;
    this->enable_calculate_yield = config.enable_calculate_yield;
    this->print_yield_interval = config.print_yield_interval;
}

void Array_Interface::update_parameters(size_t num_wordlines_, 
                                        size_t num_bitlines_,
                                        double V_OSCAR_, 
                                        double V_DELTA_, 
                                        double V_MAGIC_,
                                        double V_MAJ_,
                                        double V_OUT_)
{
    this->V_OSCAR = V_OSCAR_;
    this->V_DELTA = V_DELTA_;
    this->V_MAGIC = V_MAGIC_;
    this->V_MAJ = V_MAJ_;
    this->V_OUT = V_OUT_;
    
    // If dimensions changed, recreate interconnect
    if (this->num_wordlines != num_wordlines_ || this->num_bitlines != num_bitlines_)
    {
        this->delete_array();
        
        this->num_wordlines = num_wordlines_;
        this->num_bitlines = num_bitlines_;

        this->perCycle_rowWise_energy = vector<double>(this->num_wordlines, 0);
        
        // Recreate interconnect with new dimensions
        delete this->interconnect;
        this->interconnect = new Interconnect(this->num_wordlines, this->num_bitlines, this->R_wire, this->C_wire, this->R_off);
        
        // Resize internal data structures
        this->array_states = vector<vector<double>>(this->num_wordlines, vector<double>(this->num_bitlines, 0));
        this->seeds = vector<vector<int>>(this->num_wordlines, vector<int>(this->num_bitlines, 0));
        
        // Regenerate seeds for new array size
        std::mt19937 generator(this->array_seed);
        std::uniform_int_distribution<int> int_distribution;
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            for (size_t c = 0; c < this->num_bitlines; c++)
            {
                this->seeds[r][c] = int_distribution(generator);
            }
        }

        // Recreate sense amplifiers for new bitline count
        for (auto& sense_amp : this->sense_amps)
        {
            delete sense_amp; 
        }
        this->sense_amps.clear();
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            this->sense_amps.push_back(new ReconfigSenseAmp(this->V_READ, this->R_LRS, this->R_HRS));
        }
    }
}

bool Array_Interface::calculate_yield(double time_)
{
    int count = 0;
    bool crossed_99_99_percentage = false;

    vector<vector<bool>> passing_thresholds = this->array->get_passing_threshold(this->state_threshold, this->operation);
    // Check if all devices have passed the threshold
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        for (size_t c = 0; c < this->num_bitlines; c++)
        {
            if (passing_thresholds[r][c])
                count++;
        }
    }
    this->yield_count[time_] = count;

    // If 99.99% of the devices have passed the threshold, break the loop
    if (double(count) / double(this->num_wordlines * this->num_bitlines) >= 0.9999)
        crossed_99_99_percentage = true;

    // Use fmod for floating-point remainder check
    double time_in_ps = time_ * 1e12; // Convert time to picoseconds
    
    if (fmod(time_in_ps, this->print_yield_interval * 1e12) < this->base_step_size * 1e12)
    {
        // Print the yield count from the last time step to the current time step
        double starting_time = time_ - this->print_yield_interval;
        this->print_yield_count(starting_time);
    }

    return crossed_99_99_percentage;
}

vector<vector<double>> Array_Interface::get_states()
{
    return this->array_states;
}

void Array_Interface::set_states(const vector<vector<double>>& new_states_)
{
    this->array_states = new_states_;
}

double Array_Interface::get_energy()
{
    return this->total_energy;
}

string Array_Interface::roundToBin(double value_) 
{
    // Format the result with specified precision
    ostringstream result;
    result << fixed << setprecision(this->precision) << value_;

    return result.str();
}

std::pair<std::string, std::string> Array_Interface::split_scientific(double value_) 
{
    int exponent = 0;

    if (value_ != 0.0) {
        exponent = static_cast<int>(std::floor(std::log10(std::fabs(value_))));
    }

    double mantissa = value_ / std::pow(10, exponent);

    return {to_string(mantissa), to_string(exponent)};
}

vector<int> Array_Interface::WRITE_frequency(NestedMapType_WRITE* memoized_table_WRITE_, 
                                             const string& key1_, 
                                             const string& key2_, 
                                             const string& key3_)
{
    vector<int> f;
    for (size_t i = 1; i < (*memoized_table_WRITE_)[key1_][key2_][key3_].size(); i++)
    {
        f.push_back(stoi((*memoized_table_WRITE_)[key1_][key2_][key3_][i][1])); 
    }

    return f;
}

vector<int> Array_Interface::LOGIC_frequency(NestedMapType_LOGIC* memoised_table_LOGIC_, 
                                             const string& key1_, 
                                             const string& key2_, 
                                             const string& key3_, 
                                             const string& key4_)
{
    vector<int> f;
    for (size_t i = 1; i < (*memoised_table_LOGIC_)[key1_][key2_][key3_][key4_].size(); i++)
    {
        f.push_back(stoi((*memoised_table_LOGIC_)[key1_][key2_][key3_][key4_][i][3])); 
    }

    return f;
}

int Array_Interface::pick_weighted_memoization_index(const vector<int>& weights_) 
{
    discrete_distribution<> dist(weights_.begin(), weights_.end());
    return dist(this->memo_generator)+1; 
}

int Array_Interface::find_key_in_WRITE_memoized_table(NestedMapType_WRITE* memoized_table_WRITE_, 
                                                      const string& key1_, 
                                                      const string& key2_, 
                                                      const string& key3_,
                                                      const string value_)
{
    if (memoized_table_WRITE_ == nullptr)
        return -2;

    auto level1 = memoized_table_WRITE_->find(key1_);
    if (level1 == memoized_table_WRITE_->end())
        return -2;

    auto level2 = level1->second.find(key2_);
    if (level2 == level1->second.end())
        return -2;

    auto level3 = level2->second.find(key3_);
    if (level3 == level2->second.end())
        return -2;

    // All keys exist, now search for value
    const auto& vec = level3->second;
    for (size_t i = 1; i < vec.size(); ++i)
    {
        if (!vec[i].empty() && vec[i][0] == value_)
        {
            return static_cast<int>(i);
        }
    }

    return -1;  // Keys exist, but value not found
}

int Array_Interface::find_key_in_LOGIC_memoized_table(NestedMapType_LOGIC* memoized_table_LOGIC_,
                                                      const string& key1_, 
                                                      const string& key2_, 
                                                      const string& key3_,
                                                      const string& key4_,
                                                      const string input_1_,
                                                      const string input_2_,
                                                      const string output_)
{
    if (memoized_table_LOGIC_ == nullptr)
        return -2;

    auto level1 = memoized_table_LOGIC_->find(key1_);
    if (level1 == memoized_table_LOGIC_->end())
        return -2;

    auto level2 = level1->second.find(key2_);
    if (level2 == level1->second.end())
        return -2;

    auto level3 = level2->second.find(key3_);
    if (level3 == level2->second.end())
        return -2;

    auto level4 = level3->second.find(key4_);
    if (level4 == level3->second.end())
        return -2;

    // All keys exist, now search for value
    const auto& vec = level4->second;
    for (size_t i = 1; i < vec.size(); ++i)
    {
        if (!vec[i].empty() && vec[i][0] == input_1_ && vec[i][1] == input_2_ && vec[i][2] == output_)
            return static_cast<int>(i);
    }

    return -1;  // Keys exist, but value not found
}

double Array_Interface::generate_key(double value_,
                                     const std::string& type_)
{
    double key;
    if (type_ == "row")
    {
        int inc = static_cast<int>(ceil(static_cast<double>(this->num_wordlines)/static_cast<double>(this->num_bins_rows)));
        vector<double> keys;
        for (size_t r = 0; r < this->num_wordlines; r += inc)
        {
            if ((r + inc) < this->num_wordlines)
                keys.push_back((r + (r + inc - 1))/2);
            else
                keys.push_back((r + this->num_wordlines - 1)/2);
        }
        key = keys[static_cast<int>(value_/inc)];
    }
    else if (type_ == "state")
    {
        double inc = 1/static_cast<double>(this->num_bins_state);
        vector<double> keys;
        for (double s = 0; s <= 1 - inc; s += inc)
        {
            keys.push_back((s + (s + inc))/2);
        }
        if (value_ <= 0.05)
            key = 0.0;
        else if (value_ >= 0.95)
            key = 1.0;
        else
        {
            int idx = static_cast<int>(value_ / inc);
            if (idx >= static_cast<int>(keys.size()))
                idx = static_cast<int>(keys.size()) - 1;
            key = keys[idx];
        }
    }
    else if (type_ == "isolated_cells_rows")
    {
        int inc = static_cast<int>(ceil(static_cast<double>(this->num_bitlines-3)/static_cast<double>(this->num_bins_iso_cells)));
        vector<double> keys;
        for (size_t c = 0; c < this->num_bitlines-3; c += inc)
        {
            if ((c + inc) < (this->num_bitlines-3))
                keys.push_back((c + (c + inc - 1))/2);
            else
                keys.push_back((c + this->num_bitlines - 1)/2);
        }
        key = keys[static_cast<int>(value_/inc)];
    }
    else if (type_ == "isolated_cells_cols")
    {
        int inc = static_cast<int>(ceil(static_cast<double>(this->num_wordlines-1)/static_cast<double>(this->num_bins_iso_cells)));
        if (inc == 0)
            inc++;
        vector<double> keys;
        for (size_t r = 0; r < this->num_wordlines; r += inc)
        {
            if ((r + inc) < (this->num_wordlines-1))
                keys.push_back((r + (r + inc - 1))/2);
            else
                keys.push_back((r + this->num_wordlines - 1)/2);
        }
        key = keys[static_cast<int>(value_/inc)];
    }
    else
    {
        throw std::invalid_argument("Invalid type for generate_key function.");
    }
    return key;
}

vector<string> Array_Interface::get_binary_states()
{
    vector<string> states_binary;

    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        string col_states;
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            if (this->array_states[r][c] > this->state_threshold)
                col_states.push_back('1');
            else
                col_states.push_back('0');
        }
        states_binary.push_back(col_states);
    }

    return states_binary;
}


// ************************************************* READ ROW FUNCTIONS *************************************************

vector<int> Array_Interface::READ_ROW(size_t row_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->GND);
    V_WL[row_index_] = -this->V_READ;

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[row_index_][c] = true;
    }

    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Read the sense amps
    vector<int> read_values;
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        double I_sense = abs(this->array->get_bitline_current(c));
        int value = this->sense_amps[c]->simulate(I_sense, true, false, false, false, false, false);
        read_values.push_back(value);
    }

    // Delete the array to free memory
    this->delete_array();

    return read_values;
}


vector<int> Array_Interface::READ_ROW_Dynamic_Stepping(size_t row_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->GND);
    V_WL[row_index_] = -this->V_READ;

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[row_index_][c] = true;
    }

    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Read the sense amps
    vector<int> read_values;
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        double I_sense = abs(this->array->get_bitline_current(c));
        int value = this->sense_amps[c]->simulate(I_sense, true, false, false, false, false, false);
        read_values.push_back(value);
    }

    // Delete the array to free memory
    this->delete_array();

    return read_values;
}

// ************************************************* SET ROW FUNCTIONS *************************************************

void Array_Interface::SET_ROW(size_t row_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_SET);
    V_WL[row_index_] = -this->V_SET;

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[row_index_][c] = true;
    }

    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::SET_ROW_Dynamic_Stepping(size_t row_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_SET);
    V_WL[row_index_] = -this->V_SET;

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[row_index_][c] = true;
    }

    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}


// ************************************************* RESET ROW FUNCTIONS *************************************************

void Array_Interface::RESET_ROW(size_t row_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_RESET);
    V_WL[row_index_] = -this->V_RESET;

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[row_index_][c] = true;
    }

    double time = 0;

    while (time < this->reset_cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::RESET_ROW_Dynamic_Stepping(size_t row_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_RESET);
    V_WL[row_index_] = -this->V_RESET;

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[row_index_][c] = true;
    }

    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->reset_cycle_time, this->factor, this->max_step_size, this->epsilon);
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

// ************************************************* WRITE ROW FUNCTIONS *************************************************

void Array_Interface::WRITE_ROW(size_t row_index_, 
                                const vector<int>& write_state_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));

    // Write logic 1
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_SET);
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        if (write_state_[c] == 1)
        {
            V_BL[c] = this->GND;
            selector[row_index_][c] = true;
        }
    }
    vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_SET);
    V_WL[row_index_] = -this->V_SET;

    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Write logic 0
    selector = vector<vector<bool>>(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    V_BL = vector<Voltage>(this->num_bitlines, this->V_ISOLATE_RESET);
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        if (write_state_[c] == 0)
        {
            V_BL[c] = this->GND;
            selector[row_index_][c] = true;
        }
    }
    V_WL = vector<Voltage>(this->num_wordlines, this->V_ISOLATE_RESET);
    V_WL[row_index_] = -this->V_RESET;

    time = 0;

    while (time < this->reset_cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::WRITE_ROW_Dynamic_Stepping(size_t row_index_, 
                                                 const vector<int>& write_state_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));

    // Write logic 1
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_SET);
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        if (write_state_[c] == 1)
        {
            V_BL[c] = this->GND;
            selector[row_index_][c] = true;
        }
    }
    vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_SET);
    V_WL[row_index_] = -this->V_SET;

    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Write logic 0
    selector = vector<vector<bool>>(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    V_BL = vector<Voltage>(this->num_bitlines, this->V_ISOLATE_RESET);
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        if (write_state_[c] == 0)
        {
            V_BL[c] = this->GND;
            selector[row_index_][c] = true;
        }
    }
    V_WL = vector<Voltage>(this->num_wordlines, this->V_ISOLATE_RESET);
    V_WL[row_index_] = -this->V_RESET;

    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->reset_cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}


// ************************************************* MRIMA FUNCTIONS *************************************************


vector<int> Array_Interface::MRIMA(size_t input_1_index_, 
                                   size_t input_2_index_, 
                                   size_t input_3_index_,
                                   const string& logic_)
{
    if (logic_ != "OR2" && logic_ != "AND2" && logic_ != "OR3" && logic_ != "AND3" && logic_ != "MAJ")
    {
        throw invalid_argument("Invalid MRIMA logic \"" + logic_ + "\": must be OR2, AND2, OR3, AND3 or MAJ");
    }

    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->GND);
    V_WL[input_1_index_] = -this->V_READ;
    V_WL[input_2_index_] = -this->V_READ;
    if (logic_ == "OR3" || logic_ == "AND3" || logic_ == "MAJ")
        V_WL[input_3_index_] = -this->V_READ;


    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[input_1_index_][c] = true;
        selector[input_2_index_][c] = true;
        if (logic_ == "OR3" || logic_ == "AND3" || logic_ == "MAJ")
            selector[input_3_index_][c] = true;
    }

    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    vector<int> read_values;
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        double I_sense = abs(this->array->get_bitline_current(c));
        if (logic_ == "OR2")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, true, false, false, false, false);
            read_values.push_back(value);
        }
        else if (logic_ == "AND2")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, true, false, false, false);
            read_values.push_back(value);
        }
        else if (logic_ == "OR3")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, false, true, false, false);
            read_values.push_back(value);
        }
        else if (logic_ == "AND3")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, false, false, true, false);
            read_values.push_back(value);
        }
        else if (logic_ == "MAJ")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, false, false, false, true);
            read_values.push_back(value);
        }
    }

    // Delete the array to free memory
    this->delete_array();

    return read_values;
}

vector<int> Array_Interface::MRIMA_Dynamic_Stepping(size_t input_1_index_, 
                                                    size_t input_2_index_, 
                                                    size_t input_3_index_,
                                                    const string& logic_)
{
    if (logic_ != "OR2" && logic_ != "AND2" && logic_ != "OR3" && logic_ != "AND3" && logic_ != "MAJ")
    {
        throw invalid_argument("Invalid MRIMA logic \"" + logic_ + "\": must be OR2, AND2, OR3, AND3 or MAJ");
    }

    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    vector<Voltage> V_BL(this->num_bitlines, this->GND);
    vector<Voltage> V_WL(this->num_wordlines, this->GND);
    V_WL[input_1_index_] = -this->V_READ;
    V_WL[input_2_index_] = -this->V_READ;
    if (logic_ == "OR3" || logic_ == "AND3" || logic_ == "MAJ")
        V_WL[input_3_index_] = -this->V_READ;


    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        selector[input_1_index_][c] = true;
        selector[input_2_index_][c] = true;
        if (logic_ == "OR3" || logic_ == "AND3" || logic_ == "MAJ")
            selector[input_3_index_][c] = true;
    }

    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    vector<int> read_values;
    for (size_t c = 0; c < this->num_bitlines; c++)
    {
        double I_sense = abs(this->array->get_bitline_current(c));
        if (logic_ == "OR2")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, true, false, false, false, false);
            read_values.push_back(value);
        }
        else if (logic_ == "AND2")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, true, false, false, false);
            read_values.push_back(value);
        }
        else if (logic_ == "OR3")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, false, true, false, false);
            read_values.push_back(value);
        }
        else if (logic_ == "AND3")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, false, false, true, false);
            read_values.push_back(value);
        }
        else if (logic_ == "MAJ")
        {
            int value = this->sense_amps[c]->simulate(I_sense, false, false, false, false, false, true);
            read_values.push_back(value);
        }
    }

    // Delete the array to free memory
    this->delete_array();

    return read_values;
}

// ************************************************* SET COLUMN FUNCTIONS *************************************************


void Array_Interface::SET_COLUMN(size_t input_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create the voltage vectors for the SET operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_SET);
    V_BL[input_index_] = this->V_SET;
    vector<Voltage> V_WL(this->num_wordlines, this->GND);

    // Create the selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_index_] = true;
    }

    // Simulate the SET operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::SET_ALL_COLUMNS()
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create the voltage vectors for the SET operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_SET);
    vector<Voltage> V_WL(this->num_wordlines, this->GND);

    // Create the selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, true));

    // Simulate the SET operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);

        if (this->enable_calculate_yield)
        {
            bool crossed_99_99_percentage = this->calculate_yield(time);
            if (crossed_99_99_percentage)
                break;
        }

        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::print_yield_count(double starting_time_)
{
    cout << "======================TIME (ns): " << scientific << setprecision(2) << starting_time_/1e-9 << "===================================" << endl;

    // Only print the yield count for time steps greater than or equal to starting_time_
    for (const auto& pair : this->yield_count)
    {
        if (pair.first >= starting_time_)
        {
            cout << fixed << setprecision(6) << pair.first / 1e-9 << ","
                    << fixed << setprecision(15)
                    << double(pair.second) / (num_wordlines * num_bitlines) << "\n";
        }
    }
    cout << "\n=========================================================" << endl;
}

map<double, int> Array_Interface::get_yield_count()
{
    return this->yield_count;
}

void Array_Interface::SET_COLUMN_Dynamic_Stepping(size_t input_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create the voltage vectors for the SET operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_SET);
    V_BL[input_index_] = this->V_SET;
    vector<Voltage> V_WL(this->num_wordlines, this->GND);

    // Create the selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_index_] = true;
    }

    // Simulate the SET operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::SET_COLUMN_Memoization(size_t input_index_, 
                                             NestedMapType* memoized_table_)
{
    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Extract the SET memoised table from the tuple
    NestedMapType_WRITE* memoized_table_SET = get<1>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other rows in LRS, key 3 is the initial state
    string key1, key2, key3;
    int num_row_iso_LRS;
    vector<double> final_input_states;
    bool memoized_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        num_row_iso_LRS = 0;
        for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
        {
            if (r_temp != r)
                if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                    num_row_iso_LRS++;
        }
        key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
        key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

        if (this->find_key_in_WRITE_memoized_table(memoized_table_SET, key1, key2, key3, "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_SET)[key1][key2][key3][0][0]) < this->memoization_threshold)
            {
                memoized_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->WRITE_frequency(memoized_table_SET, key1, key2, key3);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_index_] = stod((*memoized_table_SET)[key1][key2][key3][idx][0]);
                total_energy_temp += stod((*memoized_table_SET)[key1][key2][key3][idx][3]) * pow(10, stoi((*memoized_table_SET)[key1][key2][key3][idx][4]));
            }
        }
        else
        { 
            memoized_states_not_found = true;
            break;
        }
    }

    if (memoized_states_not_found)
    {
        // Perform detailed simulation of SET operation
        this->SET_COLUMN(input_index_);
        final_array_states = this->array_states;

        // Store the final states in the memoised table
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
            num_row_iso_LRS = 0;
            for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
            {
                if (r_temp != r)
                    if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                        num_row_iso_LRS++;
            }
            key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
            key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

            int idx = this->find_key_in_WRITE_memoized_table(memoized_table_SET, key1, key2, key3, this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state")));
            // No entry exists in the memoized table for this key combination
            if (idx == -2)
            {
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                // Create a new entry in the memoized table
                (*memoized_table_SET)[key1][key2][key3] = vector<vector<string>>(2, vector<string>(5));
                (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(1);
                (*memoized_table_SET)[key1][key2][key3][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                (*memoized_table_SET)[key1][key2][key3][1][1] = to_string(1);
                (*memoized_table_SET)[key1][key2][key3][1][2] = to_string(r);
                (*memoized_table_SET)[key1][key2][key3][1][3] = row_wise_energy_string.first;
                (*memoized_table_SET)[key1][key2][key3][1][4] = row_wise_energy_string.second;
            }
            // One or more entry already exists in the memoized table, but that is not the same final state
            else if (idx == -1)
            {
                (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_SET)[key1][key2][key3][0][0]) + 1);
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                // Create a new entry in the memoized table
                vector<string> new_entry(5);
                new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                new_entry[1] = to_string(1);
                new_entry[2] = to_string(r);
                new_entry[3] = row_wise_energy_string.first;
                new_entry[4] = row_wise_energy_string.second;
                // Add the new entry to the existing key in the memoized table
                (*memoized_table_SET)[key1][key2][key3].push_back(new_entry);
            }
            // If the final state is the same, update the existing entry
            else
            {
                // Check if the current row is closer to the key row in the memoised table
                if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_SET)[key1][key2][key3][idx][2]) - this->generate_key(r, "row")))
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Update the existing entry with the new state and row
                    (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_SET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_SET)[key1][key2][key3][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                    (*memoized_table_SET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_SET)[key1][key2][key3][idx][1]) + 1);
                    (*memoized_table_SET)[key1][key2][key3][idx][2] = to_string(r);
                    (*memoized_table_SET)[key1][key2][key3][idx][3] = row_wise_energy_string.first;
                    (*memoized_table_SET)[key1][key2][key3][idx][4] = row_wise_energy_string.second;
                }
                else
                {
                    // Just increment the counter for that entry
                    (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_SET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_SET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_SET)[key1][key2][key3][idx][1]) + 1);
                }
            }
        }  
    }
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}

void Array_Interface::SET_COLUMN_Dynamic_Stepping_with_Memoization(size_t input_index_, 
                                                                   NestedMapType* memoized_table_)
{
    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Extract the SET memoised table from the tuple
    NestedMapType_WRITE* memoized_table_SET = get<1>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other rows in LRS, key 3 is the initial state
    string key1, key2, key3;
    int num_row_iso_LRS;
    vector<double> final_input_states;
    bool memoized_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        num_row_iso_LRS = 0;
        for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
        {
            if (r_temp != r)
                if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                    num_row_iso_LRS++;
        }
        key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
        key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

        if (this->find_key_in_WRITE_memoized_table(memoized_table_SET, key1, key2, key3, "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_SET)[key1][key2][key3][0][0]) < this->memoization_threshold)
            {
                memoized_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->WRITE_frequency(memoized_table_SET, key1, key2, key3);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_index_] = stod((*memoized_table_SET)[key1][key2][key3][idx][0]);
                total_energy_temp += stod((*memoized_table_SET)[key1][key2][key3][idx][3]) * pow(10, stoi((*memoized_table_SET)[key1][key2][key3][idx][4]));
            }
        }
        else
        { 
            memoized_states_not_found = true;
            break;
        }
    }

    if (memoized_states_not_found)
    {
        // Perform detailed simulation of SET operation
        this->SET_COLUMN_Dynamic_Stepping(input_index_);
        final_array_states = this->array_states;

        // Store the final states in the memoised table
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
            num_row_iso_LRS = 0;
            for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
            {
                if (r_temp != r)
                    if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                        num_row_iso_LRS++;
            }
            key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
            key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

            int idx = this->find_key_in_WRITE_memoized_table(memoized_table_SET, key1, key2, key3, this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state")));
            // No entry exists in the memoized table for this key combination
            if (idx == -2)
            {
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                // Create a new entry in the memoized table
                (*memoized_table_SET)[key1][key2][key3] = vector<vector<string>>(2, vector<string>(5));
                (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(1);
                (*memoized_table_SET)[key1][key2][key3][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                (*memoized_table_SET)[key1][key2][key3][1][1] = to_string(1);
                (*memoized_table_SET)[key1][key2][key3][1][2] = to_string(r);
                (*memoized_table_SET)[key1][key2][key3][1][3] = row_wise_energy_string.first;
                (*memoized_table_SET)[key1][key2][key3][1][4] = row_wise_energy_string.second;
            }
            // One or more entry already exists in the memoized table, but that is not the same final state
            else if (idx == -1)
            {
                (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_SET)[key1][key2][key3][0][0]) + 1);
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                // Create a new entry in the memoized table
                vector<string> new_entry(5);
                new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                new_entry[1] = to_string(1);
                new_entry[2] = to_string(r);
                new_entry[3] = row_wise_energy_string.first;
                new_entry[4] = row_wise_energy_string.second;
                // Add the new entry to the existing key in the memoized table
                (*memoized_table_SET)[key1][key2][key3].push_back(new_entry);
            }
            // If the final state is the same, update the existing entry
            else
            {
                // Check if the current row is closer to the key row in the memoised table
                if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_SET)[key1][key2][key3][idx][2]) - this->generate_key(r, "row")))
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Update the existing entry with the new state and row
                    (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_SET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_SET)[key1][key2][key3][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                    (*memoized_table_SET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_SET)[key1][key2][key3][idx][1]) + 1);
                    (*memoized_table_SET)[key1][key2][key3][idx][2] = to_string(r);
                    (*memoized_table_SET)[key1][key2][key3][idx][3] = row_wise_energy_string.first;
                    (*memoized_table_SET)[key1][key2][key3][idx][4] = row_wise_energy_string.second;
                }
                else
                {
                    // Just increment the counter for that entry
                    (*memoized_table_SET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_SET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_SET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_SET)[key1][key2][key3][idx][1]) + 1);
                }
            }
        }
    }
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}


// ************************************************* RESET COLUMN FUNCTIONS *************************************************


void Array_Interface::RESET_COLUMN(size_t input_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create the voltage vectors for the RESET operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_RESET);
    V_BL[input_index_] = this->V_RESET;
    vector<Voltage> V_WL(this->num_wordlines, this->GND);

    // Create the selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_index_] = true;
    }

    // Simulate the RESET operation
    double time = 0;

    while (time < this->reset_cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::RESET_ALL_COLUMNS()
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create the voltage vectors for the RESET operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_RESET);
    vector<Voltage> V_WL(this->num_wordlines, this->GND);

    // Create the selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, true));

    // Simulate the RESET operation
    double time = 0;

    while (time < this->reset_cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);

        if (this->enable_calculate_yield)
        {
            bool crossed_99_99_percentage = this->calculate_yield(time);
            if (crossed_99_99_percentage)
                break;
        }

        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::RESET_COLUMN_Dynamic_Stepping(size_t input_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create the voltage vectors for the RESET operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_RESET);
    V_BL[input_index_] = this->V_RESET;
    vector<Voltage> V_WL(this->num_wordlines, this->GND);

    // Create the selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_index_] = true;
    }

    // Simulate the RESET operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->reset_cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::RESET_COLUMN_Memoization(size_t input_index_, 
                                               NestedMapType* memoized_table_)
{
    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Extract the RESET memoised table from the tuple
    NestedMapType_WRITE* memoized_table_RESET = get<2>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other rows in LRS, key 3 is the initial state
    string key1, key2, key3;
    int num_row_iso_LRS;
    vector<double> final_input_states;
    bool memoised_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        num_row_iso_LRS = 0;
        for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
        {
            if (r_temp != r)
                if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                    num_row_iso_LRS++;
        }
        key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
        key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

        if (this->find_key_in_WRITE_memoized_table(memoized_table_RESET, key1, key2, key3, "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_RESET)[key1][key2][key3][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->WRITE_frequency(memoized_table_RESET, key1, key2, key3);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_index_] = stod((*memoized_table_RESET)[key1][key2][key3][idx][0]);
                total_energy_temp += stod((*memoized_table_RESET)[key1][key2][key3][idx][3]) * pow(10, stoi((*memoized_table_RESET)[key1][key2][key3][idx][4]));
            }
        }
        else
        { 
            memoised_states_not_found = true;
            break;
        }
    }

    if (memoised_states_not_found)
    {
        // Perform detailed simulation of RESET operation
        this->RESET_COLUMN(input_index_);
        final_array_states = this->array_states;

        // Store the final states in the memoised table
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
            num_row_iso_LRS = 0;
            for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
            {
                if (r_temp != r)
                    if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                        num_row_iso_LRS++;
            }
            key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
            key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

            int idx = this->find_key_in_WRITE_memoized_table(memoized_table_RESET, key1, key2, key3, this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state")));
            // No entry exists in the memoized table for this key combination
            if (idx == -2)
            {
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                // Create a new entry in the memoized table
                (*memoized_table_RESET)[key1][key2][key3] = vector<vector<string>>(2, vector<string>(5));
                (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(1);
                (*memoized_table_RESET)[key1][key2][key3][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                (*memoized_table_RESET)[key1][key2][key3][1][1] = to_string(1);
                (*memoized_table_RESET)[key1][key2][key3][1][2] = to_string(r);
                (*memoized_table_RESET)[key1][key2][key3][1][3] = row_wise_energy_string.first;
                (*memoized_table_RESET)[key1][key2][key3][1][4] = row_wise_energy_string.second;
            }
            // One or more entry already exists in the memoized table, but that is not the same final state
            else if (idx == -1)
            {
                (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][0][0]) + 1);
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                // Create a new entry in the memoized table
                vector<string> new_entry(5);
                new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                new_entry[1] = to_string(1);
                new_entry[2] = to_string(r);
                new_entry[3] = row_wise_energy_string.first;
                new_entry[4] = row_wise_energy_string.second;
                // Add the new entry to the existing key in the memoized table
                (*memoized_table_RESET)[key1][key2][key3].push_back(new_entry);
            }
            // If the final state is the same, update the existing entry
            else
            {
                // Check if the current row is closer to the key row in the memoised table
                if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_RESET)[key1][key2][key3][idx][2]) - this->generate_key(r, "row")))
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Update the existing entry with the new state and row
                    (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_RESET)[key1][key2][key3][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                    (*memoized_table_RESET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][idx][1]) + 1);
                    (*memoized_table_RESET)[key1][key2][key3][idx][2] = to_string(r);
                    (*memoized_table_RESET)[key1][key2][key3][idx][3] = row_wise_energy_string.first;
                    (*memoized_table_RESET)[key1][key2][key3][idx][4] = row_wise_energy_string.second;
                }
                else
                {
                    // Just increment the counter for that entry
                    (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_RESET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][idx][1]) + 1);
                }
            }
        }  
    }
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}

void Array_Interface::RESET_COLUMN_Dynamic_Stepping_with_Memoization(size_t input_index_, 
                                                                     NestedMapType* memoized_table_)
{
    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Extract the RESET memoised table from the tuple
    NestedMapType_WRITE* memoized_table_RESET = get<2>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other rows in LRS, key 3 is the initial state
    string key1, key2, key3;
    int num_row_iso_LRS;
    vector<double> final_input_states;
    bool memoised_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        num_row_iso_LRS = 0;
        for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
        {
            if (r_temp != r)
                if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                    num_row_iso_LRS++;
        }
        key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
        key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

        if (this->find_key_in_WRITE_memoized_table(memoized_table_RESET, key1, key2, key3, "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_RESET)[key1][key2][key3][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->WRITE_frequency(memoized_table_RESET, key1, key2, key3);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_index_] = stod((*memoized_table_RESET)[key1][key2][key3][idx][0]);
                total_energy_temp += stod((*memoized_table_RESET)[key1][key2][key3][idx][3]) * pow(10, stoi((*memoized_table_RESET)[key1][key2][key3][idx][4]));
            }
        }
        else
        { 
            memoised_states_not_found = true;
            break;
        }
    }

    if (memoised_states_not_found)
    {
        // Perform detailed simulation of RESET operation
        this->RESET_COLUMN_Dynamic_Stepping(input_index_);
        final_array_states = this->array_states;

        // Store the final states in the memoised table
        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
            num_row_iso_LRS = 0;
            for (size_t r_temp = 0; r_temp < this->num_wordlines; r_temp++)
            {
                if (r_temp != r)
                    if (initial_array_states[r_temp][input_index_] > this->state_threshold)
                        num_row_iso_LRS++;
            }
            key2 = "iso_cells_" + to_string(static_cast<int>(this->generate_key(num_row_iso_LRS, "isolated_cells_cols")));
            key3 = "initial_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_index_], "state"));

            int idx = this->find_key_in_WRITE_memoized_table(memoized_table_RESET, key1, key2, key3, this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state")));
            // No entry exists in the memoized table for this key combination
            if (idx == -2)
            {
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                // Create a new entry in the memoized table
                (*memoized_table_RESET)[key1][key2][key3] = vector<vector<string>>(2, vector<string>(5));
                (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(1);
                (*memoized_table_RESET)[key1][key2][key3][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                (*memoized_table_RESET)[key1][key2][key3][1][1] = to_string(1);
                (*memoized_table_RESET)[key1][key2][key3][1][2] = to_string(r);
                (*memoized_table_RESET)[key1][key2][key3][1][3] = row_wise_energy_string.first;
                (*memoized_table_RESET)[key1][key2][key3][1][4] = row_wise_energy_string.second;
            }
            // One or more entry already exists in the memoized table, but that is not the same final state
            else if (idx == -1)
            {
                (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][0][0]) + 1);
                pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                // Create a new entry in the memoized table
                vector<string> new_entry(5);
                new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                new_entry[1] = to_string(1);
                new_entry[2] = to_string(r);
                new_entry[3] = row_wise_energy_string.first;
                new_entry[4] = row_wise_energy_string.second;
                // Add the new entry to the existing key in the memoized table
                (*memoized_table_RESET)[key1][key2][key3].push_back(new_entry);
            }
            // If the final state is the same, update the existing entry
            else
            {
                // Check if the current row is closer to the key row in the memoised table
                if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_RESET)[key1][key2][key3][idx][2]) - this->generate_key(r, "row")))
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Update the existing entry with the new state and row
                    (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_RESET)[key1][key2][key3][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_index_], "state"));
                    (*memoized_table_RESET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][idx][1]) + 1);
                    (*memoized_table_RESET)[key1][key2][key3][idx][2] = to_string(r);
                    (*memoized_table_RESET)[key1][key2][key3][idx][3] = row_wise_energy_string.first;
                    (*memoized_table_RESET)[key1][key2][key3][idx][4] = row_wise_energy_string.second;
                }
                else
                {
                    // Just increment the counter for that entry
                    (*memoized_table_RESET)[key1][key2][key3][0][0] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][0][0]) + 1);
                    (*memoized_table_RESET)[key1][key2][key3][idx][1] = to_string(stod((*memoized_table_RESET)[key1][key2][key3][idx][1]) + 1);
                }
            }
        }  
    }
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}

// ************************************************* MAGIC NOR FUNCTIONS *************************************************


void Array_Interface::MAGIC_NOR(size_t input_1_index_, 
                                size_t input_2_index_, 
                                size_t output_index_,
                                bool perform_set_)
{
    // Perform SET on the output column if required
    if (perform_set_)
        this->SET_COLUMN(output_index_);

    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }
 
    // Create voltage vectors for MAGIC NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_MAGIC);
    V_BL[input_1_index_] = this->V_MAGIC;
    V_BL[input_2_index_] = this->V_MAGIC;
    V_BL[output_index_] = this->GND;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
        selector[r][output_index_] = true;
    }
    
    // Simulate the MAGIC NOR operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::MAGIC_NOR_Dynamic_Stepping(size_t input_1_index_, 
                                                 size_t input_2_index_, 
                                                 size_t output_index_,
                                                 bool perform_set_)
{
    // Perform SET on the output column if required
    if (perform_set_)
        this->SET_COLUMN_Dynamic_Stepping(output_index_);
    
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create voltage vectors for MAGIC NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_MAGIC);
    V_BL[input_1_index_] = this->V_MAGIC;
    V_BL[input_2_index_] = this->V_MAGIC;
    V_BL[output_index_] = this->GND;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());
    
    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
        selector[r][output_index_] = true;
    }

    // Simulate the MAGIC NOR operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::MAGIC_NOR_Memoization(size_t input_1_index_, 
                                            size_t input_2_index_, 
                                            size_t output_index_,
                                            NestedMapType* memoized_table_,
                                            bool perform_set_)
{
    // MAGIC NOR requires 2 cycles. The first cycle is to set the output column and the second cycle is to perform NOR operation.
    if (perform_set_)
        this->SET_COLUMN_Memoization(output_index_, memoized_table_);

    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Get the LOGIC memoised table from the tuple
    NestedMapType_LOGIC* memoized_table_LOGIC = get<0>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other columns in LRS, key 3 is the initial state of input 1, key 4 is the initial state of input 2, key 5 is the initial state of output
    string key1, key2, key2_reversed, key3, key3_reversed, key4;
    vector<double> final_input1_states, final_input2_states, final_output_states;
    bool memoised_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key2_reversed = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3_reversed = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

        if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2, key3, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6]));
            }
        }
        else if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][1]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][0]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][6]));
            }
        }
        else
        {
            memoised_states_not_found = true;
            break;
        }
    }

    // Some/all entries were not found in the LOGIC memoised table
    if (memoised_states_not_found)
    {
        // Perform detailed simulation of MAGIC NOR
        MAGIC_NOR(input_1_index_, input_2_index_, output_index_, false);
        final_array_states = this->array_states;

        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            if (initial_array_states[r][input_1_index_] > initial_array_states[r][input_2_index_])
            {
                // Flip the input states if input_1 is greater than input_2
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
            else
            {
                // Use original input states from array_states
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
        }
    }
    // Every entry was found in the LOGIC memoised table
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}

void Array_Interface::MAGIC_NOR_Dynamic_Stepping_with_Memoization(size_t input_1_index_, 
                                                                  size_t input_2_index_, 
                                                                  size_t output_index_,
                                                                  NestedMapType* memoized_table_,
                                                                  bool perform_set_)
{
    // MAGIC NOR requires 2 cycles. The first cycle is to set the output column and the second cycle is to perform NOR operation.
    if (perform_set_)
        this->SET_COLUMN_Dynamic_Stepping_with_Memoization(output_index_, memoized_table_);

    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Get the LOGIC memoised table from the tuple
    NestedMapType_LOGIC* memoized_table_LOGIC = get<0>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other columns in LRS, key 3 is the initial state of input 1, key 4 is the initial state of input 2, key 5 is the initial state of output
    string key1, key2, key2_reversed, key3, key3_reversed, key4;
    vector<double> final_input1_states, final_input2_states, final_output_states;
    bool memoised_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key2_reversed = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3_reversed = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

        if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2, key3, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6]));
            }
        }
        else if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][1]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][0]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][6]));
            }
        }
        else
        {
            memoised_states_not_found = true;
            break;
        }
    }

    // Some/all entries were not found in the LOGIC memoised table
    if (memoised_states_not_found)
    {
        // Perform detailed simulation of MAGIC NOR
        MAGIC_NOR_Dynamic_Stepping(input_1_index_, input_2_index_, output_index_, false);
        final_array_states = this->array_states;

        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            if (initial_array_states[r][input_1_index_] > initial_array_states[r][input_2_index_])
            {
                // Flip the input states if input_1 is greater than input_2
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
            else
            {
                // Use original input states from array_states
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
        }
    }
    // Every entry was found in the LOGIC memoised table
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}


// ************************************************* OSCAR OR FUNCTIONS *************************************************


void Array_Interface::OSCAR_OR(size_t input_1_index_, 
                               size_t input_2_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }
 
    // Create voltage vectors for OSCAR OR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
    V_BL[input_1_index_] = this->GND;
    V_BL[input_2_index_] = this->V_OSCAR;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
         selector[r][input_1_index_] = true;
         selector[r][input_2_index_] = true;
    }
    
    // Simulate the OSCAR OR operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::OSCAR_OR_Dynamic_Stepping(size_t input_1_index_, 
                                                size_t input_2_index_)
{  
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create voltage vectors for OSCAR OR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
    V_BL[input_1_index_] = this->GND;
    V_BL[input_2_index_] = this->V_OSCAR;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
    }

    // Simulate the OSCAR OR operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);
    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}


// ************************************************* OSCAR NOR FUNCTIONS *************************************************


void Array_Interface::OSCAR_NOR(size_t input_1_index_, 
                                size_t input_2_index_, 
                                size_t output_index_,
                                size_t load_index_,
                                bool perform_reset_)
{
    // Perform RESET on the output column if required
    if (perform_reset_)
        this->RESET_COLUMN(output_index_);

    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }
 
    // Create voltage vectors for OSCAR NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
    V_BL[input_1_index_] = this->V_OSCAR;
    V_BL[input_2_index_] = this->V_OSCAR;
    V_BL[output_index_] = this->V_OSCAR + this->V_DELTA;
    V_BL[load_index_] = this->GND;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
         selector[r][input_1_index_] = true;
         selector[r][input_2_index_] = true;
         selector[r][output_index_] = true;
         selector[r][load_index_] = true;
    }
    
    // Simulate the OSCAR NOR operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);

        if (this->enable_calculate_yield)
        {
            bool crossed_99_99_percentage = this->calculate_yield(time);
            if (crossed_99_99_percentage)
                break;
        }

        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::OSCAR_NOR_Dynamic_Stepping(size_t input_1_index_, 
                                                 size_t input_2_index_, 
                                                 size_t output_index_,
                                                 size_t load_index_,
                                                 bool perform_reset_)
{
    // Perform RESET on the output column if required
    if (perform_reset_)
        this->RESET_COLUMN_Dynamic_Stepping(output_index_);
    
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create voltage vectors for OSCAR NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
    V_BL[input_1_index_] = this->V_OSCAR;
    V_BL[input_2_index_] = this->V_OSCAR;
    V_BL[output_index_] = this->V_OSCAR + this->V_DELTA;
    V_BL[load_index_] = this->GND;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
        selector[r][output_index_] = true;
        selector[r][load_index_] = true;
    }

    // Simulate the OSCAR NOR operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::OSCAR_NOR_Memoization(size_t input_1_index_, 
                                            size_t input_2_index_, 
                                            size_t output_index_,
                                            size_t load_index_,
                                            NestedMapType* memoized_table_,
                                            bool perform_reset_)
{
    // OSCAR NOR requires 2 cycles. The first cycle is to RESET the output column and the second cycle is to perform NOR operation.
    if (perform_reset_)
        this->RESET_COLUMN_Memoization(output_index_, memoized_table_);

    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Get the LOGIC memoised table from the tuple
    NestedMapType_LOGIC* memoized_table_LOGIC = get<0>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other columns in LRS, key 3 is the initial state of input 1, key 4 is the initial state of input 2, key 5 is the initial state of output
    string key1, key2, key2_reversed, key3, key3_reversed, key4;
    vector<double> final_input1_states, final_input2_states, final_output_states;
    bool memoised_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key2_reversed = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3_reversed = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

        if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2, key3, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6]));
            }
        }
        else if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][1]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][0]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][6]));
            }
        }
        else
        {
            memoised_states_not_found = true;
            break;
        }
    }

    // Some/all entries were not found in the LOGIC memoised table
    if (memoised_states_not_found)
    {
        // Perform detailed simulation of OSCAR NOR
        this->OSCAR_NOR(input_1_index_, input_2_index_, output_index_, load_index_, false);
        final_array_states = this->array_states;

        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            if (initial_array_states[r][input_1_index_] > initial_array_states[r][input_2_index_])
            {
                // Flip the input states if input_1 is greater than input_2
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
            else
            {
                // Use original input states from array_states
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
        }
    }
    // Every entry was found in the LOGIC memoised table
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}

void Array_Interface::OSCAR_NOR_Dynamic_Stepping_with_Memoization(size_t input_1_index_, 
                                                                  size_t input_2_index_, 
                                                                  size_t output_index_,
                                                                  size_t load_index_,
                                                                  NestedMapType* memoized_table_,
                                                                  bool perform_reset_)
{
    // OSCAR NOR requires 2 cycles. The first cycle is to RESET the output column and the second cycle is to perform NOR operation.
    if (perform_reset_)
        this->RESET_COLUMN_Dynamic_Stepping_with_Memoization(output_index_, memoized_table_);

    vector<vector<double>> initial_array_states = this->array_states;
    vector<vector<double>> final_array_states = this->array_states;

    // Get the LOGIC memoised table from the tuple
    NestedMapType_LOGIC* memoized_table_LOGIC = get<0>(*(memoized_table_));

    // key 1 is the row location, key 2 is the number of other columns in LRS, key 3 is the initial state of input 1, key 4 is the initial state of input 2, key 5 is the initial state of output
    string key1, key2, key2_reversed, key3, key3_reversed, key4;
    vector<double> final_input1_states, final_input2_states, final_output_states;
    bool memoised_states_not_found = false;
    double total_energy_temp = 0;

    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
        key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key2_reversed = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
        key3_reversed = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
        key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

        if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2, key3, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6]));
            }
        }
        else if (this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4, "", "", "") == -1)
        {
            // Check if the number of entries for the key combination exceeds the threshold
            if (stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][0][0]) < this->memoization_threshold)
            {
                memoised_states_not_found = true;
                break;
            }
            else
            {
                vector<int> f = this->LOGIC_frequency(memoized_table_LOGIC, key1, key2_reversed, key3_reversed, key4);
                int idx = this->pick_weighted_memoization_index(f);
                final_array_states[r][input_1_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][1]);
                final_array_states[r][input_2_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][0]);
                final_array_states[r][output_index_] = stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][2]);
                total_energy_temp += stod((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][5]) * pow(10, stoi((*memoized_table_LOGIC)[key1][key2_reversed][key3_reversed][key4][idx][6]));
            }
        }
        else
        {
            memoised_states_not_found = true;
            break;
        }
    }

    // Some/all entries were not found in the LOGIC memoised table
    if (memoised_states_not_found)
    {
        // Perform detailed simulation of OSCAR NOR
        this->OSCAR_NOR_Dynamic_Stepping(input_1_index_, input_2_index_, output_index_, load_index_, false);
        final_array_states = this->array_states;

        for (size_t r = 0; r < this->num_wordlines; r++)
        {
            if (initial_array_states[r][input_1_index_] > initial_array_states[r][input_2_index_])
            {
                // Flip the input states if input_1 is greater than input_2
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
            else
            {
                // Use original input states from array_states
                key1 = "row_" + to_string(static_cast<int>(this->generate_key(r, "row")));
                key2 = "input_1_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_1_index_], "state"));
                key3 = "input_2_state_" + this->roundToBin(this->generate_key(initial_array_states[r][input_2_index_], "state"));
                key4 = "output_state_" + this->roundToBin(this->generate_key(initial_array_states[r][output_index_], "state"));

                int idx = this->find_key_in_LOGIC_memoized_table(memoized_table_LOGIC, key1, key2, key3, key4, this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state")), this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state")));
                // No entry exists in the memoized table for this key combination
                if (idx == -2)
                {
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                    // Create a new entry in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4] = vector<vector<string>>(2, vector<string>(7));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][3] = to_string(1);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][4] = to_string(r);
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][5] = row_wise_energy_string.first;
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][1][6] = row_wise_energy_string.second;
                }
                // One or more entry already exists in the memoized table, but that is not the same final state
                else if (idx == -1)
                {
                    (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                    pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);

                    // Create a new entry in the memoized table
                    vector<string> new_entry(7);
                    new_entry[0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                    new_entry[1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                    new_entry[2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                    new_entry[3] = to_string(1);
                    new_entry[4] = to_string(r);
                    new_entry[5] = row_wise_energy_string.first;
                    new_entry[6] = row_wise_energy_string.second;
                    // Add the new entry to the existing key in the memoized table
                    (*memoized_table_LOGIC)[key1][key2][key3][key4].push_back(new_entry);
                }
                // If the final state is the same, update the existing entry
                else
                {
                    // Check if the current row is closer to the key row in the memoised table
                    if (abs(r - this->generate_key(r, "row")) < abs(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4]) - this->generate_key(r, "row")))
                    {
                        pair<string, string> row_wise_energy_string = this->split_scientific(this->perCycle_rowWise_energy[r]);
                        // Update the existing entry with the new state and row
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][0] = this->roundToBin(this->generate_key(final_array_states[r][input_1_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][1] = this->roundToBin(this->generate_key(final_array_states[r][input_2_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][2] = this->roundToBin(this->generate_key(final_array_states[r][output_index_], "state"));
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][4] = to_string(r);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][5] = row_wise_energy_string.first;
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][6] = row_wise_energy_string.second;
                    }
                    else
                    {
                        // Just increment the counter for that entry
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][0][0] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][0][0]) + 1);
                        (*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3] = to_string(stod((*memoized_table_LOGIC)[key1][key2][key3][key4][idx][3]) + 1);
                    }
                }
            }
        }
    }
    // Every entry was found in the LOGIC memoised table
    else
    {
        this->array_states = final_array_states;
        this->total_energy += total_energy_temp;
    }
}


// ************************************************* VOLTAGE TUNING FUNCTIONS *************************************************


void Array_Interface::OSCAR_NOR_Voltage_Tuning_Using_Average(size_t input_1_index_, 
                                                             size_t input_2_index_, 
                                                             size_t output_index_,
                                                             size_t load_index_,
                                                             bool perform_reset_)
{
    // Perform RESET on the output column if required
    if (perform_reset_)
        this->RESET_COLUMN(output_index_);

    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }

    // Iterate through each subarray to perform voltage tuning for OSCAR NOR operation
    for (size_t s = 0; s < this->num_wordlines/this->subarray_size; s++)
    {
        vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
        vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_OSCAR);
        vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));

        // Calculate the average V_SET variation for the input and output columns in the current subarray
        double input_1_col = 0, input_2_col = 0, output_col_vset = 0;
        for (size_t r = s*this->subarray_size; r < (s + 1)*this->subarray_size; r++)
        {
            input_1_col += this->array->cells[r][input_1_index_]->devices_ReRAM[0]->get_V_SET_variation();
            input_2_col += this->array->cells[r][input_2_index_]->devices_ReRAM[0]->get_V_SET_variation();
            output_col_vset += this->array->cells[r][output_index_]->devices_ReRAM[0]->get_V_SET_variation();

            // Activate the wordlines of the current subarray by floating them
            V_WL[r] = Voltage::floating();

            // Activate the selector for the current subarray and the relevant bitlines
            selector[r][input_1_index_] = true;
            selector[r][input_2_index_] = true;
            selector[r][output_index_] = true;
            selector[r][load_index_] = true;
        }
        input_1_col /= this->subarray_size;
        input_2_col /= this->subarray_size;
        output_col_vset /= this->subarray_size;

        double input_col = (input_1_col < input_2_col) ? input_1_col : input_2_col;
        double V_BL_in = input_col * this->V_LOGIC_V_SET_ratio;
        const double delta = this->V_DELTA;
        const double nominal_vset = this->V_SET;
        double set_margin_ratio = 0.10;
        double set_margin_floor = 0.08;
        double min_output_separation_ratio = 0.60;

        if (nominal_vset > 2.0)
        {
            set_margin_ratio = 0.15;
            set_margin_floor = 0.30;
            min_output_separation_ratio = 0.70;
        }

        const double set_margin = (set_margin_floor > set_margin_ratio * output_col_vset)
                                      ? set_margin_floor
                                      : set_margin_ratio * output_col_vset;
        double V_BL_out = (4.0 * (output_col_vset + set_margin) + 2.0 * V_BL_in) / 3.0;

        const double min_output_separation = min_output_separation_ratio * delta;
        if (V_BL_out < V_BL_in + min_output_separation)
            V_BL_out = V_BL_in + min_output_separation;

        V_BL[input_1_index_] = V_BL_in;
        V_BL[input_2_index_] = V_BL_in;
        V_BL[output_index_]  = V_BL_out;
        V_BL[load_index_] = this->GND;

        // Simulate the OSCAR NOR operation
        double time = 0;

        while (time < this->cycle_time)
        {
            this->array->simulate(V_BL, V_WL, selector);
            time += this->base_step_size;
        }

        this->array_states = this->array->get_states();
        this->total_energy += this->array->get_energy();
        this->perCycle_rowWise_energy = this->array->get_row_wise_energy();
    }
 
    this->delete_array();
}

void Array_Interface::OSCAR_NOR_Voltage_Tuning_Using_Average_Dynamic_Stepping(size_t input_1_index_, 
                                                                              size_t input_2_index_, 
                                                                              size_t output_index_,
                                                                              size_t load_index_,
                                                                              bool perform_reset_)
{
    // Perform RESET on the output column if required
    if (perform_reset_)
        this->RESET_COLUMN_Dynamic_Stepping(output_index_);

    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }

    // Iterate through each subarray to perform voltage tuning for OSCAR NOR operation
    for (size_t s = 0; s < this->num_wordlines/this->subarray_size; s++)
    {
        vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
        vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_OSCAR);
        vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));

        // Calculate the average V_SET variation for the input and output columns in the current subarray
        double input_1_col = 0, input_2_col = 0, output_col_vset = 0;
        for (size_t r = s*this->subarray_size; r < (s + 1)*this->subarray_size; r++)
        {
            input_1_col += this->array->cells[r][input_1_index_]->devices_ReRAM[0]->get_V_SET_variation();
            input_2_col += this->array->cells[r][input_2_index_]->devices_ReRAM[0]->get_V_SET_variation();
            output_col_vset += this->array->cells[r][output_index_]->devices_ReRAM[0]->get_V_SET_variation();

            // Activate the wordlines of the current subarray by floating them
            V_WL[r] = Voltage::floating();

            // Activate the selector for the current subarray and the relevant bitlines
            selector[r][input_1_index_] = true;
            selector[r][input_2_index_] = true;
            selector[r][output_index_] = true;
            selector[r][load_index_] = true;
        }
        input_1_col /= this->subarray_size;
        input_2_col /= this->subarray_size;
        output_col_vset /= this->subarray_size;

        double input_col = (input_1_col < input_2_col) ? input_1_col : input_2_col;
        double V_BL_in = input_col * this->V_LOGIC_V_SET_ratio;
        const double delta = this->V_DELTA;
        const double nominal_vset = this->V_SET;
        double set_margin_ratio = 0.10;
        double set_margin_floor = 0.08;
        double min_output_separation_ratio = 0.60;

        if (nominal_vset > 2.0)
        {
            set_margin_ratio = 0.15;
            set_margin_floor = 0.30;
            min_output_separation_ratio = 0.70;
        }

        const double set_margin = (set_margin_floor > set_margin_ratio * output_col_vset)
                                      ? set_margin_floor
                                      : set_margin_ratio * output_col_vset;
        double V_BL_out = (4.0 * (output_col_vset + set_margin) + 2.0 * V_BL_in) / 3.0;

        const double min_output_separation = min_output_separation_ratio * delta;
        if (V_BL_out < V_BL_in + min_output_separation)
            V_BL_out = V_BL_in + min_output_separation;

        V_BL[input_1_index_] = V_BL_in;
        V_BL[input_2_index_] = V_BL_in;
        V_BL[output_index_]  = V_BL_out;
        V_BL[load_index_] = this->GND;

        // Simulate the OSCAR NOR operation
        this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

        this->array_states = this->array->get_states();
        this->total_energy += this->array->get_energy();
        this->perCycle_rowWise_energy = this->array->get_row_wise_energy();
    }
 
    this->delete_array();
}

void Array_Interface::OSCAR_NOR_Voltage_Tuning_Using_Minimum_Dynamic_Stepping(size_t input_1_index_, 
                                                                              size_t input_2_index_, 
                                                                              size_t output_index_,
                                                                              size_t load_index_,
                                                                              bool perform_reset_)
{
    // Perform RESET on the output column if required
    if (perform_reset_)
        this->RESET_COLUMN_Dynamic_Stepping(output_index_);

    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }

    // Iterate through each subarray to perform voltage tuning for OSCAR NOR operation
    for (size_t s = 0; s < this->num_wordlines/this->subarray_size; s++)
    {
        vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
        vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_OSCAR);
        vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));

        // Calculate the min V_SET variation for the input and average V_SET for the output column in the current subarray
        double input_1_col = INFINITY, input_2_col = INFINITY, output_col_vset = 0;
        for (size_t r = s*this->subarray_size; r < (s + 1)*this->subarray_size; r++)
        {
            input_1_col = min(input_1_col, this->array->cells[r][input_1_index_]->devices_ReRAM[0]->get_V_SET_variation());
            input_2_col = min(input_2_col, this->array->cells[r][input_2_index_]->devices_ReRAM[0]->get_V_SET_variation());
            output_col_vset += this->array->cells[r][output_index_]->devices_ReRAM[0]->get_V_SET_variation();

            // Activate the wordlines of the current subarray by floating them
            V_WL[r] = Voltage::floating();

            // Activate the selector for the current subarray and the relevant bitlines
            selector[r][input_1_index_] = true;
            selector[r][input_2_index_] = true;
            selector[r][output_index_] = true;
            selector[r][load_index_] = true;
        }
        output_col_vset /= this->subarray_size;

        double input_col = (input_1_col < input_2_col) ? input_1_col : input_2_col;
        double V_BL_in = input_col * this->V_LOGIC_V_SET_ratio;
        const double delta = this->V_DELTA;
        const double nominal_vset = this->V_SET;
        double set_margin_ratio = 0.10;
        double set_margin_floor = 0.08;
        double min_output_separation_ratio = 0.60;

        if (nominal_vset > 2.0)
        {
            set_margin_ratio = 0.15;
            set_margin_floor = 0.30;
            min_output_separation_ratio = 0.70;
        }

        const double set_margin = (set_margin_floor > set_margin_ratio * output_col_vset)
                                      ? set_margin_floor
                                      : set_margin_ratio * output_col_vset;
        double V_BL_out = (4.0 * (output_col_vset + set_margin) + 2.0 * V_BL_in) / 3.0;

        const double min_output_separation = min_output_separation_ratio * delta;
        if (V_BL_out < V_BL_in + min_output_separation)
            V_BL_out = V_BL_in + min_output_separation;

        V_BL[input_1_index_] = V_BL_in;
        V_BL[input_2_index_] = V_BL_in;
        V_BL[output_index_]  = V_BL_out;
        V_BL[load_index_] = this->GND;

        // Simulate the OSCAR NOR operation
        this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

        this->array_states = this->array->get_states();
        this->total_energy += this->array->get_energy();
        this->perCycle_rowWise_energy = this->array->get_row_wise_energy();
    }
 
    this->delete_array();
}

void Array_Interface::OSCAR_NOR_Voltage_Tuning_Using_Maximum_Dynamic_Stepping(size_t input_1_index_, 
                                                                              size_t input_2_index_, 
                                                                              size_t output_index_,
                                                                              size_t load_index_,
                                                                              bool perform_reset_)
{
    // Perform RESET on the output column if required
    if (perform_reset_)
        this->RESET_COLUMN_Dynamic_Stepping(output_index_);

    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }

    // Iterate through each subarray to perform voltage tuning for OSCAR NOR operation
    for (size_t s = 0; s < this->num_wordlines/this->subarray_size; s++)
    {
        vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
        vector<Voltage> V_WL(this->num_wordlines, this->V_ISOLATE_OSCAR);
        vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));

        // Calculate the max V_SET variation for the input and average V_SET for the output column in the current subarray
        double input_1_col = -INFINITY, input_2_col = -INFINITY, output_col_vset = 0;
        for (size_t r = s*this->subarray_size; r < (s + 1)*this->subarray_size; r++)
        {
            input_1_col = max(input_1_col, this->array->cells[r][input_1_index_]->devices_ReRAM[0]->get_V_SET_variation());
            input_2_col = max(input_2_col, this->array->cells[r][input_2_index_]->devices_ReRAM[0]->get_V_SET_variation());
            output_col_vset += this->array->cells[r][output_index_]->devices_ReRAM[0]->get_V_SET_variation();

            // Activate the wordlines of the current subarray by floating them
            V_WL[r] = Voltage::floating();

            // Activate the selector for the current subarray and the relevant bitlines
            selector[r][input_1_index_] = true;
            selector[r][input_2_index_] = true;
            selector[r][output_index_] = true;
            selector[r][load_index_] = true;
        }

        output_col_vset /= this->subarray_size;

        double input_col = (input_1_col > input_2_col) ? input_1_col : input_2_col;
        double V_BL_in = input_col * this->V_LOGIC_V_SET_ratio;
        const double delta = this->V_DELTA;
        const double nominal_vset = this->V_SET;
        double set_margin_ratio = 0.10;
        double set_margin_floor = 0.08;
        double min_output_separation_ratio = 0.60;

        if (nominal_vset > 2.0)
        {
            set_margin_ratio = 0.15;
            set_margin_floor = 0.30;
            min_output_separation_ratio = 0.70;
        }

        const double set_margin = (set_margin_floor > set_margin_ratio * output_col_vset)
                                      ? set_margin_floor
                                      : set_margin_ratio * output_col_vset;
        double V_BL_out = (4.0 * (output_col_vset + set_margin) + 2.0 * V_BL_in) / 3.0;

        const double min_output_separation = min_output_separation_ratio * delta;
        if (V_BL_out < V_BL_in + min_output_separation)
            V_BL_out = V_BL_in + min_output_separation;

        V_BL[input_1_index_] = V_BL_in;
        V_BL[input_2_index_] = V_BL_in;
        V_BL[output_index_]  = V_BL_out;
        V_BL[load_index_] = this->GND;

        // Simulate the OSCAR NOR operation
        this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

        this->array_states = this->array->get_states();
        this->total_energy += this->array->get_energy();
        this->perCycle_rowWise_energy = this->array->get_row_wise_energy();
    }
 
    this->delete_array();
}


// ************************************************* MAJ OPERATION FUNCTIONS *************************************************

void Array_Interface::MAGIC_MAJ(size_t input_1_index_, 
                                size_t input_2_index_,
                                size_t input_3_index_, 
                                size_t output_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }
 
    // Create voltage vectors for MAGIC NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_MAGIC);
    V_BL[input_1_index_] = this->V_MAJ;
    V_BL[input_2_index_] = this->V_MAJ;
    V_BL[input_3_index_] = this->V_MAJ;
    V_BL[output_index_] = this->V_OUT;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
        selector[r][input_3_index_] = true;
        selector[r][output_index_] = true;
    }
    
    // Simulate the MAGIC NOR operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::MAGIC_MAJ_Dynamic_Stepping(size_t input_1_index_, 
                                                 size_t input_2_index_, 
                                                 size_t input_3_index_,
                                                 size_t output_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create voltage vectors for MAGIC NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_MAGIC);
    V_BL[input_1_index_] = this->V_MAJ;
    V_BL[input_2_index_] = this->V_MAJ;
    V_BL[input_3_index_] = this->V_MAJ;
    V_BL[output_index_] = this->V_OUT;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());
    
    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
        selector[r][input_3_index_] = true;
        selector[r][output_index_] = true;
    }

    // Simulate the MAGIC NOR operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::OSCAR_MAJ(size_t input_1_index_, 
                                size_t input_2_index_, 
                                size_t input_3_index_,
                                size_t output_index_,
                                size_t load_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
    {
        this->init_tile(this->array_states);
    }
 
    // Create voltage vectors for OSCAR NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
    V_BL[input_1_index_] = this->V_MAJ;
    V_BL[input_2_index_] = this->V_MAJ;
    V_BL[input_3_index_] = this->V_MAJ;
    V_BL[output_index_] = this->V_OUT;
    V_BL[load_index_] = this->GND;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    // Create selector vector
    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
         selector[r][input_1_index_] = true;
         selector[r][input_2_index_] = true;
         selector[r][input_3_index_] = true;
         selector[r][output_index_] = true;
         selector[r][load_index_] = true;
    }
    
    // Simulate the OSCAR NOR operation
    double time = 0;

    while (time < this->cycle_time)
    {
        this->array->simulate(V_BL, V_WL, selector);
        time += this->base_step_size;
    }

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}

void Array_Interface::OSCAR_MAJ_Dynamic_Stepping(size_t input_1_index_, 
                                                 size_t input_2_index_, 
                                                 size_t input_3_index_,
                                                 size_t output_index_,
                                                 size_t load_index_)
{
    // Initialize the array with the current states;
    if (!this->array_exists)
        this->init_tile(this->array_states);

    // Create voltage vectors for OSCAR NOR operation
    vector<Voltage> V_BL(this->num_bitlines, this->V_ISOLATE_OSCAR);
    V_BL[input_1_index_] = this->V_MAJ;
    V_BL[input_2_index_] = this->V_MAJ;
    V_BL[input_3_index_] = this->V_MAJ;
    V_BL[output_index_] = this->V_OUT;
    V_BL[load_index_] = this->GND;
    vector<Voltage> V_WL(this->num_wordlines, Voltage::floating());

    vector<vector<bool>> selector(this->num_wordlines, vector<bool>(this->num_bitlines, false));
    for (size_t r = 0; r < this->num_wordlines; r++)
    {
        selector[r][input_1_index_] = true;
        selector[r][input_2_index_] = true;
        selector[r][input_3_index_] = true;
        selector[r][output_index_] = true;
        selector[r][load_index_] = true;
    }

    // Simulate the OSCAR NOR operation
    this->array->simulate_dynamic_stepping(V_BL, V_WL, selector, this->cycle_time, this->factor, this->max_step_size, this->epsilon);

    this->array_states = this->array->get_states();
    this->total_energy += this->array->get_energy();
    this->perCycle_rowWise_energy = this->array->get_row_wise_energy();

    // Delete the array to free memory
    this->delete_array();
}