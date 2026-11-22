// intervalos.cpp 
//
// Usa el sketch (sketch.hpp), el caché (cache.hpp) y el registro (registro.hpp).
// Corta la traza en intervalos (t0 + (q-1)T, t0 + qT] y, al
// cerrar cada intervalo q >= 2, escribe N_q, N_{q-1}, L_q exacto y L^_q para
// cada k de la lista (las primeras k filas de un sketch de K filas).
// Una corrida = una semilla; reproducir.sh lanza las semillas en paralelo.
//
// Uso:
//   ./intervalos --traza trazas/20180126.bin --T 60 --semilla 1 [opciones]
//
//   --traza RUTA         traza binaria de pcap2bin (obligatorio)
//   --T SEG              largo del intervalo en segundos (obligatorio)
//   --semilla S          semilla sigma (por defecto 1)
//   --k K                filas del sketch (por defecto 512)
//   --ks LISTA           k a reportar, <= K (por defecto 32,128,512)
//   --B B                capacidad del caché; 0 = sin caché (por defecto 4096)
//   --max-intervalos M   cerrar sólo los intervalos 1..M y parar (0 = todos);
//                        emite M-1 comparaciones
//   --sin-exacta         no calcular la referencia exacta (para medir tiempo)
//   --salida RUTA        CSV con una fila por (q, k)
//   --resumen RUTA       archivo "clave: valor" con D, Q, phi_B, throughput...
//
// Columnas del CSV:
//   T,q,N_q,N_prev,L,r,semilla,k,L_est,r_est
// (L y r quedan vacíos con --sin-exacta; r vacío si N_q + N_prev = 0.)

#include <chrono>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "args.hpp"
#include "cache.hpp"
#include "exacta.hpp"
#include "registro.hpp"
#include "sketch.hpp"

int main(int argc, char** argv) {
    Args a(argc, argv, {"sin-exacta"});
    const std::string ruta = a.str("traza");
    const double T = a.num("T", 0);
    if (T <= 0) Args::error("--T debe ser positivo");
    const uint64_t sigma = a.entero("semilla", 1);
    const int K = static_cast<int>(a.entero("k", 512));
    std::vector<uint64_t> ks;
    for (uint64_t k : a.lista("ks", {32, 128, 512}))
        if (k >= 1 && static_cast<int>(k) <= K) ks.push_back(k);
    const size_t B = a.entero("B", 4096);
    const uint64_t max_int = a.entero("max-intervalos", 0);
    const bool exacta = !a.tiene("sin-exacta");

    FILE* fp = std::fopen(ruta.c_str(), "rb");
    if (!fp) Args::error("no se pudo abrir " + ruta);

    FILE* csv = nullptr;
    if (a.tiene("salida")) {
        csv = std::fopen(a.str("salida").c_str(), "w");
        if (!csv) Args::error("no se pudo crear " + a.str("salida"));
        std::fprintf(csv, "T,q,N_q,N_prev,L,r,semilla,k,L_est,r_est\n");
    }

    const uint64_t T_us = static_cast<uint64_t>(std::llround(T * 1e6));

    // Estado del Algoritmo 2.
    CauchySketch A(K, sigma), P(K, sigma);   // sketch actual y anterior
    CacheFijo cache(B);                      // caché del intervalo actual
    TablaExacta xa, xp;                      // referencia exacta actual y anterior
    uint64_t NA = 0, NP = 0, q = 1, t0 = 0, t_ultimo = 0;
    uint64_t comparaciones = 0, paquetes = 0;
    size_t max_distintas = 0, max_bytes_exacta = 0;

    // Cierra el intervalo q (líneas 7 a 13 del Algoritmo 2).
    auto cerrar = [&]() {
        cache.vaciar(A);
        if (exacta) {
            max_distintas = std::max(max_distintas, xa.distintas());
            max_bytes_exacta = std::max(max_bytes_exacta, xa.bytes() + xp.bytes());
        }
        if (q >= 2) {
            ++comparaciones;
            const uint64_t L = exacta ? distancia_l1(xa, xp) : 0;
            const uint64_t suma = NA + NP;
            for (uint64_t k : ks) {
                const double Le = estimar_distancia(A, P, static_cast<int>(k));
                if (!csv) continue;
                std::fprintf(csv, "%g,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",", T, q, NA, NP);
                if (exacta) {
                    std::fprintf(csv, "%" PRIu64 ",", L);
                    if (suma) std::fprintf(csv, "%.9g,", static_cast<double>(L) / suma);
                    else std::fprintf(csv, ",");
                } else {
                    std::fprintf(csv, ",,");
                }
                std::fprintf(csv, "%" PRIu64 ",%" PRIu64 ",%.9g,", sigma, k, Le);
                if (suma) std::fprintf(csv, "%.9g\n", Le / suma);
                else std::fprintf(csv, "\n");
            }
        }
        std::swap(A.y, P.y);   // misma sigma y k: basta intercambiar las listas
        A.limpiar();
        std::swap(xa, xp);
        xa.limpiar();
        NP = NA;
        NA = 0;
        ++q;
    };

    const size_t LOTE = 65536;
    std::vector<Record> buf(LOTE);
    size_t leidos;
    bool parar = false;
    const auto inicio = std::chrono::steady_clock::now();
    while (!parar && (leidos = std::fread(buf.data(), sizeof(Record), LOTE, fp)) > 0) {
        for (size_t p = 0; p < leidos; ++p) {
            const Record& r = buf[p];
            if (paquetes == 0) t0 = r.ts_us;
            while (r.ts_us > t0 + q * T_us) {
                cerrar();
                if (max_int && q > max_int) { parar = true; break; }   // 1..M cerrados
            }
            if (parar) break;
            cache.registrar(A, r.dst);
            if (exacta) xa.sumar(r.dst);
            ++NA;
            ++paquetes;
            t_ultimo = r.ts_us;
        }
    }
    // El último intervalo nunca se cierra (Algoritmo 2): se vacía sólo para que
    // phi_B cuente también esas llamadas, sin compararlo.
    cache.vaciar(A);
    const double segundos =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - inicio).count();
    if (csv) std::fclose(csv);

    // D y Q se calculan sobre la traza completa (aunque se use --max-intervalos).
    uint64_t t_fin = t_ultimo;
    {
        Record ultimo;
        if (std::fseek(fp, -static_cast<long>(sizeof(Record)), SEEK_END) == 0 &&
            std::fread(&ultimo, sizeof ultimo, 1, fp) == 1)
            t_fin = ultimo.ts_us;
    }
    std::fclose(fp);
    const uint64_t D_us = t_fin - t0;
    const uint64_t Q = std::max<uint64_t>(1, (D_us + T_us - 1) / T_us);
    const size_t mem_sketch = 2 * static_cast<size_t>(K) * sizeof(double);
    const size_t mem_cache = cache.tabla.size() * sizeof(SlotCache);

    char texto[4096];
    const int n = std::snprintf(texto, sizeof texto,
        "traza: %s\n"
        "paquetes_procesados: %" PRIu64 "\n"
        "D_s: %.6f\n"
        "T_s: %g\n"
        "Q: %" PRIu64 "\n"
        "comparaciones: %" PRIu64 "\n"
        "comparaciones_esperadas: %" PRIu64 "\n"
        "intervalos_cerrados: %" PRIu64 "\n"
        "duracion_procesada_s: %.6f\n"
        "semilla: %" PRIu64 "\n"
        "k: %d\n"
        "B: %zu\n"
        "llamadas_actualizar: %" PRIu64 "\n"
        "phi_B: %.6f\n"
        "tiempo_s: %.3f\n"
        "throughput_pps: %.0f\n"
        "memoria_sketches_bytes: %zu\n"
        "memoria_cache_bytes: %zu\n"
        "memoria_exacta_max_bytes: %zu\n"
        "max_ips_distintas_intervalo: %zu\n",
        ruta.c_str(), paquetes, D_us / 1e6, T, Q, comparaciones, Q >= 2 ? Q - 2 : 0, q - 1,
        (t_ultimo - t0) / 1e6, sigma, K, B, cache.llamadas_actualizar, cache.phi(), segundos,
        paquetes / segundos, mem_sketch, mem_cache, max_bytes_exacta, max_distintas);
    std::fwrite(texto, 1, n, stderr);
    if (a.tiene("resumen")) {
        FILE* f = std::fopen(a.str("resumen").c_str(), "w");
        if (!f) Args::error("no se pudo crear " + a.str("resumen"));
        std::fwrite(texto, 1, n, f);
        std::fclose(f);
    }
    if (!max_int && comparaciones != (Q >= 2 ? Q - 2 : 0))
        std::fprintf(stderr, "ADVERTENCIA: %" PRIu64 " comparaciones, se esperaban Q-2\n", comparaciones);
    return 0;
}
