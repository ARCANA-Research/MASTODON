#include "../include/reconfig_sense_amp.hpp"

using namespace std;

ReconfigSenseAmp::ReconfigSenseAmp(double V_READ_, 
                                   double R_P_, 
                                   double R_AP_)
{
    this->V_READ = V_READ_;
    this->R_P = R_P_;
    this->R_AP = R_AP_;

    double R_ref_PP = (this->R_P * this->R_P) / (this->R_P + this->R_P);
    double R_ref_PAP = (this->R_AP * this->R_P) / (this->R_AP + this->R_P);
    double R_ref_APAP = (this->R_AP * this->R_AP) / (this->R_AP + this->R_AP);
    double R_ref_PPP = (this->R_P * this->R_P * this->R_P) / (this->R_P * this->R_P + this->R_P * this->R_P + this->R_P * this->R_P);
    double R_ref_PPAP = (this->R_AP * this->R_P * this->R_P) / (this->R_AP * this->R_P + this->R_AP * this->R_P + this->R_P * this->R_P);
    double R_ref_PAPAP = (this->R_AP * this->R_AP * this->R_P) / (this->R_AP * this->R_AP + this->R_AP * this->R_P + this->R_AP * this->R_P);
    double R_ref_APAPAP = (this->R_AP * this->R_AP * this->R_AP) / (this->R_AP * this->R_AP + this->R_AP * this->R_AP + this->R_AP * this->R_AP);
    
    this->R_ref_READ = (this->R_P + this->R_AP)/2; 
    this->I_ref_READ = this->V_READ / this->R_ref_READ; // Reference current for read operation

    this->R_ref_AND2 = (R_ref_PP + R_ref_PAP)/2;
    this->I_ref_AND2 = this->V_READ / this->R_ref_AND2; // Reference current for AND2

    this->R_ref_OR2 = (R_ref_PAP + R_ref_APAP)/2;
    this->I_ref_OR2 = this->V_READ / this->R_ref_OR2; // Reference current for OR2

    this->R_ref_AND3 = (R_ref_PPP + R_ref_PPAP)/2;
    this->I_ref_AND3 = this->V_READ / this->R_ref_AND3; // Reference current for AND3

    this->R_ref_OR3 = (R_ref_PAPAP + R_ref_APAPAP)/2;
    this->I_ref_OR3 = this->V_READ / this->R_ref_OR3; // Reference current for OR3

    this->R_ref_MAJ = (R_ref_PPAP + R_ref_PAPAP)/2;
    this->I_ref_MAJ = this->V_READ / this->R_ref_MAJ; // Reference current for MAJ
}

int ReconfigSenseAmp::simulate(double I_sense_, 
                               bool READ_, 
                               bool OR2_, 
                               bool AND2_, 
                               bool OR3_, 
                               bool AND3_, 
                               bool MAJ_)
{
    if (READ_) 
    {
        if (I_sense_ < this->I_ref_READ)
            return 0;
        else 
            return 1;
    } 
    else if (OR2_) 
    {
        if (I_sense_ < this->I_ref_OR2)
            return 0;
        else 
            return 1;
    } 
    else if (AND2_) 
    {
        if (I_sense_ < this->I_ref_AND2)
            return 0;
        else 
            return 1;
    } 
    else if (OR3_) 
    {
        if (I_sense_ < this->I_ref_OR3)
            return 0;
        else 
            return 1;
    } 
    else if (AND3_) 
    {
        if (I_sense_ < this->I_ref_AND3)
            return 0;
        else 
            return 1;
    }
    else if (MAJ_) 
    {
        if (I_sense_ < this->I_ref_MAJ)
            return 0;
        else 
            return 1;
    }
    else
    {
        return -1;
    }
}