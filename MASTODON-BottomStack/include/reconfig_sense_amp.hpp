#pragma once

#include <iostream>
#include <iomanip>


class ReconfigSenseAmp
{
    private:
        /// @brief Read voltage
        double V_READ;
        /// @brief Resistance for parallel alignment
        double R_P;
        /// @brief Resistance for anti-parallel alignment
        double R_AP;
        /// @brief Reference resistance for read operation
        double R_ref_READ;
        /// @brief Reference resistance for OR2
        double R_ref_OR2;
        /// @brief Reference resistance for AND2
        double R_ref_AND2;
        /// @brief Reference resistance for OR3
        double R_ref_OR3; 
        /// @brief Reference resistance for AND3
        double R_ref_AND3;
        /// @brief Reference resistance for MAJ
        double R_ref_MAJ;
        /// @brief Reference current for read operation
        double I_ref_READ;
        /// @brief Reference current for OR2
        double I_ref_OR2;
        /// @brief Reference current for AND2
        double I_ref_AND2;
        /// @brief Reference current for OR3
        double I_ref_OR3;
        /// @brief Reference current for AND3
        double I_ref_AND3;
        /// @brief Reference current for MAJ
        double I_ref_MAJ;

    public:
        /**
         * @brief Construct a new Reconfig Sense Amp object
         * 
         * @param V_READ_ Read voltage
         * @param R_P_ Resistance for parallel alignment
         * @param R_AP_ Resistance for anti-parallel alignment
         */
        ReconfigSenseAmp(double V_READ_, 
                         double R_P_, 
                         double R_AP_);

        /**
         * @brief Simulates the Reconfigurable Sense Amplifier
         * 
         * @param I_sense_ Current flowing into the sense amplifier
         * @param READ_ `true` if you want to perform READ operation, `false` otherwise
         * @param OR2_ `true` if you want to perform OR2 operation, `false` otherwise
         * @param AND2_ `true` if you want to perform AND2 operation, `false` otherwise
         * @param OR3_ `true` if you want to perform OR3 operation, `false` otherwise
         * @param AND3_ `true` if you want to perform AND3 operation, `false` otherwise
         * @param MAJ_ `true` if you want to perform MAJ operation, `false` otherwise
         * @return `int` representing the output of the operation where `1` represents logic 1 and `0` represents logic 0 
         */
        int simulate(double I_sense_, 
                     bool READ_, 
                     bool OR2_, 
                     bool AND2_, 
                     bool OR3_, 
                     bool AND3_, 
                     bool MAJ_);
};