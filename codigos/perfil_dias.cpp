// perfil_dias.cpp -- Actividad 2.2 (contraste con el día 30): qué cambió entre
// dos días usando campos que el anonimizado de MAWI no altera.
//
// MAWI anonimiza las IP con un mapeo que sólo es consistente dentro de una
// traza diaria, así que comparar días por IP de destino mide sobre todo el
// cambio de nombres (r ~ 1). Este programa compara los días con una clave que
// no se anonimiza: (protocolo, puerto de servicio), donde el puerto de
// servicio es el menor entre el de origen y el de destino (las respuestas de un
// servidor HTTPS van del 443 a un puerto efímero alto, así que el menor
// identifica el servicio en ambos sentidos); puerto 0 si no es TCP/UDP.
// Con esa clave:
//   - aplica el mismo sketch de Cauchy (sketch.hpp + cache.hpp) y la
//     referencia exacta, por intervalo de T segundos y para las trazas
//     completas, con varias semillas;
//   - lista las claves que más aportan a ||a - b||_1 entre las trazas completas;
//   - lista las claves con más paquetes de cada día.
// Además mide, para cada día, cómo se reparten los paquetes según cuántas veces
// aparece su IP de destino dentro del intervalo: las IPs que aparecen una sola
// vez siempre terminan en una llamada a Actualizar, lo que explica phi_B.
//
// Uso:
//   ./perfil_dias --a trazas/20180126.bin --b trazas/20180130.bin [opciones]
//
//   --a RUTA, --b RUTA      trazas de los dos días (obligatorio)
//   --T SEG                 largo del intervalo (por defecto 60)
//   --semillas LISTA        semillas sigma (por defecto 1,2,3,4,5)
//   --k K, --ks LISTA       filas del sketch y k reportados (512; 32,128,512)
//   --B B                   capacidad del caché (por defecto 262144: hay a lo
//                           más 256 x 65536 claves y en la práctica unas pocas
//                           decenas de miles, así que un caché grande hace que
//                           casi no haya llamadas a Actualizar)
//   --top N                 claves a listar (por defecto 20)
//   --salida RUTA           CSV tipo,q,N_1,N_2,L,r,semilla,k,L_est,r_est
//                           (tipo: entre_dias, total, consecutivo_a, consecutivo_b)
//   --salida-claves RUTA    CSV rango,proto,puerto,paquetes_a,paquetes_b,dif,frac_de_L
//   --salida-perfil RUTA    CSV dia,rango,proto,puerto,paquetes,frac
//   --salida-frecuencias RUTA
//                           CSV dia,cuenta_ip,pares_ip_intervalo,paquetes,frac_paquetes
//                           (cuenta_ip: veces que aparece la IP de destino en el
//                           intervalo, agrupada en 1, 2-3, 4-15, 16-255, >=256;
//                           una IP que aparece en varios intervalos cuenta una
//                           vez por intervalo)

#include <algorithm>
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

namespace {

inline uint32_t clave(const Record& r) {
    const uint32_t puerto = (r.proto == 6 || r.proto == 17) ? std::min(r.sport, r.dport) : 0;
    return (static_cast<uint32_t>(r.proto) << 16) | puerto;
}

const int GRUPOS = 5;
const char* const NOMBRE_GRUPO[GRUPOS] = {"1", "2-3", "4-15", "16-255", ">=256"};
inline int grupo(uint64_t c) { return c == 1 ? 0 : c <= 3 ? 1 : c <= 15 ? 2 : c <= 255 ? 3 : 4; }

struct Dia {
    std::vector<std::vector<std::vector<double>>> y;  // y[s][q-1]
    std::vector<uint64_t> N;
    std::vector<TablaExacta> x;                       // claves por intervalo
    TablaExacta total;                                // claves de la traza completa
    uint64_t paquetes = 0;
    uint64_t ips_grupo[GRUPOS] = {0}, paq_grupo[GRUPOS] = {0};
    size_t cerrados() const { return N.empty() ? 0 : N.size() - 1; }
};

Dia procesar(const std::string& ruta, const std::vector<uint64_t>& semillas, int K, size_t B,
             uint64_t T_us) {
    Dia d;
    d.y.resize(semillas.size());
    std::vector<CauchySketch> sk;
    std::vector<CacheFijo> cache;
    for (uint64_t s : semillas) { sk.emplace_back(K, s); cache.emplace_back(B); }
    TablaExacta xc;          // claves del intervalo actual
    TablaExacta ips(1u << 20);  // IPs de destino del intervalo actual
    uint64_t NA = 0, q = 1, t0 = 0;

    auto cerrar = [&]() {
        for (size_t s = 0; s < sk.size(); ++s) {
            cache[s].vaciar(sk[s]);
            d.y[s].push_back(sk[s].y);
            sk[s].limpiar();
        }
        d.N.push_back(NA);
        d.x.push_back(std::move(xc));
        xc = TablaExacta();
        ips.para_cada([&](uint32_t, uint64_t c) {
            ++d.ips_grupo[grupo(c)];
            d.paq_grupo[grupo(c)] += c;
        });
        ips.limpiar();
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
            if (d.paquetes == 0) t0 = r.ts_us;
            while (r.ts_us > t0 + q * T_us) cerrar();
            const uint32_t c = clave(r);
            for (size_t s = 0; s < sk.size(); ++s) cache[s].registrar(sk[s], c);
            xc.sumar(c);
            d.total.sumar(c);
            ips.sumar(r.dst);
            ++NA;
            ++d.paquetes;
        }
    }
    std::fclose(fp);
    cerrar();   // último intervalo: se guarda para el total, pero no es "cerrado"
    return d;
}

double mediana_diferencias(const std::vector<double>& ya, const std::vector<double>& yb, int k) {
    std::vector<double> v(k);
    for (int j = 0; j < k; ++j) v[j] = std::fabs(ya[j] - yb[j]);
    return calcular_mediana(v);
}

std::vector<double> sumar_intervalos(const std::vector<std::vector<double>>& ys) {
    std::vector<double> t(ys.front().size(), 0.0);
    for (const auto& y : ys)
        for (size_t j = 0; j < y.size(); ++j) t[j] += y[j];
    return t;
}

FILE* abrir(const Args& a, const char* opcion) {
    if (!a.tiene(opcion)) return nullptr;
    FILE* f = std::fopen(a.str(opcion).c_str(), "w");
    if (!f) Args::error("no se pudo crear " + a.str(opcion));
    return f;
}

}  // namespace

int main(int argc, char** argv) {
    Args a(argc, argv);
    const std::string ruta_a = a.str("a"), ruta_b = a.str("b");
    const double T = a.num("T", 60);
    const std::vector<uint64_t> semillas = a.lista("semillas", {1, 2, 3, 4, 5});
    const int K = static_cast<int>(a.entero("k", 512));
    std::vector<int> ks;
    for (uint64_t k : a.lista("ks", {32, 128, 512}))
        if (k >= 1 && static_cast<int>(k) <= K) ks.push_back(static_cast<int>(k));
    const size_t B = a.entero("B", 262144);
    const size_t top = a.entero("top", 20);
    const uint64_t T_us = static_cast<uint64_t>(std::llround(T * 1e6));
    if (semillas.empty()) Args::error("--semillas vacío");

    const Dia A = procesar(ruta_a, semillas, K, B, T_us);
    const Dia Bd = procesar(ruta_b, semillas, K, B, T_us);

    // ---- comparación con el sketch y la referencia exacta (clave = proto, puerto)
    if (FILE* f = abrir(a, "salida")) {
        std::fprintf(f, "tipo,q,N_1,N_2,L,r,semilla,k,L_est,r_est\n");
        auto fila = [&](const char* tipo, uint64_t q, uint64_t N1, uint64_t N2, uint64_t L,
                        const std::vector<double>& y1, const std::vector<double>& y2, uint64_t s) {
            const double suma = static_cast<double>(N1 + N2);
            for (int k : ks) {
                const double Le = mediana_diferencias(y1, y2, k);
                std::fprintf(f, "%s,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%.9g,%" PRIu64
                                ",%d,%.9g,%.9g\n",
                             tipo, q, N1, N2, L, suma > 0 ? L / suma : 0.0, s, k, Le,
                             suma > 0 ? Le / suma : 0.0);
            }
        };
        const size_t comunes = std::min(A.cerrados(), Bd.cerrados());
        for (size_t i = 0; i < comunes; ++i) {
            const uint64_t L = distancia_l1(A.x[i], Bd.x[i]);
            for (size_t s = 0; s < semillas.size(); ++s)
                fila("entre_dias", i + 1, A.N[i], Bd.N[i], L, A.y[s][i], Bd.y[s][i], semillas[s]);
        }
        const uint64_t Lt = distancia_l1(A.total, Bd.total);
        for (size_t s = 0; s < semillas.size(); ++s)
            fila("total", 0, A.paquetes, Bd.paquetes, Lt, sumar_intervalos(A.y[s]),
                 sumar_intervalos(Bd.y[s]), semillas[s]);
        for (const Dia* d : {&A, &Bd}) {
            const char* tipo = (d == &A) ? "consecutivo_a" : "consecutivo_b";
            for (size_t i = 1; i < d->cerrados(); ++i) {
                const uint64_t L = distancia_l1(d->x[i], d->x[i - 1]);
                for (size_t s = 0; s < semillas.size(); ++s)
                    fila(tipo, i + 1, d->N[i], d->N[i - 1], L, d->y[s][i], d->y[s][i - 1], semillas[s]);
            }
        }
        std::fclose(f);
    }

    // ---- claves que más aportan a L entre las trazas completas
    if (FILE* f = abrir(a, "salida-claves")) {
        struct Aporte { uint32_t c; uint64_t pa, pb, dif; };
        std::vector<Aporte> ap;
        A.total.para_cada([&](uint32_t c, uint64_t pa) {
            const uint64_t pb = Bd.total.cuenta(c);
            ap.push_back({c, pa, pb, pa > pb ? pa - pb : pb - pa});
        });
        Bd.total.para_cada([&](uint32_t c, uint64_t pb) {
            if (A.total.cuenta(c) == 0) ap.push_back({c, 0, pb, pb});
        });
        const double Lt = static_cast<double>(distancia_l1(A.total, Bd.total));
        const size_t n = std::min(top, ap.size());
        std::partial_sort(ap.begin(), ap.begin() + n, ap.end(),
                          [](const Aporte& x, const Aporte& y) { return x.dif > y.dif; });
        std::fprintf(f, "rango,proto,puerto,paquetes_a,paquetes_b,dif,frac_de_L\n");
        for (size_t i = 0; i < n; ++i)
            std::fprintf(f, "%zu,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%.6f\n", i + 1, ap[i].c >> 16,
                         ap[i].c & 0xFFFF, ap[i].pa, ap[i].pb, ap[i].dif, Lt > 0 ? ap[i].dif / Lt : 0.0);
        std::fclose(f);
    }

    // ---- claves con más paquetes en cada día
    if (FILE* f = abrir(a, "salida-perfil")) {
        std::fprintf(f, "dia,rango,proto,puerto,paquetes,frac\n");
        for (const Dia* d : {&A, &Bd}) {
            std::vector<std::pair<uint64_t, uint32_t>> v;
            d->total.para_cada([&](uint32_t c, uint64_t p) { v.push_back({p, c}); });
            const size_t n = std::min(top, v.size());
            std::partial_sort(v.begin(), v.begin() + n, v.end(),
                              [](const auto& x, const auto& y) { return x.first > y.first; });
            for (size_t i = 0; i < n; ++i)
                std::fprintf(f, "%s,%zu,%u,%u,%" PRIu64 ",%.6f\n", d == &A ? "a" : "b", i + 1,
                             v[i].second >> 16, v[i].second & 0xFFFF, v[i].first,
                             static_cast<double>(v[i].first) / d->paquetes);
        }
        std::fclose(f);
    }

    // ---- reparto de paquetes según las apariciones de su IP en el intervalo
    if (FILE* f = abrir(a, "salida-frecuencias")) {
        std::fprintf(f, "dia,cuenta_ip,pares_ip_intervalo,paquetes,frac_paquetes\n");
        for (const Dia* d : {&A, &Bd})
            for (int g = 0; g < GRUPOS; ++g)
                std::fprintf(f, "%s,%s,%" PRIu64 ",%" PRIu64 ",%.6f\n", d == &A ? "a" : "b",
                             NOMBRE_GRUPO[g], d->ips_grupo[g], d->paq_grupo[g],
                             static_cast<double>(d->paq_grupo[g]) / d->paquetes);
        std::fclose(f);
    }

    std::fprintf(stderr, "listo: %s vs %s (%zu y %zu claves distintas)\n", ruta_a.c_str(),
                 ruta_b.c_str(), A.total.distintas(), Bd.total.distintas());
    return 0;
}
