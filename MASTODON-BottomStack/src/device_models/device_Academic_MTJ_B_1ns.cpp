#include "../../include/device_models/device_Academic_MTJ_B_1ns.hpp"
#include "../../include/device_models/Vector0ps.hpp"
#include "../../include/device_models/constants.hpp"

using namespace std;

Device_MTJ::Device_MTJ(vector<double> m_initial_, 
                           double R_off_, 
                           int seed_,
                           bool enable_device_variation_,
                           double set_CV_,
                           double reset_CV_,
                           double R_LRS_,
                           double R_HRS_,
                           double TMR_) :
                           m_initial(m_initial_),
                           TMR(TMR_),
                           R_LRS(R_LRS_),
                           R_HRS(R_HRS_),
                           R_off(R_off_),
                           S(pi*this->dx*this->dy/4.0),
                           V(S*this->dz),
                           enable_device_variation(enable_device_variation_),
                           set_CV(set_CV_),
                           reset_CV(reset_CV_)
{
    this->m0 = {m_initial_[0], m_initial_[1], m_initial_[2]};

    if (!this->enable_device_variation)
    {
        this->dx_varation = this->dx;
        this->dy_varation = this->dy;
        this->dz_varation = this->dz;
        this->Spin_efficiency_variation = this->Spin_efficiency;
        this->R_LRS_variation = this->R_LRS;
        this->R_HRS_variation = this->R_HRS;
        this->TMR_variation = (this->R_HRS_variation / this->R_LRS_variation) - 1;
    }
    else
    {
        std::mt19937 generator(seed_);
        std::normal_distribution<double> dx_dy_distribution(this->dx, 0.0*this->dx);
        std::normal_distribution<double> dz_distribution(this->dz, 0.0*this->dz);
        std::normal_distribution<double> Spin_efficiency_distribution(this->Spin_efficiency, 0.0*this->Spin_efficiency);
        std::normal_distribution<double> R_LRS_distribution(this->R_LRS, set_CV*this->R_LRS);
        std::normal_distribution<double> R_HRS_distribution(this->R_HRS, reset_CV*this->R_HRS);
        this->dx_varation = dx_dy_distribution(generator);
        this->dy_varation = dx_dy_distribution(generator);
        this->dz_varation = dz_distribution(generator);
        this->Spin_efficiency_variation = Spin_efficiency_distribution(generator);
        this->R_LRS_variation = R_LRS_distribution(generator);
        this->R_HRS_variation = R_HRS_distribution(generator);
        this->TMR_variation = (this->R_HRS_variation / this->R_LRS_variation) - 1;
    }

    this->S = pi * this->dx_varation * this->dy_varation / 4.0;
    this->V = this->S * this->dz_varation;

    // Start the free layer tilted by the thermal equilibrium angle instead of exactly on the easy axis,
    // where the spin-transfer torque is zero and switching cannot start
    double K_eff = this->Ku - mu0*this->Ms*this->Ms/2;
    if (K_eff > 0)
    {
        double Delta = K_eff*this->V/(kB*this->Tem);
        double theta0 = sqrt(1/(2*Delta));
        double theta = acos(max(-1.0, min(1.0, this->m0[2])));
        double phi = atan2(this->m0[1], this->m0[0]);
        theta = max(theta0, min(pi - theta0, theta));
        this->m0 = {sin(theta)*cos(phi), sin(theta)*sin(phi), cos(theta)};
    }
}

pair<double, double> Device_MTJ::simulate(double T1, double T2, double delta_t, bool first_step, bool selector)
{
    vector<double> Heff1;
    vector<double> Heff2;
    vector<double> dm1;
    vector<double> dm2;
    vector<double> dmtemp1;
    vector<double> dmtemp2;
    vector<double> m0temp1;
    vector<double> m0temp2;

    if (first_step)
    {
        this->m_state[0] = this->m0[0];
        this->m_state[1] = this->m0[1];
        this->m_state[2] = this->m0[2];
    }

    this->voltage_matrix = T1 - T2;
    if (selector)
    {
        this->TMR_current = TMR_Voltage_dependence(this->voltage_matrix, this->V_h_plus, this->V_h_minus, this->TMR_variation);
        this->resistance = TMR_read(this->m_state, this->m_reference, this->TMR_current);
        this->J_matrix = this->voltage_matrix/this->resistance/this->S*this->Spin_efficiency_variation; 

        this->C1 = -1/(1+this->alpha*this->alpha)*gamma*mu0;
        this->C2 = this->alpha*this->C1;
        this->Hs = (hbar*this->J_matrix)/(2*ELEMENTARY_CHARGE*this->Ms*this->dz_varation*mu0);
        this->C3 = gamma*this->Hs*this->alpha/(1+this->alpha*this->alpha)*mu0;
        this->C4 = -this->C3/this->alpha;

        // No thermal field: the initial tilt set in the constructor starts the switching
        this->H_th = {0, 0, 0};
        Heff1 = Effective_field_calculation(this->m0, this->H_th);
        dm1 = dm_calculation(this->m0, Heff1, this->C1, this->C2, this->C3, this->C4);
        dmtemp1 = VectorOps::scalarMultiply(dm1, delta_t);
        m0temp1 = VectorOps::add(this->m0, dmtemp1);

        Heff2 = Effective_field_calculation(m0temp1, this->H_th);
        dm2 = dm_calculation(m0temp1, Heff2, this->C1, this->C2, this->C3, this->C4);
        dmtemp2 = VectorOps::scalarMultiply(dm2, delta_t);
        m0temp2 = VectorOps::add(this->m0, dmtemp2);

        this->m0 = VectorOps::add(m0temp1, m0temp2);
        this->m0 = VectorOps::scalarMultiply(this->m0, 0.5);
        this->m0 = VectorOps::normalize(this->m0);

        this->m_state = this->m0;
    
        // Resistance at the applied bias (TMR_current was computed for T1 - T2 above), using the updated magnetization
        this->resistance = TMR_read(this->m0, this->m_reference, this->TMR_current);
    }

    if (selector)
    {
        this->I_read = this->voltage_matrix/this->resistance;
    }
    else
    {
        this->I_read = this->voltage_matrix/this->R_off;
    }

    double state = (this->m_state[2] + 1)/2;  // Scaling m_state[2] from [-1, 1] to [0, 1]
    return make_pair(state, this->I_read);
}

double Device_MTJ::TMR_Voltage_dependence(double V_app, double V_h_plus, double V_h_minus, double TMR0){
    double V_ratio = (V_app > 0) ? (V_app/V_h_plus) : (V_app/V_h_minus);
    return TMR0/(1+V_ratio*V_ratio);
}

double Device_MTJ::TMR_read(vector<double> m_free_layer, vector<double> m_reference, double TMR_c)
{
    double dot_reference = VectorOps::dotProduct(m_free_layer,m_reference);
    double Resis = this->R_LRS_variation*(1+TMR_c/2*(1-dot_reference));
    return Resis; // the return quantity may vary among resistance, voltage and current according to the reading method
}

vector<double> Device_MTJ::Effective_field_calculation(vector<double> m_free_layer, vector<double> H_th)
{
    std::vector<double> Hk;
    double Hk_dot_temp = VectorOps::dotProduct(this->n_anisotropy, m_free_layer);
    Hk = VectorOps::scalarMultiply(this->n_anisotropy, 2*this->Ku/mu0/this->Ms*Hk_dot_temp);

    std::vector<double> Hdemag = {
        -m_free_layer[0]* this->Ms * this->N_demag[0],
        -m_free_layer[1]* this->Ms * this->N_demag[1],
        -m_free_layer[2]* this->Ms * this->N_demag[2]};

    std::vector<double> Htemp1 = VectorOps::add(Hk, H_th);
    std::vector<double> Htemp2 = VectorOps::add(Hdemag, this->H_app);
    std::vector<double> Heff = VectorOps::add(Htemp1, Htemp2);
    return Heff;
}

vector<double> Device_MTJ::dm_calculation(vector<double> m_free_layer, vector<double> H_eff, double C1, double C2, double C3, double C4)
{
    vector<double> term1;
    vector<double> term2;
    vector<double> term3;
    vector<double> term4;
    term1 = VectorOps::crossProduct(m_free_layer, H_eff);
    term2 = VectorOps::crossProduct(m_free_layer, term1);
    term3 = VectorOps::crossProduct(m_free_layer, this->m_spin);
    term4 = VectorOps::crossProduct(m_free_layer, term3);
    term1 = VectorOps::scalarMultiply(term1, C1);
    term2 = VectorOps::scalarMultiply(term2, C2);
    term3 = VectorOps::scalarMultiply(term3, C3);
    term4 = VectorOps::scalarMultiply(term4, C4);

    vector<double> dmtemp1 = VectorOps::add(term1, term2);
    vector<double> dmtemp2 = VectorOps::add(term3, term4);
    vector<double> dm = VectorOps::add(dmtemp1, dmtemp2);
    return dm;
}

// Vector addition
vector<double> VectorOps::add(const std::vector<double>& v1, const std::vector<double>& v2) {
    if (v1.size() != v2.size()) {
        throw std::invalid_argument("Vectors must be of the same size for addition.");
    }
    std::vector<double> result(v1.size());
    for (size_t i = 0; i < v1.size(); ++i) {
        result[i] = v1[i] + v2[i];
    }
    return result;
}

// Scalar multiplication
vector<double> VectorOps::scalarMultiply(const std::vector<double>& v, double scalar) 
{
    std::vector<double> result(v.size());
    for (size_t i = 0; i < v.size(); ++i) {
        result[i] = v[i] * scalar;
    }
    return result;
}

// Cross product (only for 3D vectors)
vector<double> VectorOps::crossProduct(const std::vector<double>& v1, const std::vector<double>& v2) {
    if (v1.size() != 3 || v2.size() != 3) {
        throw std::invalid_argument("Cross product is defined only for 3D vectors.");
    }
    return {
        v1[1] * v2[2] - v1[2] * v2[1],
        v1[2] * v2[0] - v1[0] * v2[2],
        v1[0] * v2[1] - v1[1] * v2[0]
    };
}

// Dot product
double VectorOps::dotProduct(const std::vector<double>& v1, const std::vector<double>& v2) {
    if (v1.size() != v2.size()) {
        throw std::invalid_argument("Vectors must be of the same size for dot product.");
    }
    double result = 0.0;
    for (size_t i = 0; i < v1.size(); ++i) {
        result += v1[i] * v2[i];
    }
    return result;
}

// Magnitude of the vector
double VectorOps::magnitude(const std::vector<double>& v) {
    double sum = 0.0;
    for (double component : v) {
        sum += component * component;
    }
    return std::sqrt(sum);
}

// Normalization
vector<double> VectorOps::normalize(const std::vector<double>& v) {
    double mag = magnitude(v);
    if (mag == 0) {
        throw std::runtime_error("Cannot normalize a zero vector.");
    }
    return scalarMultiply(v, 1.0 / mag);
}

bool Device_MTJ::pass_threshold(double threshold, std::string operation)
{
     double state = (this->m_state[2] + 1)/2;
	if (operation == "SET")
	{
		return state >= threshold;
	}
	else if (operation == "RESET")
	{
		return state <= threshold;
	}
	else if (operation == "NOR_0_0")
	{
		return state >= threshold;
	}
	else if (operation == "NOR_0_1" || operation == "NOR_1_0" || operation == "NOR_1_1")
	{
		return state <= threshold;
	}
	else
	{
		throw std::invalid_argument("Invalid operation type. Must be 'SET' or 'RESET'.");
	}
}