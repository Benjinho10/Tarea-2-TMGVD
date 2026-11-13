#ifndef CACHE_HPP
#define CACHE_HPP

#include <vector>
#include <cstdint>
#include "sketch.hpp"

struct SlotCache {
    uint32_t ip = 0;
    int64_t cuenta = 0;
    bool ocupado = false;
};

struct CacheFijo {
    size_t B;
    std::vector<SlotCache> tabla;
    uint64_t llamadas_actualizar = 0;
    uint64_t paquetes_registrados = 0;

    // INICIALIZARCACHE(B)
    CacheFijo(size_t capacidad_B) : B(capacidad_B), tabla(capacidad_B) {}

    // REGISTRAR(S, K, i)
    inline void registrar(CauchySketch& S, uint32_t ip) {
        paquetes_registrados++;
        
        // Si B == 0, modo sin cache (actualiza directo por paquete)
        if (B == 0) {
            S.actualizar(ip, 1);
            llamadas_actualizar++;
            return;
        }

        // Indexacion O(1) usando splitmix64 sobre la IP
        size_t pos = static_cast<size_t>(mezclar(static_cast<uint64_t>(ip)) % B);
        SlotCache& slot = tabla[pos];

        if (!slot.ocupado) {
            slot.ip = ip;
            slot.cuenta = 1;
            slot.ocupado = true;
        } else if (slot.ip == ip) {
            slot.cuenta += 1;
        } else {
            // Colision: descargamos la IP anterior al sketch y ponemos la nueva
            S.actualizar(slot.ip, slot.cuenta);
            llamadas_actualizar++;
            slot.ip = ip;
            slot.cuenta = 1;
        }
    }

    // VACIAR(S, K)
    inline void vaciar(CauchySketch& S) {
        if (B == 0) return;
        for (size_t pos = 0; pos < B; ++pos) {
            if (tabla[pos].ocupado && tabla[pos].cuenta > 0) {
                S.actualizar(tabla[pos].ip, tabla[pos].cuenta);
                llamadas_actualizar++;
                tabla[pos].cuenta = 0;
                tabla[pos].ocupado = false;
            }
        }
    }

    // Fraccion de llamadas phi_B = llamadas_a_ACTUALIZAR / paquetes
    double phi() const {
        if (paquetes_registrados == 0) return 0.0;
        return static_cast<double>(llamadas_actualizar) / static_cast<double>(paquetes_registrados);
    }

    void reset_metricas() {
        llamadas_actualizar = 0;
        paquetes_registrados = 0;
    }
};

#endif
