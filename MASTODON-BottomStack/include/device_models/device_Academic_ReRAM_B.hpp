#ifndef DEVICE_RERAM_HPP
#define DEVICE_RERAM_HPP

#include <iostream>
#include <iomanip>
#include <cmath>
#include <utility>
#include <random>
#include <chrono>

class Device_ReRAM
{
	public:
		Device_ReRAM(double initial_state = 0, 
					 double R_off = 1e10, 
					 int seed = 25, 
					 bool enable_variation = false, 
					 double set_CV_ = 0.0,
					 double reset_CV_ = 0.0,
					 double R_HRS = 348e3, 
					 double R_LRS = 12e3, 
					 double K_SET = -10000, 
					 double K_RESET = 0.91, 
					 double Alpha_SET = 2, 
					 double Alpha_RESET = 4, 
					 double V_SET = 1.1, 
					 double V_RESET = -1.25, 
					 double x_on = 0, 
					 double x_off = 3e-09, 
					 double D = 3e-9);
		double V(double T1, double T2);
		double get_V_SET_variation() const;
		double get_V_RESET_variation() const;
		double idt(double dx, double initial_condition, double current_time, double dt);
		int random();
		double rdist_normal(int seed, double mean, double stddev);
		std::pair<double, double> simulate(double p, double n, double current_time, bool selector);
		bool pass_threshold(double threshold, std::string operation);
		double initial_state;
		double R_HRS;
		double R_LRS;
		double R_off;
		double K_SET;
		double K_RESET;
		double Alpha_SET;
		double Alpha_RESET;
		double V_SET;
		double V_RESET;
		double x_on;
		double x_off;
		double D;
		double R;
		double first_iteration;
		double x;
		double dxdt;
		double x_last;
		double l;
		double tp1;
		double t1;
		double dt;
		double w_position;
		double current;
		double cycle_time;
		int cycle_count;
		bool first_time;
		bool enable_device_variation;
		double set_CV;
		double reset_CV;
		double K_SET_variation;
		double K_RESET_variation;
		double Alpha_SET_variation;
		double Alpha_RESET_variation;
		double V_SET_variation;
		double V_RESET_variation;

		std::mt19937 generator;
        std::normal_distribution<double> set_distribution;
		std::normal_distribution<double> reset_distribution;
};
#endif // device
