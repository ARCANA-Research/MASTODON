#include "../../include/device_models/device_Commercial_ReRAM_C_1ns.hpp"

using namespace std;

Device_ReRAM::Device_ReRAM(double initial_state_, 
						   double R_off_, 
						   int seed_, 
						   bool enable_device_variation_, 
						   double set_CV_,
						   double reset_CV_,
						   double R_HRS_, 
						   double R_LRS_, 
						   double K_SET_, 
						   double K_RESET_, 
						   double Alpha_SET_, 
						   double Alpha_RESET_, 
						   double V_SET_, 
						   double V_RESET_, 
						   double x_on_, 
						   double x_off_, 
						   double D_) :
						   initial_state(initial_state_),
						   R_HRS(R_HRS_),
						   R_LRS(R_LRS_),
						   R_off(R_off_),
						   K_SET(K_SET_),
						   K_RESET(K_RESET_),
						   Alpha_SET(Alpha_SET_),
						   Alpha_RESET(Alpha_RESET_),
						   V_SET(V_SET_),
						   V_RESET(V_RESET_),
						   x_on(x_on_),
						   x_off(x_off_),
						   D(D_),
						   R(0),
						   first_iteration(0),
						   x(0),
						   dxdt(0),
						   x_last(0),
						   l(0),
						   tp1(0),
						   t1(0),
						   dt(0),
						   w_position(0),
						   current(0),
						   enable_device_variation(enable_device_variation_),
						   set_CV(set_CV_),
						   reset_CV(reset_CV_)
{
	if (!this->enable_device_variation)
	{
		this->V_SET_variation = this->V_SET;
		this->V_RESET_variation = this->V_RESET;
		this->K_SET_variation = this->K_SET;
		this->K_RESET_variation = this->K_RESET;
		this->Alpha_SET_variation = this->Alpha_SET;
		this->Alpha_RESET_variation = this->Alpha_RESET;
	}
	else
	{
		std::mt19937 generator(seed_);
		std::normal_distribution<double> set_distribution(this->V_SET, this->set_CV*this->V_SET);
		std::normal_distribution<double> reset_distribution(this->V_RESET, this->reset_CV*this->V_RESET);
		this->V_SET_variation = set_distribution(generator);
		this->V_RESET_variation = reset_distribution(generator);
		this->K_SET_variation = this->K_SET;
		this->K_RESET_variation = this->K_RESET;
		this->Alpha_SET_variation = this->Alpha_SET;
		this->Alpha_RESET_variation = this->Alpha_RESET;
	}

}

double Device_ReRAM::get_V_SET_variation() const
{
	return this->V_SET_variation;
}

double Device_ReRAM::get_V_RESET_variation() const
{
	return this->V_RESET_variation;
}

double Device_ReRAM::V(double T1, double T2)
{
	return T1 - T2;
}

double Device_ReRAM::idt(double dx, double initial_condition, double current_time, double dt)
{
	if (current_time == 0)
	{
		return initial_condition;
	}
	else
	{
		return dx * dt;
	}
}

int Device_ReRAM::random()
{
	default_random_engine generator;
	int seed = 0;
	generator.seed(static_cast<unsigned>(seed));
	return generator();
}

double Device_ReRAM::rdist_normal(int seed, double mean, double stddev)
{
	default_random_engine generator(seed);
	normal_distribution<double> distribution(mean, stddev);;
	return distribution(generator);
}

std::pair<double, double> Device_ReRAM::simulate(double p, double n, double current_time, bool selector)
{
	if(this->first_iteration==0) 
	{
		this->x_last=(1-this->initial_state)*D; 
	}
	
	this->tp1=current_time; 
	this->dt=this->tp1-this->t1; 

	if(this->V(p,n) >= this->V_SET_variation && selector)
	{
		this->dxdt=this->K_SET_variation*pow(abs(this->V(p,n)/this->V_SET_variation - 1), this->Alpha_SET_variation); 
	}
	else if(this->V(p,n) <= this->V_RESET_variation && selector) 
	{
		this->dxdt=this->K_RESET_variation*pow(abs(this->V(p,n)/this->V_RESET_variation - 1), this->Alpha_RESET_variation); 
	}
	else 
	{
		this->dxdt=0; 
	}

	this->x=this->x_last + (this->dt * this->dxdt); 

	if(this->x>=this->D) 
	{
		this->dxdt=0; 
		this->x=D; 
	}
	else if(this->x<=0) 
	{
		this->dxdt=0; 
		this->x=0; 
	}

	this->x_last=this->x; 

	this->l=log(this->R_HRS/this->R_LRS); 

	if (!selector)
	{
		this->current = this->V(p,n)/this->R_off;
	}
	else
		this->current = this->V(p,n)/(this->R_HRS*this->x/this->D+this->R_LRS*(1-this->x/this->D)); 

	this->R = this->R_HRS*this->x/this->D+this->R_LRS*(1-this->x/this->D);
	this->t1=current_time; 
	this->first_iteration=1; 

	this->w_position = 1-(this->x/this->D); 
	return std::make_pair(this->w_position, this->current);
}

bool Device_ReRAM::pass_threshold(double threshold, std::string operation)
{
	if (operation == "SET")
	{
		return this->w_position >= threshold;
	}
	else if (operation == "RESET")
	{
		return this->w_position <= threshold;
	}
	else if (operation == "NOR_0_0")
	{
		return this->w_position >= threshold;
	}
	else if (operation == "NOR_0_1" || operation == "NOR_1_0" || operation == "NOR_1_1")
	{
		return this->w_position <= threshold;
	}
	else
	{
		throw std::invalid_argument("Invalid operation type. Must be 'SET' or 'RESET'.");
	}
}


