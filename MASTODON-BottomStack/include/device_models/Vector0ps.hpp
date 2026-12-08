#ifndef VECTOR_OPS_HPP
#define VECTOR_OPS_HPP

#include <vector>
#include <cmath>
#include <iostream>
#include <stdexcept>

class VectorOps {
public:
    // Vector addition: v1 + v2
    static std::vector<double> add(const std::vector<double>& v1, const std::vector<double>& v2);

    // Scalar multiplication: v * scalar
    static std::vector<double> scalarMultiply(const std::vector<double>& v, double scalar);

    // Cross product: v1 × v2 (only for 3D vectors)
    static std::vector<double> crossProduct(const std::vector<double>& v1, const std::vector<double>& v2);

    // Dot product: v1 · v2
    static double dotProduct(const std::vector<double>& v1, const std::vector<double>& v2);

    // Normalization: v / |v|
    static std::vector<double> normalize(const std::vector<double>& v);

    // Magnitude of a vector: |v|
    static double magnitude(const std::vector<double>& v);
};

#endif // VECTOR_OPS_HPP
