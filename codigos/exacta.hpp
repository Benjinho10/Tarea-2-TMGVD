// exacta.hpp Referencia exacta: tabla hash IP -> cuenta.
//
// Sólo se usa como referencia para medir el error del sketch: crece con el
// número de IPs distintas del intervalo, que es justo la memoria que el sketch
// evita. Direccionamiento abierto con sondeo lineal; casilla vacía <=> cuenta 0
// (así la IP 0.0.0.0 también es una clave válida). Crece al 50 % de ocupación,
// así que sirve también para la traza completa de 15 min (Act. 2.2), donde una
// tabla de capacidad fija podría llenarse.

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "sketch.hpp"   // mezclar()

class TablaExacta {
public:
    explicit TablaExacta(size_t capacidad_inicial = 1u << 16) { reservar(capacidad_inicial); }

    void sumar(uint32_t ip, uint64_t c = 1) {
        size_t p = posicion(ip);
        while (cuenta_[p] != 0 && clave_[p] != ip) p = (p + 1) & mascara_;
        if (cuenta_[p] == 0) {
            clave_[p] = ip;
            ++distintas_;
            total_ += c;
            cuenta_[p] = c;
            if (2 * distintas_ > clave_.size()) crecer();
            return;
        }
        cuenta_[p] += c;
        total_ += c;
    }

    uint64_t cuenta(uint32_t ip) const {
        size_t p = posicion(ip);
        while (cuenta_[p] != 0) {
            if (clave_[p] == ip) return cuenta_[p];
            p = (p + 1) & mascara_;
        }
        return 0;
    }

    // Vacía la tabla conservando la capacidad (se reutiliza en cada intervalo).
    void limpiar() {
        std::fill(cuenta_.begin(), cuenta_.end(), 0);
        distintas_ = 0;
        total_ = 0;
    }

    size_t distintas() const { return distintas_; }   // ||x||_0
    uint64_t total() const { return total_; }         // N = ||x||_1
    size_t capacidad() const { return clave_.size(); }
    size_t bytes() const { return clave_.size() * (sizeof(uint32_t) + sizeof(uint64_t)); }

    // Recorre los pares (ip, cuenta) con cuenta > 0.
    template <class F>
    void para_cada(F&& f) const {
        for (size_t p = 0; p < clave_.size(); ++p)
            if (cuenta_[p] != 0) f(clave_[p], cuenta_[p]);
    }

private:
    size_t posicion(uint32_t ip) const {
        return static_cast<size_t>(mezclar(ip)) & mascara_;
    }

    void reservar(size_t cap) {
        size_t c = 16;
        while (c < cap) c <<= 1;
        clave_.assign(c, 0);
        cuenta_.assign(c, 0);
        mascara_ = c - 1;
        distintas_ = 0;
        total_ = 0;
    }

    void crecer() {
        std::vector<uint32_t> k = std::move(clave_);
        std::vector<uint64_t> v = std::move(cuenta_);
        reservar(k.size() * 2);
        for (size_t p = 0; p < k.size(); ++p)
            if (v[p] != 0) sumar(k[p], v[p]);
    }

    std::vector<uint32_t> clave_;
    std::vector<uint64_t> cuenta_;
    size_t mascara_ = 0;
    size_t distintas_ = 0;
    uint64_t total_ = 0;
};

// ||a - b||_1 exacto.
inline uint64_t distancia_l1(const TablaExacta& a, const TablaExacta& b) {
    uint64_t L = 0;
    a.para_cada([&](uint32_t ip, uint64_t ca) {
        const uint64_t cb = b.cuenta(ip);
        L += ca > cb ? ca - cb : cb - ca;
    });
    b.para_cada([&](uint32_t ip, uint64_t cb) {
        if (a.cuenta(ip) == 0) L += cb;
    });
    return L;
}
