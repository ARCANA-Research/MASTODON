#include "../../include/device_models/device_Academic_PCM_A.hpp"

Device_PCM::Device_PCM(double initial_state_,
                       double R_off_,
                       int seed_,
                       bool enable_device_variation_,
                       double set_CV_,
                       double reset_CV_,
                       double R_LRS_,
                       double R_HRS_,
                       double R_on_,
                       double V_hold_,
                       double I_th_,
                       double n0_,
                       double n1_,
                       double Ea0_,
                       double Ea1_,
                       double Rth_crystallize_,
                       double Cth_crystallize_,
                       double Tamb_,
                       double Tref_,
                       double Gamma_a_,
                       double A_tau_,
                       double Tmelt_,
                       double tau_amorphize_,
                       double Rth_amorphize_,
                       double Cth_amorphize_) :
                       R_LRS(R_LRS_),
                       R_HRS(R_HRS_),
                       R_on(R_on_),
                       R_off(R_off_),
                       V_hold(V_hold_),
                       I_th(I_th_),
                       n0(n0_),
                       n1(n1_),
                       Ea0(Ea0_),
                       Ea1(Ea1_),
                       Rth_crystallize(Rth_crystallize_),
                       Cth_crystallize(Cth_crystallize_),
                       Rth_amorphize(Rth_amorphize_),
                       Cth_amorphize(Cth_amorphize_),
                       Tamb(Tamb_),
                       Tref(Tref_),
                       Gamma_a(Gamma_a_),
                       A_tau(A_tau_),
                       Tmelt(Tmelt_),
                       tau_amorphize(tau_amorphize_),
                       cx(initial_state_),
                       T(Tamb_),
                       T_prev(Tamb_),
                       time(0.0),
                       enable_device_variation(enable_device_variation_),
                       set_CV(set_CV_),
                       reset_CV(reset_CV_),
                       generator(seed_),
                       R_LRS_distribution(R_LRS_, set_CV*R_LRS_), 
                       R_HRS_distribution(R_HRS_, reset_CV*R_HRS_)
{
    if (!this->enable_device_variation)
    {
        this->R_LRS_variation = this->R_LRS;
        this->R_HRS_variation = this->R_HRS;
    }
    else
    {
        this->R_LRS_variation = this->R_LRS_distribution(this->generator);
        this->R_HRS_variation = this->R_HRS_distribution(this->generator);
    }
}

std::pair<double, double> Device_PCM::simulate(double p_, 
                                               double n_, 
                                               double current_time_, 
                                               bool selector_)
{
    double dt = current_time_ - this->time;
    this->time = current_time_;
    if (!selector_)
    {
        return {cx, V(p_, n_)/this->R_off};
    }
    else
    {
        double Ioff = I_alpha(V(p_, n_));

        // Threshold blending
        double Fth = Fermi(Ioff, this->I_th);
        double Fvh = Fermi(V(p_, n_), this->V_hold);
        double I = Ioff + Fth * (-Ioff + Fvh * this->I_on(V(p_, n_)));

        updateTemperature(I, V(p_, n_), dt);
        updateCrystallization(dt);

        return {cx, I};
    }
}

double Device_PCM::Fermi(double x, double xth, double alpha) const
{
    return 1.0 / (1.0 + std::exp(-(x - xth) / alpha));
}

double Device_PCM::I_alpha(double V) const
{
    double R = this->R_LRS_variation * this->cx + this->R_HRS_variation * (1.0 - this->cx);
    double n = this->n0 + this->n1 * this->cx;
    double Ea = this->Ea0 + this->Ea1 * this->cx;

    double tempFactor = std::exp(Ea / k_B * (1.0/this->T - 1.0/this->Tref));

    return (std::exp(n * V) - 1.0) / (n * R * tempFactor);
}

double Device_PCM::I_on(double V) const
{
    return (V - this->V_hold) / this->R_on;
}

void Device_PCM::updateTemperature(double I, double V, double dt)
{
    // Use different thermal parameters based on temperature regime
    double Rth_eff = (this->T > this->Tmelt) ? this->Rth_amorphize : this->Rth_crystallize;
    double Cth_eff = (this->T > this->Tmelt) ? this->Cth_amorphize : this->Cth_crystallize;
    
    double dTdt = (I * V - (this->T - this->Tamb) / Rth_eff) / Cth_eff;
    this->T_prev = this->T; 
    this->T += dTdt * dt;
}

void Device_PCM::updateCrystallization(double dt)
{
    if (this->T > this->Tmelt) 
    {
        double dcdt = -this->cx / this->tau_amorphize;
        this->cx += dcdt * dt;
    }
    // SET operation: crystallization only when heating (T > T_prev) and T < Tmelt
    else if (this->T > this->T_prev) {
        double tau = this->A_tau * std::exp(this->Gamma_a / (k_B * this->T));
        double dcdt = (1.0 - this->cx) / tau;
        this->cx += dcdt * dt;
    }
    // else: cooling phase (T <= T_prev) - no crystallization, maintain current cx
    
    // Clamp cx to [0, 1]
    if (this->cx > 1.0)
        this->cx = 1.0;
    else if (this->cx < 0.0)
        this->cx = 0.0;
}

double Device_PCM::V(double p, double n)
{
    return p - n;
}

double Device_PCM::getResistance() const
{
    return this->R_LRS_variation * this->cx + this->R_HRS_variation * (1.0 - this->cx);
}

bool Device_PCM::pass_threshold(double threshold, std::string operation)
{
	if (operation == "SET")
	{
		return this->cx >= threshold;
	}
	else if (operation == "RESET")
	{
		return this->cx <= threshold;
	}
	else if (operation == "NOR_0_0")
	{
		return this->cx >= threshold;
	}
	else if (operation == "NOR_0_1" || operation == "NOR_1_0" || operation == "NOR_1_1")
	{
		return this->cx <= threshold;
	}
	else
	{
		throw std::invalid_argument("Invalid operation type. Must be 'SET' or 'RESET'.");
	}
}