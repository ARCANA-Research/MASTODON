#ifndef DEVICE_PCM_HPP
#define DEVICE_PCM_HPP

#include <cmath>
#include <algorithm>  
#include <iostream>
#include <iomanip>
#include <random>
#include <chrono>
#include <vector>

using namespace std;

class Device_PCM {
public:
    Device_PCM(double initial_state_ = 0.0,
               double R_off_ = 1e10,
               int seed_ = 0,
               bool enable_device_variation_ = false,
               double set_CV_ = 0.0,
               double reset_CV_ = 0.0,
               double R_LRS_ = 10e3,
               double R_HRS_ = 1000e3,
               double R_on_ = 1e3,
               double V_hold_ = 0.5,
               double I_th_ = 40e-6,
               double n0_ = 6.0,
               double n1_ = -4.0,
               double Ea0_ = 0.27,
               double Ea1_ = -0.25,
               double Rth_crystallize_ = 6.5e5,
               double Cth_crystallize_ = 2e-13,
               double Tamb_ = 300.0,
               double Tref_ = 300.0,
               double Gamma_a_ = 1.5,
               double A_tau_ = 1.0e-24,
               double Tmelt_ = 900.0,
               double tau_amorphize_ = 1e-10,
               double Rth_amorphize_ = 2.1e5,
               double Cth_amorphize_ = 1.1e-13);
    std::pair<double, double> simulate(double p_, double n_, double current_time_, bool selector_);
    bool pass_threshold(double threshold, std::string operation);

    double getTemperature() const { return T; }
    double getCrystalFraction() const { return cx; }
    double getResistance() const;

    double k_B = 8.617333e-5; // eV/K

    // ---- Electrical parameters ----
    double R_LRS, R_HRS, R_on, R_off;
    double R_LRS_variation, R_HRS_variation;
    double V_hold;
    double I_th;

    double n0, n1;      // n(cx) = n0 + n1*cx
    double Ea0, Ea1;    // Ea(cx) = Ea0 + Ea1*cx

    // ---- Thermal ----
    double Rth_crystallize, Cth_crystallize;           // Thermal parameters for SET (T < Tmelt)
    double Rth_amorphize, Cth_amorphize; // Thermal parameters for RESET (T > Tmelt)
    double Tamb, Tref;

    // ---- Crystallization ----
    double Gamma_a;
    double A_tau;

    // ---- Amorphization (RESET) ----
    double Tmelt;          // Melting temperature
    double tau_amorphize;  // Amorphization time constant

    // ---- State variables ----
    double cx;
    double T;
    double T_prev;  // Previous temperature to detect heating/cooling
    double time; // Time variable to track simulation time

    // ---- Internal helpers ----
    double Fermi(double x, double xth, double alpha = 1e-3) const;
    double I_alpha(double V) const;
    double I_on(double V) const;
    double V(double p, double n);

    void updateTemperature(double I, double V, double dt);
    void updateCrystallization(double dt);

    bool enable_device_variation;
    double set_CV;
    double reset_CV;
    std::mt19937 generator;
    std::normal_distribution<double> R_LRS_distribution;
    std::normal_distribution<double> R_HRS_distribution;
};

#endif
