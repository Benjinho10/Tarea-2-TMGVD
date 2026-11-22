// comparar_dias.cpp -- Actividad 2.2: comparación entre dos días.
//
// Procesa dos trazas (día a y día b) con el Algoritmo 2, cada una con su propio
// t0, y guarda el sketch de cada intervalo (también el último, después de
// Vaciar). Luego compara:
//   - el intervalo q del día a con el intervalo q del día b, para los q
//     cerrados en ambos días;
//   - las trazas completas, sumando los sketches de cada día (linealidad);
//   - los intervalos consecutivos dentro de cada día (para comparar r);
//   - lo mismo con una semilla distinta para el día b (--semilla-b), lo que
//     rompe la linealidad: las columnas de una IP presente en ambos lados ya
//     no se cancelan. Entre días de MAWI casi no hay IPs comunes (el
//     anonimizado cambia cada día), así que el efecto se ve en los minutos
//     consecutivos del día b con semillas distintas.
// Con la referencia exacta también se listan las IPs de destino que más aportan
// a ||a - b||_1 de las trazas completas y se caracteriza su tráfico
// (protocolo, puertos, orígenes distintos, SYN sin ACK) en una segunda pasada.
//
// Uso:
//   ./comparar_dias --a trazas/20180125.bin --b trazas/20180126.bin [opciones]
//
//   --a RUTA, --b RUTA   trazas binarias de los dos días (obligatorio)
//   --T SEG              largo del intervalo (por defecto 60)
//   --semilla S          semilla de ambos días (por defecto 1)
//   --semilla-b S2       además, sketch del día b con otra semilla (opcional)
//   --k K                filas del sketch (por defecto 512)
//   --ks LISTA           k a reportar (por defecto 32,128,512)
//   --B B                capacidad del caché (por defecto 4096)
//   --sin-exacta         no calcular la referencia exacta
//   --salida RUTA        CSV de comparaciones (ver columnas abajo)
//   --resumen RUTA       archivo "clave: valor" con D, Q, N, protocolos...
//   --top N              IPs que más aportan a L (requiere exacta; por defecto 0)
//   --salida-top RUTA    CSV con el ranking de esas IPs
//   --detalle-top RUTA   CSV con la caracterización por IP y día
//
// Columnas de --salida:
//   tipo,q,N_1,N_2,L,r,semilla_1,semilla_2,k,L_est,r_est
// tipo: entre_dias (q del día a vs q del día b), total (trazas completas, q=0),
//       consecutivo_a / consecutivo_b (q vs q-1 dentro del mismo día), y
//       entre_dias_semillas_distintas / total_semillas_distintas /
//       consecutivo_b_semillas_distintas con --semilla-b.

#include <algorithm>
#include <chrono>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "args.hpp"
#include "cache.hpp"
#include "exacta.hpp"
#include "registro.hpp"
#include "sketch.hpp"

namespace {

// Resultado de procesar un día.
struct Dia {
    std::string ruta;
    std::vector<uint64_t> sigmas;                    // semillas de los sketches
    std::vector<std::vector<std::vector<double>>> y; // y[s][q-1]: lista del intervalo q
    std::vector<uint64_t> N;                         // N[q-1]
    std::vector<TablaExacta> x;                      // x[q-1] (si hay exacta)
    TablaExacta total;                               // cuentas de la traza completa
    uint64_t paquetes = 0, t0 = 0, t_fin = 0;
    uint64_t proto[4] = {0, 0, 0, 0};                // TCP, UDP, ICMP, otros
    uint64_t bytes = 0;
    std::vector<double> phi;                         // phi_B por semilla
    size_t cerrados() const { return N.empty() ? 0 : N.size() - 1; }  // el último queda abierto
};

Dia procesar(const std::string& ruta, const std::vector<uint64_t>& sigmas, int K, size_t B,
             uint64_t T_us, bool exacta) {
    Dia d;
    d.ruta = ruta;
    d.sigmas = sigmas;
    d.y.resize(sigmas.size());
    std::vector<CauchySketch> sk;
    std::vector<CacheFijo> cache;
    for (uint64_t s : sigmas) { sk.emplace_back(K, s); cache.emplace_back(B); }
    TablaExacta xa;
    uint64_t NA = 0, q = 1;

    auto cerrar = [&]() {   // Vaciar y guardar el sketch del intervalo q
        for (size_t s = 0; s < sk.size(); ++s) {
            cache[s].vaciar(sk[s]);
            d.y[s].push_back(sk[s].y);
            sk[s].limpiar();
        }
        d.N.push_back(NA);
        if (exacta) { d.x.push_back(std::move(xa)); xa = TablaExacta(); }
        NA = 0;
        ++q;
    };

    FILE* fp = std::fopen(ruta.c_str(), "rb");
    if (!fp) Args::error("no se pudo abrir " + ruta);
    const size_t LOTE = 65536;
    std::vector<Record> buf(LOTE);
    size_t leidos;
    while ((leidos = std::fread(buf.data(), sizeof(Record), LOTE, fp)) > 0) {
        for (size_t p = 0; p < leidos; ++p) {
            const Record& r = buf[p];
            if (d.paquetes == 0) d.t0 = r.ts_us;
            while (r.ts_us > d.t0 + q * T_us) cerrar();
            for (size_t s = 0; s < sk.size(); ++s) cache[s].registrar(sk[s], r.dst);
            if (exacta) { xa.sumar(r.dst); d.total.sumar(r.dst); }
            ++NA;
            ++d.paquetes;
            d.t_fin = r.ts_us;
            d.proto[r.proto == 6 ? 0 : r.proto == 17 ? 1 : r.proto == 1 ? 2 : 3]++;
            d.bytes += r.len;
        }
    }
    std::fclose(fp);
    cerrar();   // el último intervalo: se vacía y se guarda, pero no es "cerrado"
    for (auto& c : cache) d.phi.push_back(c.phi());
    return d;
}

// mediana_j |ya[j] - yb[j]| con las primeras k filas. A diferencia de
// estimar_distancia, no exige la misma semilla: así se puede mostrar qué pasa
// cuando los dos días usan semillas distintas.
double mediana_diferencias(const std::vector<double>& ya, const std::vector<double>& yb, int k) {
    std::vector<double> d(k);
    for (int j = 0; j < k; ++j) d[j] = std::fabs(ya[j] - yb[j]);
    return calcular_mediana(d);
}

std::vector<double> sumar_intervalos(const std::vector<std::vector<double>>& ys) {
    std::vector<double> t(ys.front().size(), 0.0);
    for (const auto& y : ys)
        for (size_t j = 0; j < y.size(); ++j) t[j] += y[j];
    return t;
}

std::string ip_texto(uint32_t ip) {
    char b[16];
    std::snprintf(b, sizeof b, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return b;
}

// Caracterización del tráfico hacia una IP en un día.
struct Perfil {
    uint64_t paquetes = 0, bytes = 0, syn_sin_ack = 0;
    uint64_t proto[4] = {0, 0, 0, 0};
    std::unordered_map<uint16_t, uint64_t> dport, sport;
    std::unordered_set<uint32_t> src;
};

std::pair<uint16_t, uint64_t> mas_frecuente(const std::unordered_map<uint16_t, uint64_t>& m) {
    std::pair<uint16_t, uint64_t> mejor{0, 0};
    for (const auto& e : m)
        if (e.second > mejor.second || (e.second == mejor.second && e.first < mejor.first)) mejor = e;
    return mejor;
}

void perfilar(const std::string& ruta, const std::unordered_map<uint32_t, size_t>& indice,
              std::vector<Perfil>& perfiles) {
    FILE* fp = std::fopen(ruta.c_str(), "rb");
    if (!fp) Args::error("no se pudo abrir " + ruta);
    const size_t LOTE = 65536;
    std::vector<Record> buf(LOTE);
    size_t leidos;
    while ((leidos = std::fread(buf.data(), sizeof(Record), LOTE, fp)) > 0) {
        for (size_t p = 0; p < leidos; ++p) {
            const Record& r = buf[p];
            auto it = indice.find(r.dst);
            if (it == indice.end()) continue;
            Perfil& f = perfiles[it->second];
            ++f.paquetes;
            f.bytes += r.len;
            f.proto[r.proto == 6 ? 0 : r.proto == 17 ? 1 : r.proto == 1 ? 2 : 3]++;
            if (r.proto == 6 && (r.flags & 1) && !(r.flags & 2)) ++f.syn_sin_ack;
            if (r.proto == 6 || r.proto == 17) { ++f.dport[r.dport]; ++f.sport[r.sport]; }
            f.src.insert(r.src);
        }
    }
    std::fclose(fp);
}

}  // namespace

int main(int argc, char** argv) {
    Args a(argc, argv, {"sin-exacta"});
    const std::string ruta_a = a.str("a"), ruta_b = a.str("b");
    const double T = a.num("T", 60);
    const uint64_t s1 = a.entero("semilla", 1);
    const bool otra = a.tiene("semilla-b");
    const uint64_t s2 = a.entero("semilla-b", 0);
    const int K = static_cast<int>(a.entero("k", 512));
    std::vector<int> ks;
    for (uint64_t k : a.lista("ks", {32, 128, 512}))
        if (k >= 1 && static_cast<int>(k) <= K) ks.push_back(static_cast<int>(k));
    const size_t B = a.entero("B", 4096);
    const bool exacta = !a.tiene("sin-exacta");
    const size_t top = exacta ? a.entero("top", 0) : 0;
    const uint64_t T_us = static_cast<uint64_t>(std::llround(T * 1e6));

    const auto inicio = std::chrono::steady_clock::now();
    std::vector<uint64_t> sig_b = {s1};
    if (otra) sig_b.push_back(s2);
    const Dia A = procesar(ruta_a, {s1}, K, B, T_us, exacta);
    const Dia Bd = procesar(ruta_b, sig_b, K, B, T_us, exacta);

    FILE* csv = nullptr;
    if (a.tiene("salida")) {
        csv = std::fopen(a.str("salida").c_str(), "w");
        if (!csv) Args::error("no se pudo crear " + a.str("salida"));
        std::fprintf(csv, "tipo,q,N_1,N_2,L,r,semilla_1,semilla_2,k,L_est,r_est\n");
    }
    // Escribe una fila por k para un par de listas.
    auto fila = [&](const char* tipo, uint64_t q, uint64_t N1, uint64_t N2, const TablaExacta* x1,
                    const TablaExacta* x2, uint64_t sg1, uint64_t sg2, const std::vector<double>& y1,
                    const std::vector<double>& y2, uint64_t L_dado = UINT64_MAX) {
        if (!csv) return;
        const uint64_t suma = N1 + N2;
        uint64_t L = 0;
        const bool hay_L = exacta && (L_dado != UINT64_MAX || (x1 && x2));
        if (hay_L) L = (L_dado != UINT64_MAX) ? L_dado : distancia_l1(*x1, *x2);
        for (int k : ks) {
            const double Le = mediana_diferencias(y1, y2, k);
            std::fprintf(csv, "%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",", tipo, q, N1, N2);
            if (hay_L) {
                std::fprintf(csv, "%" PRIu64 ",", L);
                if (suma) std::fprintf(csv, "%.9g,", static_cast<double>(L) / suma);
                else std::fprintf(csv, ",");
            } else {
                std::fprintf(csv, ",,");
            }
            std::fprintf(csv, "%" PRIu64 ",%" PRIu64 ",%d,%.9g,", sg1, sg2, k, Le);
            if (suma) std::fprintf(csv, "%.9g\n", Le / suma);
            else std::fprintf(csv, "\n");
        }
    };

    // 1. Intervalo q de un día contra el intervalo q del otro (cerrados en ambos).
    const size_t comunes = std::min(A.cerrados(), Bd.cerrados());
    for (size_t i = 0; i < comunes; ++i) {
        const TablaExacta* xa = exacta ? &A.x[i] : nullptr;
        const TablaExacta* xb = exacta ? &Bd.x[i] : nullptr;
        fila("entre_dias", i + 1, A.N[i], Bd.N[i], xa, xb, s1, s1, A.y[0][i], Bd.y[0][i]);
        if (otra)
            fila("entre_dias_semillas_distintas", i + 1, A.N[i], Bd.N[i], xa, xb, s1, s2, A.y[0][i],
                 Bd.y[1][i]);
    }

    // 2. Trazas completas: suma de los sketches de todos los intervalos, incluido
    //    el último (ya vaciado). La referencia usa todos los paquetes.
    const std::vector<double> ta = sumar_intervalos(A.y[0]), tb = sumar_intervalos(Bd.y[0]);
    uint64_t L_total = UINT64_MAX;
    if (exacta) L_total = distancia_l1(A.total, Bd.total);
    fila("total", 0, A.paquetes, Bd.paquetes, nullptr, nullptr, s1, s1, ta, tb, L_total);
    if (otra)
        fila("total_semillas_distintas", 0, A.paquetes, Bd.paquetes, nullptr, nullptr, s1, s2, ta,
             sumar_intervalos(Bd.y[1]), L_total);

    // 3. Intervalos consecutivos dentro de cada día (q = 2..cerrados).
    for (const Dia* d : {&A, &Bd}) {
        const char* tipo = (d == &A) ? "consecutivo_a" : "consecutivo_b";
        for (size_t i = 1; i < d->cerrados(); ++i)
            fila(tipo, i + 1, d->N[i], d->N[i - 1], exacta ? &d->x[i] : nullptr,
                 exacta ? &d->x[i - 1] : nullptr, s1, s1, d->y[0][i], d->y[0][i - 1]);
    }
    // 3b. Consecutivos del día b con semillas distintas: el intervalo q con la
    //     semilla 2 y el q-1 con la semilla 1. Entre minutos del mismo día las
    //     IPs se repiten, así que aquí sí se nota que la resta deja de cancelar.
    if (otra)
        for (size_t i = 1; i < Bd.cerrados(); ++i)
            fila("consecutivo_b_semillas_distintas", i + 1, Bd.N[i], Bd.N[i - 1],
                 exacta ? &Bd.x[i] : nullptr, exacta ? &Bd.x[i - 1] : nullptr, s2, s1, Bd.y[1][i],
                 Bd.y[0][i - 1]);
    if (csv) std::fclose(csv);

    // 4. IPs de destino que más aportan a L (trazas completas) y su perfil.
    if (top > 0) {
        struct Aporte { uint32_t ip; uint64_t ca, cb, dif; };
        std::vector<Aporte> ap;
        auto agregar = [&](uint32_t ip, uint64_t ca, uint64_t cb) {
            ap.push_back({ip, ca, cb, ca > cb ? ca - cb : cb - ca});
        };
        A.total.para_cada([&](uint32_t ip, uint64_t ca) { agregar(ip, ca, Bd.total.cuenta(ip)); });
        Bd.total.para_cada([&](uint32_t ip, uint64_t cb) {
            if (A.total.cuenta(ip) == 0) agregar(ip, 0, cb);
        });
        const size_t n = std::min(top, ap.size());
        std::partial_sort(ap.begin(), ap.begin() + n, ap.end(),
                          [](const Aporte& x, const Aporte& y) { return x.dif > y.dif; });
        ap.resize(n);

        std::unordered_map<uint32_t, size_t> indice;
        for (size_t i = 0; i < n; ++i) indice[ap[i].ip] = i;
        std::vector<Perfil> pa(n), pb(n);
        perfilar(ruta_a, indice, pa);
        perfilar(ruta_b, indice, pb);

        if (a.tiene("salida-top")) {
            FILE* f = std::fopen(a.str("salida-top").c_str(), "w");
            if (!f) Args::error("no se pudo crear " + a.str("salida-top"));
            std::fprintf(f, "rango,ip,cuenta_a,cuenta_b,dif,frac_de_L,frac_acumulada\n");
            double acum = 0;
            for (size_t i = 0; i < n; ++i) {
                const double fr = static_cast<double>(ap[i].dif) / L_total;
                acum += fr;
                std::fprintf(f, "%zu,%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%.6f,%.6f\n", i + 1,
                             ip_texto(ap[i].ip).c_str(), ap[i].ca, ap[i].cb, ap[i].dif, fr, acum);
            }
            std::fclose(f);
        }
        if (a.tiene("detalle-top")) {
            FILE* f = std::fopen(a.str("detalle-top").c_str(), "w");
            if (!f) Args::error("no se pudo crear " + a.str("detalle-top"));
            std::fprintf(f, "rango,ip,dia,paquetes,frac_tcp,frac_udp,frac_icmp,bytes_medio,"
                            "frac_syn_sin_ack,src_distintas,dport_top,frac_dport_top,sport_top,"
                            "frac_sport_top\n");
            for (size_t i = 0; i < n; ++i) {
                for (int dia = 0; dia < 2; ++dia) {
                    const Perfil& p = dia == 0 ? pa[i] : pb[i];
                    const double np = p.paquetes ? static_cast<double>(p.paquetes) : 1.0;
                    const auto dp = mas_frecuente(p.dport), sp = mas_frecuente(p.sport);
                    std::fprintf(f, "%zu,%s,%s,%" PRIu64 ",%.4f,%.4f,%.4f,%.1f,%.4f,%zu,%u,%.4f,%u,%.4f\n",
                                 i + 1, ip_texto(ap[i].ip).c_str(), dia == 0 ? "a" : "b", p.paquetes,
                                 p.proto[0] / np, p.proto[1] / np, p.proto[2] / np, p.bytes / np,
                                 p.syn_sin_ack / np, p.src.size(), dp.first, dp.second / np,
                                 sp.first, sp.second / np);
                }
            }
            std::fclose(f);
        }
    }

    const double segundos =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - inicio).count();
    auto D = [](const Dia& d) { return (d.t_fin - d.t0) / 1e6; };
    auto frac = [](const Dia& d, int i) { return static_cast<double>(d.proto[i]) / d.paquetes; };
    char texto[4096];
    int n = std::snprintf(texto, sizeof texto,
        "traza_a: %s\ntraza_b: %s\nT_s: %g\nk: %d\nB: %zu\nsemilla: %" PRIu64 "\n",
        ruta_a.c_str(), ruta_b.c_str(), T, K, B, s1);
    if (otra) n += std::snprintf(texto + n, sizeof texto - n, "semilla_b: %" PRIu64 "\n", s2);
    for (const Dia* d : {&A, &Bd}) {
        const char* c = (d == &A) ? "a" : "b";
        n += std::snprintf(texto + n, sizeof texto - n,
            "D_%s_s: %.6f\nintervalos_%s: %zu\ncerrados_%s: %zu\nN_%s: %" PRIu64 "\n"
            "frac_tcp_%s: %.4f\nfrac_udp_%s: %.4f\nfrac_icmp_%s: %.4f\nbytes_medio_%s: %.1f\n"
            "phi_B_%s: %.6f\n",
            c, D(*d), c, d->N.size(), c, d->cerrados(), c, d->paquetes, c, frac(*d, 0), c,
            frac(*d, 1), c, frac(*d, 2), c, static_cast<double>(d->bytes) / d->paquetes, c,
            d->phi[0]);
        if (exacta)
            n += std::snprintf(texto + n, sizeof texto - n, "ips_distintas_%s: %zu\n", c,
                               d->total.distintas());
    }
    const uint64_t dN = A.paquetes > Bd.paquetes ? A.paquetes - Bd.paquetes : Bd.paquetes - A.paquetes;
    n += std::snprintf(texto + n, sizeof texto - n, "intervalos_comparados: %zu\n|N_a-N_b|: %" PRIu64 "\n",
                       comunes, dN);
    if (exacta)
        n += std::snprintf(texto + n, sizeof texto - n, "L_total: %" PRIu64 "\nr_total: %.6f\n", L_total,
                           static_cast<double>(L_total) / (A.paquetes + Bd.paquetes));
    n += std::snprintf(texto + n, sizeof texto - n, "tiempo_s: %.1f\n", segundos);
    std::fwrite(texto, 1, n, stderr);
    if (a.tiene("resumen")) {
        FILE* f = std::fopen(a.str("resumen").c_str(), "w");
        if (!f) Args::error("no se pudo crear " + a.str("resumen"));
        std::fwrite(texto, 1, n, f);
        std::fclose(f);
    }
    return 0;
}
