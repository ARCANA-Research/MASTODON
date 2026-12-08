#ifndef Device_MTJ_HPP
#define Device_MTJ_HPP

#include <iostream>
#include <iomanip>
#include <cmath>
#include <random>
#include <chrono>
#include <vector>
#include <algorithm>
#include "constants.hpp"

using namespace std;

class Device_MTJ
{   
    public:
    // initialize the device
        Device_MTJ(vector<double> m_initial_ = {0, 0, 1},
                   double R_off_ = 1e10, 
                   int seed_ = 0,
                   bool enable_device_variation_ = false,
                   double set_CV_ = 0.0,
                   double reset_CV_ = 0.0,
                   double R_LRS_ = 4e3,
                   double R_HRS_ = 12e3,
                   double TMR_ = 2);
        pair<double, double> simulate(double T1, double T2, double delta_t, bool first_step, bool selector);
        bool pass_threshold(double threshold, std::string operation);
        double TMR_read(std::vector<double> m_free_layer, std::vector<double> m_reference, double TMR_c);
        vector<double> Effective_field_calculation(vector<double> m_free_layer, vector<double> H_th);
        vector<double> dm_calculation(vector<double> m_free_layer, vector<double> H_eff, double C1, double C2, double C3, double C4);
        double TMR_Voltage_dependence(double V_app, double V_h_plus, double V_h_minus, double TMR0);
        
        // define some vectors required as input
        vector<double> m_initial; //  define initial state of the free layer
        vector<double> m_reference = {0,0,1}; // define the state of reference layer
        vector<double> m_state = {0, 0, 0}; // recording all the states of the magnetization
        vector<double> m0; // initial state of the free layer
        vector<double> n_anisotropy = {0,0,1}; //  define the uniaxial anisotropy of the free layer
        vector<double> m_spin = {0,0,1}; // define the spin polarization direction
        vector<double> H_app = {0,0,0}; // define the external field applied to the system
        vector<double> N_demag = {0,0,1};

        // device geometry is elliptical
        double dx = 40e-9; // length of x
        double dy = 40e-9; // length of y
        double dz = 1.3e-9; // dimension of z 

        // define some parameters require external input
        double Tem = 300; // temperature of the device
        double alpha = 0.01; // magnetic parameters 
        double Ms = 1.58/mu0; // saturation magnetization
        double Ku  = 1.3e-3/this->dz+2.1e5; // uniaxial anisotropy constant
        double Spin_efficiency = 0.52; // spin polarization efficiency
        double V_h_plus = 0.4; // 
        double V_h_minus = -0.35;


        //define some parameters for reading out
        double TMR = 2;  // TMR ratio
        double R_LRS = 4e3;
        double R_HRS = 12e3;
        double R_off = 1e10; 

        double dx_varation, dy_varation, dz_varation;
        double Spin_efficiency_variation;
        double TMR_variation;
        double R_LRS_variation;
        double R_HRS_variation;
        
        // Parameters should be used but not input
        double voltage_matrix; // single value for voltage
        double J_matrix; // single value for current density
        double output_voltage;
        double resistance;
        double TMR_current;
        double I_read;

        double S; // cross section area of MTJ
        double V; // Volume of MTJ

        double Mag_th; // thermal field magnitude
        double C1;
        double C2;
        double C3;
        double C4;
        double Hs;
        vector<double> H_th;

        bool enable_device_variation;
        double set_CV;
        double reset_CV;
        std::mt19937 generator;
        std::normal_distribution<double> dx_dy_distribution;
        std::normal_distribution<double> dz_distribution;
        std::normal_distribution<double> Spin_efficiency_distribution;
		std::normal_distribution<double> R_LRS_distribution;
        std::normal_distribution<double> R_HRS_distribution;

};
#endif // device