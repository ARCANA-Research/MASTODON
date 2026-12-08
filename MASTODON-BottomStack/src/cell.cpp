#include "../include/cell.hpp"

Cell::Cell(double initial_state_,
           double R_off_,
           string memory_type_,
           int seed_,
           bool enable_device_variation_,
           double set_CV_,
           double reset_CV_) :
           R_off(R_off_),
           memory_type(memory_type_),
           seed(seed_),
           enable_device_variation(enable_device_variation_),
           set_CV(set_CV_),
           reset_CV(reset_CV_)
{
    if (this->memory_type == "MTJ")
    {
        double theta, phi = 1/180.0 * M_PI;
        double s = min(1.0, max(0.0, initial_state_));
        theta = acos(2*s - 1);
        Device_MTJ* d = new Device_MTJ({sin(theta)*cos(phi), sin(theta)*sin(phi), cos(theta)}, this->R_off, this->seed, this->enable_device_variation, this->set_CV, this->reset_CV);
        this->devices_MTJ.push_back(d);
    }
    else if (this->memory_type == "ReRAM")
    {
        Device_ReRAM* d = new Device_ReRAM(initial_state_, this->R_off, this->seed, this->enable_device_variation, this->set_CV, this->reset_CV);
        this->devices_ReRAM.push_back(d);
    }
    else if (this->memory_type == "PCM")
    {
        Device_PCM* d = new Device_PCM(initial_state_, this->R_off, this->seed, this->enable_device_variation, this->set_CV, this->reset_CV);
        this->devices_PCM.push_back(d);
    }
    else
    {
        cout << "Error: Unsupported memory type. Please use 'ReRAM', 'MTJ', or 'PCM'." << endl;
        exit(1);
    }
}

Cell::~Cell() 
{
    if (this->memory_type == "MTJ") 
    {
        // Free the dynamically allocated Device_MTJ objects
        for (size_t i = 0; i < this->devices_MTJ.size(); ++i) 
        {
            delete this->devices_MTJ[i];
        }
        this->devices_MTJ.clear();
    } 
    else if (this->memory_type == "ReRAM") 
    {
        // Free the dynamically allocated Device_ReRAM objects
        for (size_t i = 0; i < this->devices_ReRAM.size(); ++i) 
        {
            delete this->devices_ReRAM[i];
        }
        this->devices_ReRAM.clear();
    }
    else if (this->memory_type == "PCM") 
    {
        // Free the dynamically allocated Device_PCM objects
        for (size_t i = 0; i < this->devices_PCM.size(); ++i) 
        {
            delete this->devices_PCM[i];
        }
        this->devices_PCM.clear();
    }
}

CellResult Cell::simulate(double bitline_input_,
                          double wordline_input_, 
                          double current_time_,
                          double step_size_, 
                          bool initial_step_,
                          bool selector_)
{
    CellResult result;
    pair<double, double> state_and_current;

    if (this->memory_type == "MTJ")
    {
        state_and_current = this->devices_MTJ[0]->simulate(bitline_input_, wordline_input_, step_size_, initial_step_, selector_);
        result.resistance = this->devices_MTJ[0]->resistance;
    }
    else if (this->memory_type == "ReRAM")
    {
        state_and_current = this->devices_ReRAM[0]->simulate(bitline_input_, wordline_input_, current_time_, selector_);
        result.resistance = this->devices_ReRAM[0]->R;
    }
    else if (this->memory_type == "PCM")
    {
        state_and_current = this->devices_PCM[0]->simulate(bitline_input_, wordline_input_, current_time_, selector_);
        result.resistance = this->devices_PCM[0]->getResistance();
    }

    result.state = state_and_current.first;
    result.current = state_and_current.second;

    return result;
}

bool Cell::get_passing_threshold(double threshold_, string operation_)
{
    bool passing_threshold;

    if (this->memory_type == "MTJ")
    {
        passing_threshold = this->devices_MTJ[0]->pass_threshold(threshold_, operation_);
    }
    else if (this->memory_type == "ReRAM")
    {
        passing_threshold = this->devices_ReRAM[0]->pass_threshold(threshold_, operation_);
    }
    else if (this->memory_type == "PCM")
    {
        passing_threshold = this->devices_PCM[0]->pass_threshold(threshold_, operation_);
    }
    else
    {
        cout << "Error: Unsupported memory type. Please use 'ReRAM', 'MTJ', or 'PCM'." << endl;
        exit(1);
    }

    return passing_threshold;
}