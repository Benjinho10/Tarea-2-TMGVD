#include <iostream>
#include <iomanip>
#include <cassert>
#include "sketch.hpp"

int main() {
    std::cout << "=========================================================\n";
    std::cout << "  ACTIVIDAD 1.2: VERIFICACION DE PESOS Y SKETCH\n";
    std::cout << "=========================================================\n\n";

    // 1. Valores de referencia (Seccion 3.6)
    std::cout << "[1] Valores de referencia (Pag. 7):\n";
    uint64_t m0 = mezclar(0);
    std::cout << "  MEZCLAR(0) = 0x" << std::hex << std::uppercase << m0 << std::dec << "\n";
    assert(m0 == 0xE220A8397B1DCDAFULL);

    uint32_t ip_ref = 0xC0A80001; // 192.168.0.1
    std::cout << std::fixed << std::setprecision(9);
    std::cout << "  ENTRADA(42, 1, 192.168.0.1) = " << entrada(42, 1, ip_ref) << "\n";
    std::cout << "  ENTRADA(42, 2, 192.168.0.1) = " << entrada(42, 2, ip_ref) << "\n";
    std::cout << "  ENTRADA(42, 3, 192.168.0.1) = " << entrada(42, 3, ip_ref) << "\n\n";

    // 2. Determinismo: misma tupla (sigma, j, i) entrega siempre el mismo valor
    std::cout << "[2] Comprobacion de determinismo en ENTRADA(sigma, j, i):\n";
    bool determinista = true;
    for (uint32_t i = 1; i <= 1000; ++i) {
        double v1 = entrada(12345, (i % 512) + 1, i * 2654435761U);
        double v2 = entrada(12345, (i % 512) + 1, i * 2654435761U);
        if (v1 != v2) {
            determinista = false;
            break;
        }
    }
    std::cout << "  Resultado sobre 1,000 tuplas repetidas: " 
              << (determinista ? "OK (100% determinista)" : "ERROR") << "\n\n";
    assert(determinista);

    // 3. Mediana de |C_ji| ~= 1 sobre al menos 10^6 entradas
    std::cout << "[3] Mediana de |C_ji| sobre 1,000,000 de entradas:\n";
    const int N_MUESTRAS = 1000000;
    std::vector<double> muestras(N_MUESTRAS);
    uint64_t sigma_test = 42;
    // Generamos 1,000 filas x 1,000 IPs = 10^6 entradas
    int idx = 0;
    for (uint64_t j = 1; j <= 1000; ++j) {
        for (uint32_t ip = 1; ip <= 1000; ++ip) {
            muestras[idx++] = std::fabs(entrada(sigma_test, j, ip));
        }
    }
    double med_pesos = calcular_mediana(muestras);
    std::cout << std::setprecision(6);
    std::cout << "  mediana(|C_ji|) en 10^6 entradas = " << med_pesos 
              << " (Esperado: ~1.000000, error = " << std::fabs(med_pesos - 1.0) << ")\n\n";

    // 4. Sketch con una sola IP con cuenta c contra un sketch vacio
    std::cout << "[4] Estimacion para 1 sola IP con cuenta c = 10,000 vs Sketch vacio:\n";
    int64_t c_real = 10000;
    CauchySketch s_uno(512, 42);
    CauchySketch s_vacio(512, 42);
    s_uno.actualizar(ip_ref, c_real); // Insertamos 1 sola IP con cuenta 10,000

    for (int k_eval : {32, 128, 512}) {
        double l_est = estimar_distancia(s_uno, s_vacio, k_eval);
        double err_rel = std::fabs(l_est - c_real) / static_cast<double>(c_real) * 100.0;
        std::cout << "  k = " << std::setw(3) << k_eval 
                  << " -> L_estimado = " << std::setw(10) << std::setprecision(2) << l_est 
                  << " (Real = " << c_real << ", Error rel = " << err_rel << "%)\n";
    }

    return 0;
}
