#ifndef SKETCH_HPP
#define SKETCH_HPP

#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <stdexcept>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Función MEZCLAR (splitmix64, módulo 2^64 automático en uint64_t)
inline uint64_t mezclar(uint64_t z) {
    z += 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// Función ENTRADA(sigma, j, i)
inline double entrada(uint64_t sigma, uint64_t j, uint32_t ip) {
    uint64_t s = mezclar(sigma);
    uint64_t g = mezclar(s ^ j);
    uint64_t h = mezclar(g ^ static_cast<uint64_t>(ip));
    
    const double inv_2_52 = 1.0 / static_cast<double>(1ULL << 52); // 2^-52
    double u = (static_cast<double>(h >> 12) + 0.5) * inv_2_52;
    return std::tan(M_PI * (u - 0.5));
}

// Utilidad para calcular la mediana de un vector (modifica el orden del vector)
inline double calcular_mediana(std::vector<double>& v) {
    size_t n = v.size();
    if (n == 0) return 0.0;
    std::sort(v.begin(), v.end());
    if (n % 2 == 1) {
        return v[n / 2];
    } else {
        return 0.5 * (v[(n / 2) - 1] + v[n / 2]);
    }
}

// Estructura S = (y, k, sigma)
struct CauchySketch {
    int k;
    uint64_t sigma;
    std::vector<double> y;
    std::vector<uint64_t> g; // Semilla precalculada por fila: MEZCLAR(s ^ j)

    // INICIALIZAR(k, sigma)
    CauchySketch(int k_val, uint64_t sigma_val) 
        : k(k_val), sigma(sigma_val), y(k_val, 0.0), g(k_val) {
        uint64_t s = mezclar(sigma);
        for (int idx = 0; idx < k; ++idx) {
            uint64_t j = idx + 1; // j va de 1 a k
            g[idx] = mezclar(s ^ j);
        }
    }

    void limpiar() {
        std::fill(y.begin(), y.end(), 0.0);
    }

    // ACTUALIZAR(S, i, c)
    inline void actualizar(uint32_t ip, int64_t c) {
        double c_dbl = static_cast<double>(c);
        uint64_t ip_64 = static_cast<uint64_t>(ip);
        const double inv_2_52 = 1.0 / static_cast<double>(1ULL << 52);

        for (int idx = 0; idx < k; ++idx) {
            uint64_t h = mezclar(g[idx] ^ ip_64);
            double u = (static_cast<double>(h >> 12) + 0.5) * inv_2_52;
            y[idx] += c_dbl * std::tan(M_PI * (u - 0.5));
        }
    }
};

// ESTIMARDISTANCIA(Sa, Sb) con soporte opcional para prefijos k' <= k
inline double estimar_distancia(const CauchySketch& Sa, const CauchySketch& Sb, int k_prefijo = -1) {
    if (Sa.k != Sb.k || Sa.sigma != Sb.sigma) {
        throw std::invalid_argument("Los sketches deben tener el mismo k y sigma");
    }
    int k_uso = (k_prefijo > 0 && k_prefijo <= Sa.k) ? k_prefijo : Sa.k;

    std::vector<double> d(k_uso);
    for (int idx = 0; idx < k_uso; ++idx) {
        d[idx] = std::fabs(Sa.y[idx] - Sb.y[idx]);
    }
    return calcular_mediana(d);
}

#endif
