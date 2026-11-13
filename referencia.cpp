#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cmath>
#include <vector>
#include <algorithm>
#include "registro.hpp"
#include "sketch.hpp"
#include "cache.hpp"

// Tabla hash rapida en memoria contigua (Linear Probing)
struct FastHashMap {
    static constexpr size_t CAP = 1 << 23; // 8,388,608 slots
    static constexpr size_t MASK = CAP - 1;

    std::vector<uint32_t> keys;
    std::vector<int64_t> counts;
    std::vector<uint32_t> version_slot;
    std::vector<size_t> usados;
    uint32_t version_actual = 1;

    FastHashMap() : keys(CAP, 0), counts(CAP, 0), version_slot(CAP, 0) {
        usados.reserve(1000000);
    }

    inline void clear() {
        version_actual++;
        if (version_actual == 0) {
            std::fill(version_slot.begin(), version_slot.end(), 0);
            version_actual = 1;
        }
        usados.clear();
    }

    inline void increment(uint32_t ip) {
        size_t pos = static_cast<size_t>(mezclar(ip)) & MASK;
        while (true) {
            if (version_slot[pos] != version_actual) {
                version_slot[pos] = version_actual;
                keys[pos] = ip;
                counts[pos] = 1;
                usados.push_back(pos);
                return;
            }
            if (keys[pos] == ip) {
                counts[pos]++;
                return;
            }
            pos = (pos + 1) & MASK;
        }
    }

    inline int64_t get(uint32_t ip) const {
        size_t pos = static_cast<size_t>(mezclar(ip)) & MASK;
        while (version_slot[pos] == version_actual) {
            if (keys[pos] == ip) return counts[pos];
            pos = (pos + 1) & MASK;
        }
        return 0;
    }

    size_t size() const { return usados.size(); }
};

int64_t calcular_L1_exacto(const FastHashMap& a, const FastHashMap& b) {
    int64_t diff = 0;
    for (size_t pos : a.usados) {
        uint32_t ip = a.keys[pos];
        int64_t ca = a.counts[pos];
        int64_t cb = b.get(ip);
        diff += std::llabs(ca - cb);
    }
    for (size_t pos : b.usados) {
        uint32_t ip = b.keys[pos];
        if (a.get(ip) == 0) {
            diff += b.counts[pos];
        }
    }
    return diff;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "Uso: %s <ruta_traza.bin> [T_segundos=10] [B_cache=4096]\n", argv[0]);
        return 1;
    }

    const char* ruta = argv[1];
    uint64_t T_seg = (argc >= 3) ? std::strtoull(argv[2], nullptr, 10) : 10;
    size_t B_val   = (argc >= 4) ? std::strtoull(argv[3], nullptr, 10) : 4096;
    uint64_t T_us  = T_seg * 1000000ULL;

    FILE* fp = std::fopen(ruta, "rb");
    if (!fp) {
        std::perror("No se pudo abrir la traza .bin");
        return 1;
    }

    FastHashMap tabla_actual, tabla_anterior;

    uint64_t sigma = 42;
    int k = 512;
    CauchySketch A_cache(k, sigma), P_cache(k, sigma);
    CacheFijo K_cache(B_val);

    CauchySketch A_sincache(k, sigma), P_sincache(k, sigma);
    bool validacion_cache_impresa = false;

    uint64_t t0 = 0, t_ultimo = 0;
    uint64_t N_A = 0, N_P = 0;
    uint64_t q = 1;
    uint64_t total_paquetes = 0;
    uint64_t comparaciones_emitidas = 0;
    size_t max_ips_distintas = 0;

    const size_t BATCH = 65536;
    std::vector<Record> buffer(BATCH);
    size_t leidos = 0;

    std::fprintf(stderr, "Procesando %s (T=%llus, B=%zu)...\n", ruta, (unsigned long long)T_seg, B_val);

    while ((leidos = std::fread(buffer.data(), sizeof(Record), BATCH, fp)) > 0) {
        for (size_t idx = 0; idx < leidos; ++idx) {
            const Record& rec = buffer[idx];
            if (total_paquetes == 0) {
                t0 = rec.ts_us;
            }
            if (rec.ts_us < t_ultimo) {
                // Paquete fuera de orden; ajustamos t_ultimo pero no alteramos t0
            }
            t_ultimo = rec.ts_us;
            total_paquetes++;

            // Proteccion anti-bucle infinito por saltos extraños de timestamp (> 1 hora en un solo salto)
            if (rec.ts_us > t0 + (q + 3600) * T_us) {
                t0 = rec.ts_us - q * T_us; 
            }

            while (rec.ts_us > t0 + q * T_us) {
                max_ips_distintas = std::max(max_ips_distintas, tabla_actual.size());

                // Vaciar siempre el cache al cerrar el intervalo actual
                K_cache.vaciar(A_cache);

                if (q >= 2) {
                    int64_t L_exacto = calcular_L1_exacto(tabla_actual, tabla_anterior);
                    comparaciones_emitidas++;

                    if (q == 2 && !validacion_cache_impresa) {
                        double L_con_cache = estimar_distancia(A_cache, P_cache);
                        double L_sin_cache = estimar_distancia(A_sincache, P_sincache);
                        double diff_rel = std::fabs(L_con_cache - L_sin_cache) / L_sin_cache;

                        std::fprintf(stderr, "\n=========================================================\n");
                        std::fprintf(stderr, "  VALIDACION DE CACHE (q=2, T=%llus, k=512, B=%zu)\n", (unsigned long long)T_seg, B_val);
                        std::fprintf(stderr, "=========================================================\n");
                        std::fprintf(stderr, "  L_exacto (referencia)    = %lld\n", (long long)L_exacto);
                        std::fprintf(stderr, "  L_hat (con cache B=%zu) = %.12f\n", B_val, L_con_cache);
                        std::fprintf(stderr, "  L_hat (sin cache)        = %.12f\n", L_sin_cache);
                        std::fprintf(stderr, "  Diferencia relativa      = %.6e\n", diff_rel);
                        std::fprintf(stderr, "  Fraccion llamadas phi_B  = %.4f\n\n", K_cache.phi());
                        validacion_cache_impresa = true;
                    }
                }

                std::swap(tabla_actual, tabla_anterior);
                tabla_actual.clear();

                // Rotar sketches A y P
                std::swap(P_cache.y, A_cache.y);
                A_cache.limpiar();
                std::swap(P_sincache.y, A_sincache.y);
                A_sincache.limpiar();

                N_P = N_A;
                N_A = 0;
                q++;
            }

            tabla_actual.increment(rec.dst);
            N_A++;

            K_cache.registrar(A_cache, rec.dst);
            if (q <= 2) {
                A_sincache.actualizar(rec.dst, 1);
            }
        }

        if (total_paquetes % (BATCH * 200) == 0) {
            std::fprintf(stderr, "  -> %llu M paquetes procesados...\n", (unsigned long long)(total_paquetes / 1000000));
        }
    }

    std::fclose(fp);

    double D_seg = static_cast<double>(t_ultimo - t0) / 1e6;
    uint64_t Q_teorico = static_cast<uint64_t>(std::ceil(D_seg / static_cast<double>(T_seg)));

    std::fprintf(stderr, "\n=========================================================\n");
    std::fprintf(stderr, "  REFERENCIA EXACTA: RESUMEN DE TRAZA (%s)\n", ruta);
    std::fprintf(stderr, "=========================================================\n");
    std::fprintf(stderr, "  Paquetes totales leidos  = %llu\n", (unsigned long long)total_paquetes);
    std::fprintf(stderr, "  Duracion D (s)           = %.6f s\n", D_seg);
    std::fprintf(stderr, "  Intervalo T (s)          = %llu s\n", (unsigned long long)T_seg);
    std::fprintf(stderr, "  Q = ceil(D / T)          = %llu intervalos[cite: 8]\n", (unsigned long long)Q_teorico);
    std::fprintf(stderr, "  Comparaciones emitidas   = %llu (Esperado Q - 2 = %llu)[cite: 8]\n",
                (unsigned long long)comparaciones_emitidas,
                (unsigned long long)(Q_teorico >= 2 ? Q_teorico - 2 : 0));
    std::fprintf(stderr, "  Max IPs distintas en 1 T = %zu\n", max_ips_distintas);

    return 0;
}
